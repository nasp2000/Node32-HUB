// omron_client.cpp — FINS/TCP read path (phase 1: DM words).
//
// Wire format (both directions):
//   "FINS" | length(4) | command(4) | error(4) | client node(4)   <- 16 B header
//   ICF RSV GCT DNA DA1 DA2 SNA SA1 SA2 SID MRC SRC params          <- FINS frame
//
// The handshake (command 0x0000) is answered with the node the PLC assigned to
// us; every later frame reuses it and the largest length seen.
#include "feature_flags.h"   // ENABLE_OMRON_CLIENT (sem isto o macro fica 0 e o TU fica vazio)
#include "omron_client.h"

#if ENABLE_OMRON_CLIENT == 1

#if defined(ESP_PLATFORM)
#include <Arduino.h>
#include <lwip/sockets.h>
#include <lwip/netdb.h>
#else
#include <netdb.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <string.h>
#include <errno.h>

namespace {

constexpr uint8_t  kFinsCmdNodeAdd   = 0x00;   // command field high byte (0x0000)
constexpr uint8_t  kFinsCmdFrame     = 0x02;   // command 0x0002: a FINS frame follows
constexpr uint8_t  kIcfCommand       = 0x80;
constexpr uint8_t  kMrcMemArea       = 0x01;
constexpr uint8_t  kSrcRead          = 0x01;
constexpr uint8_t  kSrcWrite         = 0x02;

inline uint32_t be32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
inline void put_be32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

bool sendAll(int fd, const uint8_t* buf, size_t len, uint32_t timeoutMs) {
    size_t sent = 0;
    while (sent < len) {
        fd_set w; FD_ZERO(&w); FD_SET(fd, &w);
        struct timeval tv { (long)(timeoutMs / 1000), (long)((timeoutMs % 1000) * 1000) };
        if (select(fd + 1, nullptr, &w, nullptr, &tv) <= 0) return false;
        const int n = ::send(fd, buf + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += (size_t)n;
    }
    return true;
}

bool recvAll(int fd, uint8_t* buf, size_t len, uint32_t timeoutMs) {
    size_t got = 0;
    while (got < len) {
        fd_set r; FD_ZERO(&r); FD_SET(fd, &r);
        struct timeval tv { (long)(timeoutMs / 1000), (long)((timeoutMs % 1000) * 1000) };
        if (select(fd + 1, &r, nullptr, nullptr, &tv) <= 0) return false;
        const int n = ::recv(fd, buf + got, len - got, 0);
        if (n <= 0) return false;
        got += (size_t)n;
    }
    return true;
}

// Reads one FINS/TCP message: 16-byte header + payload of `length` bytes.
bool recvMessage(int fd, uint8_t* out, size_t cap, size_t* msgLen, uint32_t timeoutMs) {
    // "FINS" + length, depois `length` bytes (command+error+node+payload).
    if (!recvAll(fd, out, 8, timeoutMs)) return false;
    if (memcmp(out, "FINS", 4) != 0) return false;
    const uint32_t len = be32(out + 4);
    if (len < 12 || 8 + len > cap) return false;
    if (!recvAll(fd, out + 8, len, timeoutMs)) return false;
    *msgLen = 8 + len;
    return true;
}

// FINS/UDP: o datagrama leva só o frame FINS (sem o cabeçalho FINS/TCP).
// A resposta é devolvida no mesmo buffer, com 16 bytes de cabeçalho sintético,
// para os parsers de TCP serem reaproveitados.
bool sendUdpFrame(int fd, const uint8_t* frame, size_t len, uint32_t timeoutMs,
                  uint8_t* out, size_t cap, size_t* outLen) {
    if (!sendAll(fd, frame + 20, len - 20, timeoutMs)) return false;
    fd_set r; FD_ZERO(&r); FD_SET(fd, &r);
    struct timeval tv { (long)(timeoutMs / 1000), (long)((timeoutMs % 1000) * 1000) };
    if (select(fd + 1, &r, nullptr, nullptr, &tv) <= 0) return false;
    uint8_t in[256];
    const int got = (int)::recv(fd, in, sizeof(in), 0);
    if (got < 14 || (size_t)got + 20 > cap) return false;
    memset(out, 0, 20);
    memcpy(out, "FINS", 4);
    put_be32(out + 4, (uint32_t)(12 + got));
    memcpy(out + 20, in, (size_t)got);
    *outLen = 20 + (size_t)got;
    return true;
}

} // namespace

size_t omronBuildNodeRequest(uint8_t* out, size_t cap, uint8_t clientNode) {
    if (cap < 20) return 0;
    memcpy(out, "FINS", 4);
    put_be32(out + 4, 12);                      // command + error + node
    put_be32(out + 8, (uint32_t)kFinsCmdNodeAdd << 24);
    put_be32(out + 12, 0);                      // error
    put_be32(out + 16, (uint32_t)clientNode);   // 0 = let the PLC assign
    return 20;
}

size_t omronBuildReadFrame(uint8_t* out, size_t cap, uint16_t area, uint16_t word,
                           uint16_t count, uint8_t plcNode, uint8_t ourNode, uint8_t sid) {
    // FINS frame: 10 header bytes + 2 (MRC/SRC) + 2 area + 3 address + 2 count
    const size_t finsLen = 10 + 2 + 7;
    if (cap < 20 + finsLen) return 0;
    memcpy(out, "FINS", 4);
    put_be32(out + 4, (uint32_t)(12 + finsLen));   // error(4) + node(4) + frame
    put_be32(out + 8, (uint32_t)kFinsCmdFrame << 24);
    put_be32(out + 12, 0);                          // error
    put_be32(out + 16, 0);                          // node (por omissão)
    uint8_t* f = out + 20;
    f[0] = kIcfCommand;      // ICF
    f[1] = 0x00;             // RSV
    f[2] = 0x02;             // GCT (gateway count)
    f[3] = 0x00;             // DNA (destination network)
    f[4] = plcNode;          // DA1 (destination node)
    f[5] = 0x00;             // DA2 (destination unit)
    f[6] = 0x00;             // SNA (source network)
    f[7] = ourNode;          // SA1 (source node)
    f[8] = 0x00;             // SA2 (source unit)
    f[9] = sid;              // SID (service id)
    f[10] = kMrcMemArea;     // MRC 01 = memory area
    f[11] = kSrcRead;        // SRC 01 = read
    f[12] = (uint8_t)(area >> 8);
    f[13] = (uint8_t)(area & 0xFF);
    f[14] = (uint8_t)(word & 0xFF);         // address: word (little endian pair)
    f[15] = (uint8_t)((word >> 8) & 0xFF);
    f[16] = 0x00;                           // bit (word access)
    f[17] = (uint8_t)((count >> 8) & 0xFF);
    f[18] = (uint8_t)(count & 0xFF);
    return 20 + finsLen;
}

size_t omronBuildWriteFrame(uint8_t* out, size_t cap, uint16_t area, uint16_t word,
                            uint16_t count, const uint16_t* words,
                            uint8_t plcNode, uint8_t ourNode, uint8_t sid) {
    if (!words || count == 0 || count > OMRON_MAX_WORDS) return 0;
    const size_t finsLen = 10 + 2 + 7 + (size_t)count * 2;
    if (cap < 20 + finsLen) return 0;
    memcpy(out, "FINS", 4);
    put_be32(out + 4, (uint32_t)(12 + finsLen));
    put_be32(out + 8, (uint32_t)kFinsCmdFrame << 24);
    put_be32(out + 12, 0);
    put_be32(out + 16, 0);
    uint8_t* f = out + 20;
    f[0] = kIcfCommand; f[1] = 0x00; f[2] = 0x02;
    f[3] = 0x00; f[4] = plcNode; f[5] = 0x00;
    f[6] = 0x00; f[7] = ourNode; f[8] = 0x00; f[9] = sid;
    f[10] = kMrcMemArea; f[11] = kSrcWrite;
    f[12] = (uint8_t)(area >> 8); f[13] = (uint8_t)(area & 0xFF);
    f[14] = (uint8_t)(word & 0xFF); f[15] = (uint8_t)((word >> 8) & 0xFF); f[16] = 0x00;
    f[17] = (uint8_t)((count >> 8) & 0xFF); f[18] = (uint8_t)(count & 0xFF);
    for (uint16_t i = 0; i < count; ++i) {
        f[19 + i * 2]     = (uint8_t)(words[i] >> 8);
        f[19 + i * 2 + 1] = (uint8_t)(words[i] & 0xFF);
    }
    return 20 + finsLen;
}

bool omronParseWriteResponse(const uint8_t* frame, size_t len, uint16_t* endCode) {
    if (endCode) *endCode = 0xFFFF;
    if (len < 20 + 14 || memcmp(frame, "FINS", 4) != 0) return false;
    const uint32_t cmdErr = be32(frame + 12);
    if (cmdErr != 0) { if (endCode) *endCode = (uint16_t)(cmdErr & 0xFFFF); return false; }
    const uint8_t* f = frame + 20;
    if (f[10] != kMrcMemArea || f[11] != kSrcWrite) return false;
    const uint16_t code = (uint16_t)((f[12] << 8) | f[13]);
    if (endCode) *endCode = code;
    return code == 0x0000;
}

bool omronParseReadResponse(const uint8_t* frame, size_t len, uint16_t* outWords,
                            uint16_t count, uint16_t* endCode) {
    if (len < 20 + 14 || !outWords) return false;
    if (memcmp(frame, "FINS", 4) != 0) return false;
    const uint32_t payload = be32(frame + 4);
    if (payload < 12 + 14 || 8 + payload > len) return false;
    const uint32_t cmdErr = be32(frame + 12);
    if (cmdErr != 0) { if (endCode) *endCode = (uint16_t)(cmdErr & 0xFFFF); return false; }
    const uint8_t* f = frame + 20;
    // Frame: 10 header + MRC + SRC + end code (2) + data
    if (f[10] != kMrcMemArea || f[11] != kSrcRead) return false;
    const uint16_t code = (uint16_t)((f[12] << 8) | f[13]);   // MRES big endian
    if (endCode) *endCode = code;
    if (code != 0x0000) return false;
    const size_t dataAt = 20 + 14;
    if (dataAt + (size_t)count * 2 > len) return false;
    for (uint16_t i = 0; i < count; ++i) {
        outWords[i] = (uint16_t)((frame[dataAt + i * 2] << 8) | frame[dataAt + i * 2 + 1]);
    }
    return true;
}

bool omronConnect(OmronClient& c, const char* host, uint16_t port, uint8_t node, uint32_t timeoutMs,
                  bool udp) {
    if (!host || !*host) return false;
    if (c.fd >= 0) omronClose(c);
    c.timeoutMs = timeoutMs ? timeoutMs : 5000;
    c.plcNode = node;
    if (c.plcNode == 0) {                      // nó = último octeto do IP (omissão Omron)
        const char* dot = strrchr(host, '.');
        const int last = dot ? atoi(dot + 1) : 0;
        c.plcNode = (uint8_t)((last > 0 && last < 255) ? last : 1);
    }

    struct addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo* res = nullptr;
    char portStr[8];
    snprintf(portStr, sizeof(portStr), "%u", (unsigned)port);
    if (getaddrinfo(host, portStr, &hints, &res) != 0 || !res) return false;
    c.udp = udp;
    const int fd = socket(res->ai_family, udp ? SOCK_DGRAM : SOCK_STREAM, res->ai_protocol);
    if (fd < 0) { freeaddrinfo(res); return false; }
    const bool ok = ::connect(fd, res->ai_addr, (socklen_t)res->ai_addrlen) == 0;
    freeaddrinfo(res);
    if (!ok) { ::close(fd); return false; }
    c.fd = fd;
    if (udp) {                       // FINS/UDP: sem handshake, nós fixos no frame
        c.ourNode = 0;
        c.sid = 0;
        return true;
    }

    uint8_t buf[64];
    const size_t n = omronBuildNodeRequest(buf, sizeof(buf), 0);
    if (!n || !sendAll(fd, buf, n, c.timeoutMs)) { omronClose(c); return false; }
    size_t got = 0;
    if (!recvMessage(fd, buf, sizeof(buf), &got, c.timeoutMs)) { omronClose(c); return false; }
    const uint32_t err = be32(buf + 12);
    if (err != 0) { omronClose(c); return false; }
    c.ourNode = be32(buf + 16) & 0xFF;      // nó que o PLC nos atribuiu
    if (c.plcNode == 0) c.plcNode = buf[17]; // not implied; caller passes it
    c.sid = 0;
    return true;
}

void omronClose(OmronClient& c) {
    if (c.fd >= 0) { ::close(c.fd); c.fd = -1; }
}

bool omronWriteWords(OmronClient& c, uint16_t area, uint16_t word, uint16_t count,
                     const uint16_t* words, uint16_t* endCode) {
    if (endCode) *endCode = 0xFFFF;
    if (c.fd < 0 || !words || count == 0 || count > OMRON_MAX_WORDS) return false;
    c.sid = (uint8_t)(c.sid + 1);
    uint8_t buf[128];
    const size_t n = omronBuildWriteFrame(buf, sizeof(buf), area, word, count, words,
                                          c.plcNode, c.ourNode, c.sid);
    if (!n) { omronClose(c); return false; }
    size_t got = 0;
    if (c.udp) {
        if (!sendUdpFrame(c.fd, buf, n, c.timeoutMs, buf, sizeof(buf), &got)) return false;
    } else if (!sendAll(c.fd, buf, n, c.timeoutMs) ||
               !recvMessage(c.fd, buf, sizeof(buf), &got, c.timeoutMs)) {
        omronClose(c);
        return false;
    }
    return omronParseWriteResponse(buf, got, endCode);
}

bool omronReadWords(OmronClient& c, uint16_t area, uint16_t word, uint16_t count,
                    uint16_t* outWords, uint16_t* endCode) {
    if (endCode) *endCode = 0xFFFF;
    if (c.fd < 0 || !outWords || count == 0 || count > OMRON_MAX_WORDS) return false;
    c.sid = (uint8_t)(c.sid + 1);
    uint8_t buf[128];
    const size_t n = omronBuildReadFrame(buf, sizeof(buf), area, word, count,
                                         c.plcNode, c.ourNode, c.sid);
    if (!n) { omronClose(c); return false; }
    size_t got = 0;
    if (c.udp) {
        if (!sendUdpFrame(c.fd, buf, n, c.timeoutMs, buf, sizeof(buf), &got)) return false;
    } else if (!sendAll(c.fd, buf, n, c.timeoutMs) ||
               !recvMessage(c.fd, buf, sizeof(buf), &got, c.timeoutMs)) {
        omronClose(c);
        return false;
    }
    return omronParseReadResponse(buf, got, outWords, count, endCode);
}

#endif // ENABLE_OMRON_CLIENT
