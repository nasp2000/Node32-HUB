#pragma once
// p4_clock.h — read the clock once per hot iteration (P6 of
// docs/esp32-p4-repos-analise.md).
//
// On the ESP32-P4, esp_timer_get_time() converts the systimer's 16 MHz ticks
// to microseconds with a software 64-bit division (~0.79 us, measured by BMDS);
// millis() and micros() both go through it. A pump that calls the clock a dozen
// times per pass pays for every call. Read it once and pass the value down.
//
// Never cache across a blocking call (a 20 ms mutex wait or an SD read makes the
// value stale): refresh after it if the code after it needs real time.
//
// Pure helpers (wrap-safe 32-bit millis, like the target) so the pattern is
// unit-tested on the host.
#include <stdbool.h>
#include <stdint.h>

static inline uint32_t p4ClockElapsed(uint32_t nowMs, uint32_t sinceMs) {
    return (uint32_t)(nowMs - sinceMs);   // unsigned wrap is the intent
}

static inline bool p4ClockDue(uint32_t nowMs, uint32_t sinceMs, uint32_t intervalMs) {
    return (uint32_t)(nowMs - sinceMs) >= intervalMs;
}

#ifdef ARDUINO
#include <esp_cpu.h>
#include <esp_private/esp_clk.h>

// Cost of one millis() call in tenths of a microsecond, measured with the CPU
// cycle counter. Build with -DP4_CLOCK_BENCH=1 to print it once at boot (see
// loop_impl.h); use it to size the saving: calls removed per iteration x cost.
static inline uint32_t p4ClockBenchUsX10PerCall(uint32_t n) {
    if (n == 0) return 0;
    const uint32_t hz = esp_clk_cpu_freq();
    if (hz == 0) return 0;
    volatile uint32_t sink = 0;
    const uint32_t c0 = esp_cpu_get_cycle_count();
    for (uint32_t i = 0; i < n; i++) sink += (uint32_t)millis();
    const uint32_t c1 = esp_cpu_get_cycle_count();
    (void)sink;
    const uint64_t cycles = (uint64_t)(c1 - c0);
    return (uint32_t)((cycles * 10000000ULL) / ((uint64_t)hz * n));
}
#endif
