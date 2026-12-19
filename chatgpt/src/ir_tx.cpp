#include "feature_flags.h"
#include "ir_tx.h"

#if ENABLE_IR_CLIMATE

#include "driver/rmt_tx.h"
#include "esp_log.h"

namespace {

static const char* kTag = "ir_tx";
static rmt_channel_handle_t s_chan = nullptr;
static rmt_encoder_handle_t s_copyEnc = nullptr;
static bool s_ready = false;

static rmt_encoder_handle_t makeCopyEncoder() {
    rmt_copy_encoder_config_t cfg = {};
    rmt_encoder_handle_t enc = nullptr;
    if (rmt_new_copy_encoder(&cfg, &enc) != ESP_OK) return nullptr;
    return enc;
}

} // namespace

namespace IrTx {

bool init(uint8_t gpio) {
    if (s_ready) return true;
    rmt_tx_channel_config_t txCfg = {};
    txCfg.clk_src = RMT_CLK_SRC_DEFAULT;
    txCfg.gpio_num = (gpio_num_t)gpio;
    txCfg.mem_block_symbols = 64;
    txCfg.resolution_hz = 1000000; // 1 tick = 1 us
    txCfg.trans_queue_depth = 2;
    txCfg.flags.with_dma = false;
    if (rmt_new_tx_channel(&txCfg, &s_chan) != ESP_OK) {
        ESP_LOGE(kTag, "rmt_new_tx_channel failed");
        s_chan = nullptr;
        return false;
    }
    s_copyEnc = makeCopyEncoder();
    if (!s_copyEnc) {
        ESP_LOGE(kTag, "copy encoder failed");
        rmt_del_channel(s_chan);
        s_chan = nullptr;
        return false;
    }
    if (rmt_enable(s_chan) != ESP_OK) {
        ESP_LOGE(kTag, "rmt_enable failed");
        rmt_del_encoder(s_copyEnc);
        rmt_del_channel(s_chan);
        s_copyEnc = nullptr;
        s_chan = nullptr;
        return false;
    }
    s_ready = true;
    ESP_LOGI(kTag, "ready gpio=%u", (unsigned)gpio);
    return true;
}

bool sendRaw(const uint16_t* timingsUs, size_t count, uint32_t carrierHz) {
    if (!s_ready || !timingsUs || count == 0 || count > kRawMaxTimings) return false;
    // RMT symbols: mark = carrier on, space = carrier off. 1 tick = 1us.
    static rmt_symbol_word_t symbols[kRawMaxTimings / 2 + 1];
    size_t symCount = 0;
    for (size_t i = 0; i < count; i += 2) {
        uint16_t mark = timingsUs[i];
        uint16_t space = (i + 1 < count) ? timingsUs[i + 1] : 0;
        rmt_symbol_word_t s = {};
        s.duration0 = mark;
        s.level0 = 1;
        s.duration1 = space;
        s.level1 = 0;
        symbols[symCount++] = s;
    }
    rmt_transmit_config_t txCfg = {};
    txCfg.loop_count = 0;
    rmt_carrier_config_t carrier = {};
    carrier.frequency_hz = carrierHz ? carrierHz : kNecCarrierHz;
    carrier.duty_cycle = 0.33f;
    carrier.flags.polarity_active_low = false;
    rmt_apply_carrier(s_chan, &carrier);
    esp_err_t err = rmt_transmit(s_chan, s_copyEnc, symbols, symCount * sizeof(symbols[0]), &txCfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "rmt_transmit failed: %d", (int)err);
        return false;
    }
    err = rmt_tx_wait_all_done(s_chan, 1000);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "wait_all_done: %d", (int)err);
        return false;
    }
    return true;
}

bool sendNec(uint8_t address, uint8_t command) {
    uint16_t timings[kNecMaxTimings];
    size_t n = encodeNec(address, command, timings, kNecMaxTimings);
    if (n == 0) return false;
    return sendRaw(timings, n, kNecCarrierHz);
}

bool isReady() { return s_ready; }

} // namespace IrTx

#endif // ENABLE_IR_CLIMATE
