#pragma once
// camera_stream_wire.h — pure MJPEG multipart wire framing for one pinned frame.
//
// The old filler emitted header, JPEG body and CRLF trailer as three separate
// phases, so the AsyncWebServer chunked callback returned ~8 chunks per frame
// including two tiny ones (header ~60 B, trailer 2 B). Each tiny chunk is a
// separate TCP/AsyncTCP write; coalescing all three into one contiguous byte
// stream cuts those two wake-ups/segments per frame without changing the bytes
// on the wire. Kept pure so the native stream tests can split at every boundary.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct CamMjpegWire {
    char   hdr[96];
    size_t hdrLen = 0;
    size_t off    = 0;   // bytes already emitted: header, JPEG, then CRLF
};

static inline void camMjpegWireBegin(CamMjpegWire* w, size_t frameLen) {
    if (!w) return;
    w->off = 0;
    const int n = snprintf(w->hdr, sizeof(w->hdr),
                           "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                           (unsigned)frameLen);
    w->hdrLen = (n > 0 && (size_t)n < sizeof(w->hdr)) ? (size_t)n : 0;
}

// Copy up to maxLen bytes of header+JPEG+CRLF into buf. Returns bytes written;
// 0 means the part is already complete (or bad input).
static inline size_t camMjpegWireFill(CamMjpegWire* w, const uint8_t* frame,
                                      size_t frameLen, uint8_t* buf, size_t maxLen) {
    if (!w || !buf || maxLen == 0) return 0;
    const size_t bodyStart = w->hdrLen;
    const size_t tailStart = bodyStart + frameLen;
    const size_t partLen   = tailStart + 2;
    if (w->off >= partLen) return 0;

    size_t n = 0;
    if (w->off < bodyStart) {
        size_t take = bodyStart - w->off;
        if (take > maxLen - n) take = maxLen - n;
        memcpy(buf + n, w->hdr + w->off, take);
        w->off += take;
        n += take;
    }
    if (n < maxLen && w->off >= bodyStart && w->off < tailStart && frame) {
        const size_t foff = w->off - bodyStart;
        size_t take = tailStart - w->off;
        if (take > maxLen - n) take = maxLen - n;
        memcpy(buf + n, frame + foff, take);
        w->off += take;
        n += take;
    }
    if (n < maxLen && w->off >= tailStart) {
        const size_t toff = w->off - tailStart;
        size_t take = 2 - toff;
        if (take > maxLen - n) take = maxLen - n;
        for (size_t i = 0; i < take; i++) buf[n + i] = (toff + i == 0) ? '\r' : '\n';
        w->off += take;
        n += take;
    }
    return n;
}

static inline bool camMjpegWireDone(const CamMjpegWire* w, size_t frameLen) {
    return w && w->off >= w->hdrLen + frameLen + 2;
}
