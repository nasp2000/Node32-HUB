#pragma once
#include <stdint.h>

// Loop-stall accounting for the audio decode pump.
//
// The MP3/FLAC/AAC/WAV decode runs inside the Arduino loop task, so the gap
// between two passes IS the audio continuity budget: only the I2S DMA cushion
// covers it (~93 ms at 44.1 kHz with UDA1334A_I2S_DMA_BUF_COUNT 8 × 512). A
// longer gap is heard as a hole in the sound, and nothing else reports it —
// s_lastError and reconnect_attempt stay 0 while the DAC simply runs dry.
// Counting the gaps turns "the sound stopped again" into a number.
//
// Free of ESP32 dependencies so native doctest can drive it.
struct AudioStallCounter {
    uint32_t thresholdMs = 100;  // a pass-to-pass gap this long counts
    uint32_t count       = 0;    // stalls counted since boot
    uint32_t maxMs       = 0;    // longest stall seen
    uint64_t totalMs     = 0;    // sum of every counted gap
    uint32_t lastPassMs  = 0;    // previous pass timestamp (0 = none yet)

    // Feed one pass timestamp; returns the gap when it counted, else 0.
    // While `active` is false the baseline keeps moving, so an idle stretch
    // never shows up as a stall the moment playback starts.
    uint32_t update(uint32_t nowMs, bool active) {
        const uint32_t gap = (lastPassMs == 0 || !active)
                                 ? 0U
                                 : (uint32_t)(nowMs - lastPassMs);
        lastPassMs = nowMs;
        if (gap < thresholdMs) return 0;
        count++;
        totalMs += gap;
        if (gap > maxMs) maxMs = gap;
        return gap;
    }
};
