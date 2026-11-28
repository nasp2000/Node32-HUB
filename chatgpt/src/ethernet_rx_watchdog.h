#pragma once
// ethernet_rx_watchdog.h — when a stalled EMAC RX deserves a reinit (P2).
//
// The ESP32-P4 EMAC can wedge its receive path: with "flush received frames"
// enabled (DFF=0) an RX ring that runs dry under a flood can stop delivering
// frames until reboot (docs/esp32-p4-repos-analise.md, P2). A passive detector
// can only see such a wedge while something is still expected back: we
// transmitted recently (a response, a TCP retransmission) and a web client was
// active recently. A frozen RX frame counter for ETH_RX_STALL_MS then means the
// path is dead. An idle link with nobody waiting must never trigger it.
//
// Pure (no FreeRTOS/ESP deps) so it can be unit-tested natively. Times are
// millis()-style 32-bit values; every comparison is wrap-safe.
#include <stdbool.h>
#include <stdint.h>

#define ETH_RX_STALL_MS      60000UL   // RX frozen this long = suspect
#define ETH_TX_ACTIVE_MS     30000UL   // ...while we sent something this recently
#define ETH_CLIENT_RECENT_MS 90000UL   // ...and a web client was active this recently

static inline bool ethRxWatchdogShouldReinit(uint32_t nowMs,
                                             uint32_t lastRxMs,
                                             uint32_t lastTxMs,
                                             uint32_t lastClientMs,
                                             bool rxSeenSinceStart) {
    if (!rxSeenSinceStart) return false;                                  // never received: not this fault
    if ((uint32_t)(nowMs - lastRxMs) < (uint32_t)ETH_RX_STALL_MS) return false;
    if ((uint32_t)(nowMs - lastTxMs) > (uint32_t)ETH_TX_ACTIVE_MS) return false;
    if ((uint32_t)(nowMs - lastClientMs) > (uint32_t)ETH_CLIENT_RECENT_MS) return false;
    return true;
}
