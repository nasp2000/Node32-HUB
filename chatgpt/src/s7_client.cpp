// s7_client.cpp — our own S7comm (ISO-on-TCP) client. No Siemens or snap7 code:
// only the wire format (TPKT envelope, COTP connection, S7 PDU with Setup
// Communication 0xF0 and Read Var 0x04), written from the public protocol
// description. Plain BSD sockets, so the same source runs on lwIP (P4) and on a
// host (native tests).

#include "feature_flags.h"

#if ENABLE_S7_CLIENT == 1

#include "s7_client.h"

#include <stdlib.h>
#include <string.h>

#if defined(ESP_PLATFORM)
#include <lwip/sockets.h>
#include <lwip/netdb.h>
#include <esp_heap_caps.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

// Frames live in PSRAM (allocated once, reused): the P4 has 32 MB there and the
// internal heap is the scarce resource. Host tests (no PSRAM) fall back to malloc.
uint8_t* s7FrameBuf() {
    static uint8_t* buf = nullptr;
    if (!buf) {
#if defined(ESP_PLATFORM)
        buf = (uint8_t*)heap_caps_malloc(2048, MALLOC_CAP_SPIRAM);
#endif
        if (!buf) buf = (uint8_t*)malloc(2048);
    }
    return buf;
}

uint8_t* s7PduBuf() {
    static uint8_t* buf = nullptr;
    if (!buf) {
#if defined(ESP_PLATFORM)
        buf = (uint8_t*)heap_caps_malloc(1024, MALLOC_CAP_SPIRAM);
#endif
        if (!buf) buf = (uint8_t*)malloc(1024);
    }
    return buf;
}

constexpr uint8_t kProtoId = 0x32;
constexpr uint8_t kRosctrJob = 0x01;
constexpr uint8_t kRosctrAckData = 0x03;
constexpr uint8_t kFuncSetupComm = 0xF0;
constexpr uint8_t kFuncReadVar = 0x04;
constexpr uint8_t kFuncWriteVar = 0x05;
constexpr uint8_t kTransportWord = 0x04;   // 1 word (2 bytes) per element
constexpr uint8_t kTsapLocalHigh = 0x01;   // client TSAP 0x0100
constexpr uint16_t kPduRequested = 480;    // conservative, all CPUs accept it

int s7Wait(int fd, bool forWrite, uint32_t timeoutMs) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    struct timeval tv;
    tv.tv_sec = (long)(timeoutMs / 1000UL);
    tv.tv_usec = (long)((timeoutMs % 1000UL) * 1000UL);
    return select(fd + 1, forWrite ? nullptr : &set, forWrite ? &set : nullptr, nullptr, &tv);
}

bool s7SendAll(int fd, const uint8_t* data, size_t len, uint32_t timeoutMs) {
    size_t sent = 0;
    while (sent < len) {
        if (s7Wait(fd, true, timeoutMs) <= 0) return false;
        int n = (int)send(fd, data + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += (size_t)n;
    }
    return true;
}

// Reads one complete TPKT frame (header + payload) into `buf`.
bool s7RecvFrame(int fd, uint8_t* buf, size_t cap, size_t& outLen, uint32_t timeoutMs) {
    size_t got = 0;
    while (got < 4) {
        if (s7Wait(fd, false, timeoutMs) <= 0) return false;
        int n = (int)recv(fd, buf + got, 4 - got, 0);
        if (n <= 0) return false;
        got += (size_t)n;
    }
    if (buf[0] != 0x03 || buf[1] != 0x00) return false;
    const size_t frameLen = ((size_t)buf[2] << 8) | buf[3];
    if (frameLen < 7 || frameLen > cap) return false;
    while (got < frameLen) {
        if (s7Wait(fd, false, timeoutMs) <= 0) return false;
        int n = (int)recv(fd, buf + got, frameLen - got, 0);
        if (n <= 0) return false;
        got += (size_t)n;
    }
    outLen = frameLen;
    return true;
}

// Job PDUs travel inside a COTP Data TPDU: 02 F0 80 before the S7 header.
size_t tpktWrapData(uint8_t* out, size_t cap, const uint8_t* s7, size_t s7Len) {
    const uint8_t cotp[3] = {0x02, 0xF0, 0x80};
    const size_t total = 4 + sizeof(cotp) + s7Len;
    if (total > cap || total > 0xFFFF) return 0;
    out[0] = 0x03; out[1] = 0x00;
    out[2] = (uint8_t)((total >> 8) & 0xFF);
    out[3] = (uint8_t)(total & 0xFF);
    memcpy(out + 4, cotp, sizeof(cotp));
    memcpy(out + 4 + sizeof(cotp), s7, s7Len);
    return total;
}

size_t tpktWrap(uint8_t* out, size_t cap, const uint8_t* payload, size_t payloadLen) {
    const size_t total = payloadLen + 4;
    if (total > cap || total > 0xFFFF) return 0;
    out[0] = 0x03;              // version
    out[1] = 0x00;              // reserved
    out[2] = (uint8_t)((total >> 8) & 0xFF);
    out[3] = (uint8_t)(total & 0xFF);
    memcpy(out + 4, payload, payloadLen);
    return total;
}

} // namespace

size_t s7BuildConnectionRequest(uint8_t* out, size_t cap, uint8_t rack, uint8_t slot) {
    const uint16_t tsap = (uint16_t)(0x0100 | ((rack & 0x07) << 5) | (slot & 0x1F));
    uint8_t cotp[18] = {
        0x11, 0xE0,                 // length, COTP CR
        0x00, 0x00,                 // destination reference
        0x00, 0x01,                 // source reference
        0x00,                       // class/options
        0xC1, 0x02, 0x01, 0x00,     // src TSAP 0x0100
        0xC2, 0x02, 0x00, 0x00,     // dst TSAP (patched below)
        0xC0, 0x01, 0x0A,           // TPDU size 1024
    };
    cotp[13] = (uint8_t)((tsap >> 8) & 0xFF);
    cotp[14] = (uint8_t)(tsap & 0xFF);
    return tpktWrap(out, cap, cotp, sizeof(cotp));
}

size_t s7BuildSetupCommunication(uint8_t* out, size_t cap, uint16_t pduLength, uint16_t pduRef) {
    uint8_t pdu[18] = {
        kProtoId, kRosctrJob, 0x00, 0x00,
        (uint8_t)(pduRef >> 8), (uint8_t)(pduRef & 0xFF),
        0x00, 0x08, 0x00, 0x00,             // param len 8, data len 0
        kFuncSetupComm, 0x00,               // function, reserved
        0x00, 0x01, 0x00, 0x01,             // maxAmq caller/callee
        (uint8_t)(pduLength >> 8), (uint8_t)(pduLength & 0xFF),
    };
    return tpktWrapData(out, cap, pdu, sizeof(pdu));
}

size_t s7BuildReadRequest(uint8_t* out, size_t cap, const S7ReadItem* items, uint8_t count, uint16_t pduRef) {
    if (count == 0 || count > S7_MAX_ITEMS) return 0;
    const size_t paramLen = 2 + (size_t)count * 12;
    const size_t pduLen = 10 + paramLen;
    uint8_t* pdu = s7PduBuf();
    if (!pdu || pduLen > 1024) return 0;
    memset(pdu, 0, pduLen);
    pdu[0] = kProtoId;
    pdu[1] = kRosctrJob;
    pdu[4] = (uint8_t)(pduRef >> 8);
    pdu[5] = (uint8_t)(pduRef & 0xFF);
    pdu[6] = (uint8_t)((paramLen >> 8) & 0xFF);
    pdu[7] = (uint8_t)(paramLen & 0xFF);
    pdu[10] = kFuncReadVar;
    pdu[11] = count;
    size_t at = 12;
    for (uint8_t i = 0; i < count; ++i) {
        const S7ReadItem& it = items[i];
        const uint32_t bits = it.byteOffset * 8UL;
        pdu[at + 0] = 0x12;                       // variable specification
        pdu[at + 1] = 0x0A;                       // its length
        pdu[at + 2] = 0x10;                       // S7ANY
        pdu[at + 3] = kTransportWord;
        pdu[at + 4] = (uint8_t)(it.words >> 8);
        pdu[at + 5] = (uint8_t)(it.words & 0xFF);
        pdu[at + 6] = (uint8_t)(it.db >> 8);
        pdu[at + 7] = (uint8_t)(it.db & 0xFF);
        pdu[at + 8] = it.area;
        pdu[at + 9] = (uint8_t)((bits >> 16) & 0xFF);
        pdu[at + 10] = (uint8_t)((bits >> 8) & 0xFF);
        pdu[at + 11] = (uint8_t)(bits & 0xFF);
        at += 12;
    }
    return tpktWrapData(out, cap, pdu, pduLen);
}

bool s7ParseReadResponse(const uint8_t* frame, size_t len, S7ReadItem* items,
                         uint8_t count, uint16_t* outWords) {
    if (len < 4 + 7 + 12 || frame[0] != 0x03 || frame[1] != 0x00) return false;
    const uint8_t* cotp = frame + 4;
    const size_t cotpLen = cotp[0];            // COTP header length (LI)
    if (4 + cotpLen + 10 > len) return false;
    const uint8_t* s7 = cotp + 1 + cotpLen;    // skip COTP header (LI byte + header)
    const size_t s7Avail = len - (size_t)(s7 - frame);
    if (s7Avail < 12 || s7[0] != kProtoId) return false;
    if (s7[1] != kRosctrAckData) return false;
    if (s7[10] != 0 || s7[11] != 0) return false;      // error class/code
    const size_t paramLen = ((size_t)s7[6] << 8) | s7[7];
    const size_t dataLen  = ((size_t)s7[8] << 8) | s7[9];
    if (12 + paramLen + dataLen > s7Avail) return false;
    const uint8_t* params = s7 + 12;
    if (paramLen < 2 || params[0] != kFuncReadVar) return false;
    const uint8_t itemCount = params[1];
    if (itemCount != count) return false;
    const uint8_t* data = params + paramLen;
    size_t at = 0;
    size_t outAt = 0;
    for (uint8_t i = 0; i < count; ++i) {
        if (at + 4 > dataLen) return false;
        const uint8_t code = data[at];
        const uint8_t transport = data[at + 1];
        const uint16_t bits = (uint16_t)(((uint16_t)data[at + 2] << 8) | data[at + 3]);
        at += 4;
        if (code != 0xFF) { items[i].error = code; return false; }   // erro do item (0x0A, 0x05…)
        if (transport != kTransportWord && transport != 0x03) return false;
        const size_t bytes = (bits + 7) / 8;
        if (at + bytes > dataLen) return false;
        for (size_t w = 0; w < items[i].words; ++w) {
            if (w * 2 + 1 >= bytes) { outWords[outAt++] = 0; continue; }
            outWords[outAt++] = (uint16_t)(((uint16_t)data[at + w * 2] << 8) | data[at + w * 2 + 1]);
        }
        at += bytes + (bytes & 1);             // items are word aligned
    }
    return true;
}

bool s7Connect(S7Client& c, const char* host, uint16_t port, uint8_t rack, uint8_t slot, uint32_t timeoutMs) {
    memset(&c, 0, sizeof(c));
    c.fd = -1;
    c.timeoutMs = timeoutMs ? timeoutMs : 3000;
    c.rack = rack;
    c.slot = slot;

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        struct addrinfo hints;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        struct addrinfo* res = nullptr;
        if (getaddrinfo(host, nullptr, &hints, &res) != 0 || !res) return false;
        addr.sin_addr = ((struct sockaddr_in*)res->ai_addr)->sin_addr;
        freeaddrinfo(res);
    }

    c.fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (c.fd < 0) return false;
    int one = 1;
    setsockopt(c.fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));

#if defined(ESP_PLATFORM)
    int flags = fcntl(c.fd, F_GETFL, 0);
    fcntl(c.fd, F_SETFL, flags | O_NONBLOCK);
    const int rc = connect(c.fd, (struct sockaddr*)&addr, sizeof(addr));
    if (rc != 0) {
        if (s7Wait(c.fd, true, c.timeoutMs) <= 0) { s7Close(c); return false; }
        int err = 0;
        socklen_t elen = sizeof(err);
        if (getsockopt(c.fd, SOL_SOCKET, SO_ERROR, &err, &elen) != 0 || err != 0) {
            s7Close(c); return false;
        }
    }
    fcntl(c.fd, F_SETFL, flags);
#else
    if (connect(c.fd, (struct sockaddr*)&addr, sizeof(addr)) != 0) { s7Close(c); return false; }
#endif

    uint8_t frame[1200];
    size_t frameLen = 0;
    size_t n = s7BuildConnectionRequest(frame, sizeof(frame), rack, slot);
    if (!n || !s7SendAll(c.fd, frame, n, c.timeoutMs) ||
        !s7RecvFrame(c.fd, frame, 2048, frameLen, c.timeoutMs)) {
        s7Close(c); return false;
    }
    // COTP Connection Confirm: 0xD0 at frame[5] (after TPKT + LI + PDU type).
    if (frameLen < 4 + 2 || (frame[5] & 0xF0) != 0xD0) { s7Close(c); return false; }

    n = s7BuildSetupCommunication(frame, 2048, kPduRequested, 0);
    if (!n || !s7SendAll(c.fd, frame, n, c.timeoutMs) ||
        !s7RecvFrame(c.fd, frame, 2048, frameLen, c.timeoutMs)) {
        s7Close(c); return false;
    }
    // Ack of Setup Communication: S7 header at frame[4 + LI + 1], error class 0.
    const uint8_t* s7 = frame + 4 + 1 + frame[4];
    if ((size_t)(s7 - frame) + 20 > frameLen || s7[0] != kProtoId) { s7Close(c); return false; }
    if (s7[1] != kRosctrAckData || s7[10] != 0x00 || s7[11] != 0x00) { s7Close(c); return false; }
    const uint8_t* params = s7 + 12;
    if (params[0] != kFuncSetupComm) { s7Close(c); return false; }
    const size_t paramLen = ((size_t)s7[6] << 8) | s7[7];
    if (paramLen >= 8) {
        const uint16_t negotiated = (uint16_t)(((uint16_t)params[6] << 8) | params[7]);
        c.pduLength = negotiated ? negotiated : kPduRequested;
    } else {
        c.pduLength = kPduRequested;
    }
    c.pduRef = 1;
    return true;
}

void s7Close(S7Client& c) {
    if (c.fd >= 0) {
        close(c.fd);
        c.fd = -1;
    }
}

bool s7Read(S7Client& c, S7ReadItem* items, uint8_t count, uint16_t* outWords) {
    if (c.fd < 0 || count == 0 || count > S7_MAX_ITEMS) return false;
    c.pduRef = (uint16_t)(c.pduRef + 1);
    uint8_t* frame = s7FrameBuf();
    if (!frame) return false;
    for (uint8_t i = 0; i < count; ++i) items[i].error = 0;
    size_t n = s7BuildReadRequest(frame, 2048, items, count, c.pduRef);
    if (!n) return false;
    size_t frameLen = 0;
    if (!s7SendAll(c.fd, frame, n, c.timeoutMs) ||
        !s7RecvFrame(c.fd, frame, 2048, frameLen, c.timeoutMs)) {
        s7Close(c);
        return false;
    }
    if (!s7ParseReadResponse(frame, frameLen, items, count, outWords)) return false;
    return true;
}

size_t s7BuildWriteRequest(uint8_t* out, size_t cap, uint8_t area, uint16_t db,
                           uint32_t byteOffset, const uint16_t* words, uint16_t count,
                           uint16_t pduRef) {
    if (!words || count == 0 || count > 32) return 0;
    const size_t paramLen = 14;                       // func + count + 1 spec (12)
    const size_t dataLen  = 4 + (size_t)count * 2;    // 0x00,0x04,bits,data
    uint8_t* pdu = s7PduBuf();
    if (!pdu) return 0;
    const size_t pduLen = 12 + paramLen + dataLen;
    if (pduLen > 1024) return 0;
    memset(pdu, 0, pduLen);
    pdu[0] = kProtoId; pdu[1] = kRosctrJob;
    pdu[4] = (uint8_t)(pduRef >> 8); pdu[5] = (uint8_t)(pduRef & 0xFF);
    pdu[6] = (uint8_t)((paramLen >> 8) & 0xFF); pdu[7] = (uint8_t)(paramLen & 0xFF);
    pdu[8] = (uint8_t)((dataLen  >> 8) & 0xFF); pdu[9] = (uint8_t)(dataLen & 0xFF);
    pdu[10] = kFuncWriteVar; pdu[11] = 1;             // um item por chamada
    const uint32_t bits = byteOffset * 8UL;
    size_t at = 12;
    pdu[at + 0] = 0x12; pdu[at + 1] = 0x0A; pdu[at + 2] = 0x10;
    pdu[at + 3] = kTransportWord;
    pdu[at + 4] = (uint8_t)(count >> 8); pdu[at + 5] = (uint8_t)(count & 0xFF);
    pdu[at + 6] = (uint8_t)(db >> 8);  pdu[at + 7] = (uint8_t)(db & 0xFF);
    pdu[at + 8] = area;
    pdu[at + 9] = (uint8_t)((bits >> 16) & 0xFF);
    pdu[at + 10] = (uint8_t)((bits >> 8) & 0xFF);
    pdu[at + 11] = (uint8_t)(bits & 0xFF);
    at += 12;
    pdu[at + 0] = 0x00; pdu[at + 1] = kTransportWord;
    pdu[at + 2] = (uint8_t)((count * 16) >> 8); pdu[at + 3] = (uint8_t)((count * 16) & 0xFF);
    at += 4;
    for (uint16_t i = 0; i < count; ++i) {
        pdu[at++] = (uint8_t)(words[i] >> 8);
        pdu[at++] = (uint8_t)(words[i] & 0xFF);
    }
    return tpktWrapData(out, cap, pdu, pduLen);
}

bool s7Write(S7Client& c, uint8_t area, uint16_t db, uint32_t byteOffset,
             const uint16_t* words, uint16_t count, uint8_t* itemError) {
    if (itemError) *itemError = 0xFF;
    if (c.fd < 0 || !words || count == 0) return false;
    c.pduRef = (uint16_t)(c.pduRef + 1);
    uint8_t* frame = s7FrameBuf();
    if (!frame) return false;
    const size_t n = s7BuildWriteRequest(frame, 2048, area, db, byteOffset, words, count, c.pduRef);
    if (!n) return false;
    size_t frameLen = 0;
    if (!s7SendAll(c.fd, frame, n, c.timeoutMs) || !s7RecvFrame(c.fd, frame, 2048, frameLen, c.timeoutMs)) {
        s7Close(c);
        return false;
    }
    // ack: TPKT + COTP (LI em frame[4]) + header S7 (10) + params + código do item
    if (frameLen < 4 + 3 + 12 || frame[0] != 0x03) return false;
    const uint8_t* cotp = frame + 4;
    const size_t cotpLen = cotp[0];
    const uint8_t* s7 = cotp + 1 + cotpLen;
    if ((size_t)(s7 - frame) + 12 > frameLen) return false;
    if (s7[10] != 0 || s7[11] != 0) return false;          // error class/code
    const size_t paramLen = ((size_t)s7[6] << 8) | s7[7];
    const uint8_t* data = s7 + 12 + paramLen;
    if ((size_t)(data - frame) >= frameLen) return false;
    const uint8_t code = data[0];
    if (itemError) *itemError = code;
    return code == 0xFF;
}

#endif // ENABLE_S7_CLIENT
