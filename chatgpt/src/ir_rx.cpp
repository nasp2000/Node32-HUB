#include "feature_flags.h"
#include "ir_rx.h"

#if ENABLE_IR_CLIMATE

#include "driver/rmt_rx.h"
#include "esp_log.h"

namespace {

static const char* kTag = "ir_rx";
static rmt_channel_handle_t s_chan = nullptr;
static rmt_symbol_word_t s_symbols[256];
static IrRx::Capture s_capture;
static bool s_ready = false;

static bool IRAM_ATTR onRecvDone(rmt_channel_handle_t, const rmt_rx_done_event_data_t* edata, void*) {
    if (!edata || !edata->received_symbols) return false;
    size_t n = edata->num_symbols;
    if (n > 256) n = 256;
    // Convert symbols to mark/space microseconds (1 tick = 1us, resolution 1MHz).
    for (size_t i = 0; i < n && !s_capture.done; i++) {
        rmt_symbol_word_t sym = edata->received_symbols[i];
        // duration0/level0 is first half, duration1/level1 second.
        // We expect level0=0 for received spaces/marks depending on idle; normalize to mark-first.
        uint16_t d0 = sym.duration0;
        uint16_t d1 = sym.duration1;
        if (d0 == 0 && d1 == 0) continue;
        if (s_capture.count == 0) {
            // first symbol: if level0 is space, skip leading space
            if (sym.level0 == 0 && d0 > 0) {
                // drop leading space, record the mark that follows
                if (d1 > 0) s_capture.push(d1);
                continue;
            }
        }
        if (d0 > 0) s_capture.push(d0);
        if (d1 > 0) s_capture.push(d1);
        // end-of-frame: long space (duration1 == 0 means timeout ended)
        if (sym.duration1 == 0) {
            s_capture.done = true;
            break;
        }
    }
    // re-arm receive
    rmt_receive_config_t rxCfg = {};
    rxCfg.signal_range_min_ns = 1000;     // 1us
    rxCfg.signal_range_max_ns = 12000000; // 12ms
    rmt_receive(s_chan, s_symbols, sizeof(s_symbols), &rxCfg);
    return false;
}

} // namespace

namespace IrRx {

bool init(uint8_t gpio) {
    if (s_ready) return true;
    rmt_rx_channel_config_t rxCfg = {};
    rxCfg.clk_src = RMT_CLK_SRC_DEFAULT;
    rxCfg.gpio_num = (gpio_num_t)gpio;
    rxCfg.mem_block_symbols = 64;
    rxCfg.resolution_hz = 1000000; // 1us
    rxCfg.flags.invert_in = false;
    rxCfg.flags.with_dma = false;
    if (rmt_new_rx_channel(&rxCfg, &s_chan) != ESP_OK) {
        ESP_LOGE(kTag, "rmt_new_rx_channel failed");
        s_chan = nullptr;
        return false;
    }
    rmt_rx_event_callbacks_t cbs = {};
    cbs.on_recv_done = onRecvDone;
    if (rmt_rx_register_event_callbacks(s_chan, &cbs, nullptr) != ESP_OK) {
        ESP_LOGE(kTag, "register callbacks failed");
        rmt_del_channel(s_chan);
        s_chan = nullptr;
        return false;
    }
    if (rmt_enable(s_chan) != ESP_OK) {
        ESP_LOGE(kTag, "rmt_enable failed");
        rmt_del_channel(s_chan);
        s_chan = nullptr;
        return false;
    }
    s_capture.reset();
    rmt_receive_config_t recvCfg = {};
    recvCfg.signal_range_min_ns = 1000;
    recvCfg.signal_range_max_ns = 12000000;
    if (rmt_receive(s_chan, s_symbols, sizeof(s_symbols), &recvCfg) != ESP_OK) {
        ESP_LOGE(kTag, "rmt_receive start failed");
        rmt_disable(s_chan);
        rmt_del_channel(s_chan);
        s_chan = nullptr;
        return false;
    }
    s_ready = true;
    ESP_LOGI(kTag, "ready gpio=%u", (unsigned)gpio);
    return true;
}

bool isReady() { return s_ready; }

bool takeCapture(Capture& out) {
    if (!s_capture.done || s_capture.count == 0) return false;
    out = s_capture;
    s_capture.reset();
    return true;
}

NecResult decodeLast() {
    Capture c;
    if (!takeCapture(c)) return NecResult{false, 0, 0, 0};
    return decodeNec(c.timingsUs, c.count);
}

void startCapture() { s_capture.reset(); }
void stopCapture() { /* capture stops when handler reads/times out; ISR buffer kept */ }
const Capture& capture() { return s_capture; }

} // namespace IrRx

#endif // ENABLE_IR_CLIMATE
