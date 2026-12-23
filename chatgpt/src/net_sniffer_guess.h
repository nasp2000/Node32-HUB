#pragma once
// net_sniffer_guess.h — passive protocol hint for unknown/foreign TCP flows.
// Pure inline heuristics from ports + first payload bytes (no payload stored).
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum NetSnifferGuess : uint8_t {
    NET_SNIFFER_GUESS_NONE = 0,
    NET_SNIFFER_GUESS_UNKNOWN = 1,
    NET_SNIFFER_GUESS_MODBUS_TCP = 2,
    NET_SNIFFER_GUESS_S7COMM = 3,
    NET_SNIFFER_GUESS_FINS = 4,
    NET_SNIFFER_GUESS_TLS = 5,
    NET_SNIFFER_GUESS_SSH = 6,
    NET_SNIFFER_GUESS_HTTP = 7,
    NET_SNIFFER_GUESS_OPC_UA = 8,
    NET_SNIFFER_GUESS_ENIP = 9,
    NET_SNIFFER_GUESS_DNP3 = 10,
    NET_SNIFFER_GUESS_IEC104 = 11,
    NET_SNIFFER_GUESS_MC = 12,
    NET_SNIFFER_GUESS_SMB = 13,
    NET_SNIFFER_GUESS_MQTT = 14,
    NET_SNIFFER_GUESS_TELNET = 15,
    NET_SNIFFER_GUESS_FTP = 16,
    NET_SNIFFER_GUESS_SMTP = 17,
    NET_SNIFFER_GUESS_USBIP = 18,
};

// First-bytes magic detection (works on non-standard ports/gateways).
static inline uint8_t netSnifferGuessFromBytes(const uint8_t* d, size_t n) {
    if (!d || n == 0u) return NET_SNIFFER_GUESS_NONE;
    if (n >= 3u && d[0] == 0x16u && d[1] == 0x03u && d[2] <= 0x04u)
        return NET_SNIFFER_GUESS_TLS;
    if (n >= 4u && (memcmp(d, "GET ", 4u) == 0 || memcmp(d, "POST", 4u) == 0 ||
                    memcmp(d, "HEAD", 4u) == 0 || memcmp(d, "PUT ", 4u) == 0 ||
                    memcmp(d, "DELE", 4u) == 0 || memcmp(d, "OPTI", 4u) == 0))
        return NET_SNIFFER_GUESS_HTTP;
    if (n >= 5u && memcmp(d, "HTTP/", 5u) == 0)
        return NET_SNIFFER_GUESS_HTTP;
    if (n >= 4u && memcmp(d, "FINS", 4u) == 0)
        return NET_SNIFFER_GUESS_FINS;
    if (n >= 4u && (memcmp(d, "HELF", 4u) == 0 || memcmp(d, "ACKF", 4u) == 0 ||
                    memcmp(d, "OPNF", 4u) == 0 || memcmp(d, "MSGF", 4u) == 0 ||
                    memcmp(d, "CLOF", 4u) == 0 || memcmp(d, "ERRF", 4u) == 0))
        return NET_SNIFFER_GUESS_OPC_UA;
    if (n >= 8u && d[0] == 0x03u && d[1] == 0x00u && d[4] == 0x02u &&
        d[5] == 0xF0u && d[6] == 0x80u && d[7] == 0x32u)
        return NET_SNIFFER_GUESS_S7COMM;
    if (n >= 8u && d[2] == 0x00u && d[3] == 0x00u) {
        const uint16_t mlen = (uint16_t)(((uint16_t)d[4] << 8) | d[5]);
        if (mlen >= 2u && mlen <= 254u && d[7] >= 0x01u && d[7] <= 0x2Bu)
            return NET_SNIFFER_GUESS_MODBUS_TCP;
    }
    if (n >= 2u && d[0] == 0x05u && d[1] == 0x64u)
        return NET_SNIFFER_GUESS_DNP3;
    if (n >= 2u && d[0] == 0x68u && d[1] >= 0x04u && d[1] <= 0xFDu)
        return NET_SNIFFER_GUESS_IEC104;
    if (n >= 4u && (memcmp(d, "\xFFSMB", 4u) == 0 || memcmp(d, "\xFESMB", 4u) == 0))
        return NET_SNIFFER_GUESS_SMB;
    if (n >= 8u && d[0] == 0x10u && d[4] == 'M' && d[5] == 'Q' &&
        d[6] == 'T' && d[7] == 'T')
        return NET_SNIFFER_GUESS_MQTT;
    if (n >= 2u && (d[0] == 0x50u || d[0] == 0x54u) && d[1] == 0x00u)
        return NET_SNIFFER_GUESS_MC;
    if (n >= 2u && (d[0] == 0x65u || d[0] == 0x6Fu || d[0] == 0x70u) && d[1] == 0x00u)
        return NET_SNIFFER_GUESS_ENIP;
    if (n >= 4u && memcmp(d, "SSH-", 4u) == 0)
        return NET_SNIFFER_GUESS_SSH;
    return NET_SNIFFER_GUESS_NONE;
}

static inline uint8_t netSnifferGuessFromPort(uint16_t serverPort) {
    switch (serverPort) {
        case 502u:   return NET_SNIFFER_GUESS_MODBUS_TCP;
        case 102u:   return NET_SNIFFER_GUESS_S7COMM;
        case 9600u:  return NET_SNIFFER_GUESS_FINS;
        case 22u:    return NET_SNIFFER_GUESS_SSH;
        case 23u:    return NET_SNIFFER_GUESS_TELNET;
        case 80u: case 8080u: case 8000u: return NET_SNIFFER_GUESS_HTTP;
        case 443u: case 8443u: case 8883u: return NET_SNIFFER_GUESS_TLS;
        case 445u:   return NET_SNIFFER_GUESS_SMB;
        case 4840u:  return NET_SNIFFER_GUESS_OPC_UA;
        case 44818u: return NET_SNIFFER_GUESS_ENIP;
        case 20000u: return NET_SNIFFER_GUESS_DNP3;
        case 2404u:  return NET_SNIFFER_GUESS_IEC104;
        case 5000u: case 5001u: return NET_SNIFFER_GUESS_MC;
        case 1883u:  return NET_SNIFFER_GUESS_MQTT;
        case 21u:    return NET_SNIFFER_GUESS_FTP;
        case 25u: case 587u: return NET_SNIFFER_GUESS_SMTP;
        case 3240u:  return NET_SNIFFER_GUESS_USBIP;
        default:     return NET_SNIFFER_GUESS_UNKNOWN;
    }
}

// Magic wins over port (e.g. TLS on 102 shows "S7comm -> TLS").
static inline uint8_t netSnifferGuessProtocol(uint16_t serverPort,
                                               const uint8_t* a, size_t aLen,
                                               const uint8_t* b, size_t bLen) {
    uint8_t g = netSnifferGuessFromBytes(a, aLen);
    if (g == NET_SNIFFER_GUESS_NONE) g = netSnifferGuessFromBytes(b, bLen);
    if (g != NET_SNIFFER_GUESS_NONE) return g;
    return netSnifferGuessFromPort(serverPort);
}
