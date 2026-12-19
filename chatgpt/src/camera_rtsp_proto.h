#pragma once
// camera_rtsp_proto.h — pure RTSP / RTP-JPEG / SRT helpers (no Arduino deps).
// Kept header-only so the native tests compile the exact production logic.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>

#define CAM_RTSP_DEFAULT_PORT 554
#define CAM_RTSP_RTP_MTU      1400
#define CAM_RTSP_RTP_HDR      12
#define CAM_RTSP_JPEG_HDR     8
#define CAM_RTSP_MAX_PAYLOAD  (CAM_RTSP_RTP_MTU - CAM_RTSP_RTP_HDR - CAM_RTSP_JPEG_HDR)

static inline void camRtspPutU16BE(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFF);
}

static inline void camRtspPutU32BE(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v & 0xFF);
}

static inline bool camRtspAsciiStartsWith(const char* s, const char* prefix) {
    if (!s || !prefix) return false;
    while (*prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) return false;
        s++; prefix++;
    }
    return true;
}

// Parse "METHOD URI RTSP/1.0" (or HTTP/1.0/1.1). Returns false on malformed.
static inline bool camRtspParseRequestLine(const char* line, char* method, size_t methodCap,
                                           char* uri, size_t uriCap) {
    if (!line || !method || !uri || methodCap == 0 || uriCap == 0) return false;
    while (*line == ' ' || *line == '\t') line++;
    size_t m = 0;
    while (*line && *line != ' ' && *line != '\t' && *line != '\r' && *line != '\n') {
        if (m + 1 < methodCap) method[m++] = *line;
        line++;
    }
    method[m] = '\0';
    while (*line == ' ' || *line == '\t') line++;
    size_t u = 0;
    while (*line && *line != ' ' && *line != '\t' && *line != '\r' && *line != '\n') {
        if (u + 1 < uriCap) uri[u++] = *line;
        line++;
    }
    uri[u] = '\0';
    return m > 0 && u > 0;
}

// Find a header (case-insensitive) in a raw RTSP request. Copies trimmed value.
static inline bool camRtspFindHeader(const char* req, const char* name,
                                     char* out, size_t outCap) {
    if (!req || !name || !out || outCap == 0) return false;
    out[0] = '\0';
    const char* p = strstr(req, "\r\n");
    if (!p) return false;
    p += 2;
    const size_t nlen = strlen(name);
    while (*p && *p != '\r' && *p != '\n') {
        const char* eol = strstr(p, "\r\n");
        const char* end = eol ? eol : p + strlen(p);
        const char* colon = (const char*)memchr(p, ':', (size_t)(end - p));
        if (colon) {
            size_t hlen = (size_t)(colon - p);
            while (hlen > 0 && (p[hlen - 1] == ' ' || p[hlen - 1] == '\t')) hlen--;
            if (hlen == nlen) {
                bool match = true;
                for (size_t i = 0; i < nlen; i++) {
                    if (tolower((unsigned char)p[i]) != tolower((unsigned char)name[i])) {
                        match = false; break;
                    }
                }
                if (match) {
                    const char* v = colon + 1;
                    while (*v == ' ' || *v == '\t') v++;
                    const char* ve = end;
                    while (ve > v && (ve[-1] == ' ' || ve[-1] == '\t')) ve--;
                    size_t len = (size_t)(ve - v);
                    if (len >= outCap) len = outCap - 1;
                    memcpy(out, v, len);
                    out[len] = '\0';
                    return true;
                }
            }
        }
        if (!eol) break;
        p = eol + 2;
    }
    return false;
}

// Parse the Transport header. Supports RTP/AVP/TCP (interleaved) and
// RTP/AVP unicast UDP (client_port=rtp-rtcp). Returns false if unsupported.
static inline bool camRtspParseTransport(const char* value, bool* tcp,
                                         uint8_t* ilRtp, uint8_t* ilRtcp,
                                         uint16_t* clientRtp, uint16_t* clientRtcp) {
    if (!value || !tcp) return false;
    *tcp = false;
    if (ilRtp) *ilRtp = 0;
    if (ilRtcp) *ilRtcp = 1;
    if (clientRtp) *clientRtp = 0;
    if (clientRtcp) *clientRtcp = 0;
    if (!strstr(value, "RTP/AVP")) return false;
    if (strstr(value, "multicast")) return false;
    if (strstr(value, "TCP")) {
        *tcp = true;
        const char* p = strstr(value, "interleaved=");
        if (p) {
            unsigned a = 0, b = 0;
            if (sscanf(p + 12, "%u-%u", &a, &b) == 2) {
                if (ilRtp) *ilRtp = (uint8_t)(a & 0xFF);
                if (ilRtcp) *ilRtcp = (uint8_t)(b & 0xFF);
            }
        }
        return true;
    }
    const char* p = strstr(value, "client_port=");
    if (!p) return false;
    unsigned a = 0, b = 0;
    int n = sscanf(p + 12, "%u-%u", &a, &b);
    if (n < 1 || a == 0 || a > 65535) return false;
    if (clientRtp) *clientRtp = (uint16_t)a;
    if (clientRtcp) *clientRtcp = (uint16_t)(n == 2 ? b : a + 1);
    return true;
}

static inline size_t camRtspBuildSdp(char* out, size_t cap, uint16_t width, uint16_t height,
                                     uint8_t fps) {
    if (!out || cap == 0) return 0;
    int n = snprintf(out, cap,
        "v=0\r\n"
        "o=- 0 0 IN IP4 0.0.0.0\r\n"
        "s=Node32-HUB Camera\r\n"
        "c=IN IP4 0.0.0.0\r\n"
        "t=0 0\r\n"
        "a=control:*\r\n"
        "a=range:npt=0-\r\n"
        "m=video 0 RTP/AVP 26\r\n"
        "a=rtpmap:26 JPEG/90000\r\n"
        "a=framerate:%u\r\n"
        "a=control:trackID=0\r\n",
        (unsigned)(fps ? fps : 1));
    (void)width; (void)height;
    if (n <= 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}

// Build one RTP packet carrying a JPEG fragment (RFC 2435 payload type 26).
// `maxPayload` is the maximum JPEG bytes per packet (<= CAM_RTSP_MAX_PAYLOAD).
// Returns the packet length (12 + 8 + payload) or 0 on invalid input.
static inline size_t camRtspBuildRtpJpegPacket(
    uint8_t* out, size_t outCap,
    const uint8_t* jpeg, size_t jpegLen,
    size_t offset, size_t maxPayload,
    uint16_t width, uint16_t height,
    uint16_t seq, uint32_t timestamp, uint32_t ssrc, bool marker) {
    if (!out || !jpeg || offset >= jpegLen) return 0;
    if (maxPayload == 0) maxPayload = CAM_RTSP_MAX_PAYLOAD;
    if (maxPayload > CAM_RTSP_MAX_PAYLOAD) maxPayload = CAM_RTSP_MAX_PAYLOAD;
    const size_t hdr = CAM_RTSP_RTP_HDR + CAM_RTSP_JPEG_HDR;
    if (outCap < hdr + 1) return 0;
    size_t frag = jpegLen - offset;
    if (frag > maxPayload) frag = maxPayload;
    if (frag > outCap - hdr) frag = outCap - hdr;
    if (frag == 0) return 0;

    out[0] = 0x80;
    out[1] = (uint8_t)((marker ? 0x80 : 0x00) | 26);
    camRtspPutU16BE(out + 2, seq);
    camRtspPutU32BE(out + 4, timestamp);
    camRtspPutU32BE(out + 8, ssrc);

    uint8_t* jh = out + CAM_RTSP_RTP_HDR;
    jh[0] = 0;                                  // type-specific
    jh[1] = (uint8_t)((offset >> 16) & 0xFF);   // fragment offset (bytes)
    jh[2] = (uint8_t)((offset >> 8) & 0xFF);
    jh[3] = (uint8_t)(offset & 0xFF);
    jh[4] = 1;                                  // type 1 = 4:2:0
    jh[5] = 1;                                  // Q (predefined tables)
    unsigned w8 = width / 8;
    unsigned h8 = height / 8;
    if (w8 < 1) w8 = 1;
    if (w8 > 255) w8 = 255;
    if (h8 < 1) h8 = 1;
    if (h8 > 255) h8 = 255;
    jh[6] = (uint8_t)w8;
    jh[7] = (uint8_t)h8;

    memcpy(out + hdr, jpeg + offset, frag);
    return hdr + frag;
}

// SubRip timestamp "HH:MM:SS,mmm".
static inline size_t camSrtFormatTime(uint32_t ms, char* out, size_t cap) {
    if (!out || cap == 0) return 0;
    const uint32_t h = ms / 3600000UL;
    const uint32_t m = (ms / 60000UL) % 60UL;
    const uint32_t s = (ms / 1000UL) % 60UL;
    const uint32_t r = ms % 1000UL;
    int n = snprintf(out, cap, "%02u:%02u:%02u,%03u", (unsigned)h, (unsigned)m,
                     (unsigned)s, (unsigned)r);
    if (n <= 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}

static inline size_t camSrtBuildEntry(char* out, size_t cap, uint32_t index,
                                      uint32_t startMs, uint32_t endMs,
                                      const char* text) {
    if (!out || cap == 0 || !text) return 0;
    char a[16], b[16];
    if (!camSrtFormatTime(startMs, a, sizeof(a))) return 0;
    if (!camSrtFormatTime(endMs, b, sizeof(b))) return 0;
    int n = snprintf(out, cap, "%u\r\n%s --> %s\r\n%s\r\n\r\n",
                     (unsigned)index, a, b, text);
    if (n <= 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}

static inline size_t camSrtBuildTelemetryLine(char* out, size_t cap, bool haveTime,
                                              int year, int mon, int day,
                                              int hour, int min, int sec,
                                              uint16_t width, uint16_t height,
                                              uint8_t fps, uint32_t frames) {
    if (!out || cap == 0) return 0;
    int n;
    if (haveTime) {
        n = snprintf(out, cap, "%04d-%02d-%02d %02d:%02d:%02d cam %ux%u %ufps #%u",
                     year, mon, day, hour, min, sec,
                     (unsigned)width, (unsigned)height, (unsigned)fps, (unsigned)frames);
    } else {
        n = snprintf(out, cap, "cam %ux%u %ufps #%u",
                     (unsigned)width, (unsigned)height, (unsigned)fps, (unsigned)frames);
    }
    if (n <= 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}
