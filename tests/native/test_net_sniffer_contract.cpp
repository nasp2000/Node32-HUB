// test_net_sniffer_contract.cpp — Phase 6 static contract for the passive
// sniffer module: no send sockets/TX APIs, capture hook only reads the pbuf and
// returns the original input result, and the HTTP routes/handlers are GET-only.
//
// The wording is neutral: this is a read-only observer module, never a client
// or server on the captured traffic.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <cstdio>
#include <string>
#include <vector>

#ifndef SRC_DIR_PATH
#define SRC_DIR_PATH "../../chatgpt/src"
#endif

namespace {

std::string readSrc(const char* rel) {
    std::string path = std::string(SRC_DIR_PATH) + "/" + rel;
    FILE* f = fopen(path.c_str(), "rb");
    REQUIRE_MESSAGE(f != nullptr, "cannot read " << path);
    std::string out;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

std::string stripComments(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    bool line = false;
    bool block = false;
    bool str = false;
    bool chr = false;
    for (size_t i = 0; i < in.size(); ++i) {
        char c = in[i];
        char next = (i + 1u < in.size()) ? in[i + 1u] : '\0';
        if (line) {
            if (c == '\n') {
                line = false;
                out.push_back(c);
            }
            continue;
        }
        if (block) {
            if (c == '*' && next == '/') {
                block = false;
                ++i;
            } else if (c == '\n') {
                out.push_back(c);
            }
            continue;
        }
        if (str) {
            out.push_back(c);
            if (c == '\\' && next != '\0') {
                out.push_back(next);
                ++i;
            } else if (c == '"') {
                str = false;
            }
            continue;
        }
        if (chr) {
            out.push_back(c);
            if (c == '\\' && next != '\0') {
                out.push_back(next);
                ++i;
            } else if (c == '\'') {
                chr = false;
            }
            continue;
        }
        if (c == '/' && next == '/') {
            line = true;
            ++i;
            continue;
        }
        if (c == '/' && next == '*') {
            block = true;
            ++i;
            continue;
        }
        if (c == '"') {
            str = true;
            out.push_back(c);
            continue;
        }
        if (c == '\'') {
            chr = true;
            out.push_back(c);
            continue;
        }
        out.push_back(c);
    }
    return out;
}

std::string functionBody(const std::string& code, const std::string& marker) {
    size_t pos = code.find(marker);
    REQUIRE_MESSAGE(pos != std::string::npos, "missing marker " << marker);
    size_t open = code.find('{', pos);
    REQUIRE(open != std::string::npos);
    int depth = 0;
    bool str = false;
    bool chr = false;
    for (size_t i = open; i < code.size(); ++i) {
        char c = code[i];
        if (str) {
            if (c == '\\') {
                ++i;
            } else if (c == '"') {
                str = false;
            }
            continue;
        }
        if (chr) {
            if (c == '\\') {
                ++i;
            } else if (c == '\'') {
                chr = false;
            }
            continue;
        }
        if (c == '"') {
            str = true;
            continue;
        }
        if (c == '\'') {
            chr = true;
            continue;
        }
        if (c == '{') depth++;
        if (c == '}') {
            depth--;
            if (depth == 0) return code.substr(open, i - open + 1u);
        }
    }
    return std::string();
}

} // namespace

TEST_CASE("sniffer module has no send sockets or transmit APIs") {
    const char* files[] = {
        "net_sniffer.h",
        "net_sniffer.cpp",
        "net_sniffer_capture.h",
        "net_sniffer_capture.cpp",
        "net_sniffer_proto.h",
        "net_sniffer_tcp.h",
        "net_sniffer_tcp.cpp",
        "net_sniffer_modbus_tcp.h",
        "net_sniffer_modbus_tcp.cpp",
        "net_sniffer_s7.h",
        "net_sniffer_s7.cpp",
        "net_sniffer_fins.h",
        "net_sniffer_fins.cpp",
        "net_sniffer_store.h",
        "net_sniffer_store.cpp",
        "net_sniffer_match.h",
        "net_sniffer_symbols.h",
        "net_sniffer_endpoints.h",
        "net_sniffer_integration.h",
        "net_sniffer_integration.cpp"
    };
    const char* forbidden[] = {
        "WiFiClient", "EthernetClient", "WiFiServer", "EthernetServer",
        "AsyncClient", "AsyncWebServer", "ESPAsyncWebServer",
        "WiFi.h", "ETH.h", "lwip/sockets", "sys/socket", "netdb.h", "netinet/",
        "socket(", "connect(", "send(", "sendto(", "recv(", "recvfrom(",
        "write(", "esp_eth_transmit", "esp_netif_transmit"
    };
    for (size_t fi = 0u; fi < sizeof(files) / sizeof(files[0]); ++fi) {
        const std::string code = stripComments(readSrc(files[fi]));
        for (size_t ti = 0u; ti < sizeof(forbidden) / sizeof(forbidden[0]); ++ti) {
            CHECK_MESSAGE(code.find(forbidden[ti]) == std::string::npos,
                          files[fi] << " contains forbidden token " << forbidden[ti]);
        }
    }
}

TEST_CASE("capture hook only reads pbuf and returns the original input result") {
    const std::string eth = stripComments(readSrc("ethernet.cpp"));
    const std::string body = functionBody(eth, "static err_t ethernetCountRx(");
    CHECK(body.find("_ethRxFrames = _ethRxFrames + 1u;") != std::string::npos);
    CHECK(body.find("netSnifferTapThenPrev") != std::string::npos);
    CHECK(body.find("netSnifferTapFrame(") != std::string::npos);
    CHECK(body.find("_ethPrevInput(p, n)") != std::string::npos);
    CHECK(body.find("p->payload =") == std::string::npos);
    CHECK(body.find("p->len =") == std::string::npos);
    CHECK(body.find("p->next =") == std::string::npos);
    CHECK(body.find("pbuf_free(") == std::string::npos);
    CHECK(body.find("pbuf_ref(") == std::string::npos);
    CHECK(body.find("memcpy(p") == std::string::npos);
    CHECK(body.find("memset(p") == std::string::npos);
    CHECK(body.find("send(") == std::string::npos);
    CHECK(body.find("write(") == std::string::npos);
    CHECK(body.find("connect(") == std::string::npos);
    CHECK(body.find("socket(") == std::string::npos);

    const std::string captureH = stripComments(readSrc("net_sniffer_capture.h"));
    CHECK(captureH.find("void netSnifferTapFrame(const uint8_t* data") !=
          std::string::npos);
    const std::string helper = functionBody(captureH, "netSnifferTapThenPrev(");
    const size_t tap = helper.find("tap();");
    const size_t prev = helper.find("return prevInput();");
    REQUIRE(tap != std::string::npos);
    REQUIRE(prev != std::string::npos);
    CHECK(tap < prev);
}

TEST_CASE("sniffer snapshots stay GET; explicit POST enables/disables runtime only") {
    const std::string routes = stripComments(
        readSrc("webpages/routes/web_routes_sniffer.cpp"));
    CHECK(routes.find("registerApiRoute(\"GET\", \"/api/net-sniffer/status\"") !=
          std::string::npos);
    CHECK(routes.find("registerApiRoute(\"GET\", \"/api/net-sniffer/values\"") !=
          std::string::npos);
    CHECK(routes.find("registerApiRoute(\"POST\", \"/api/net-sniffer/enable\"") !=
          std::string::npos);
    CHECK(routes.find("registerPageGet(\"/net-sniffer\"") != std::string::npos);
    CHECK(routes.find("HTTP_POST") == std::string::npos);

    const std::string handler = stripComments(
        readSrc("webpages/handlers_unified/net_sniffer_handler.cpp"));
    CHECK(handler.find("POST\", \"/api/net-sniffer/enable") == std::string::npos); // route file owns path
    CHECK(handler.find("handleNetSnifferEnablePost") != std::string::npos);
    CHECK(handler.find("netSnifferSetEnabled(enable)") != std::string::npos);
    CHECK(handler.find("handleNetSnifferConfigGet") != std::string::npos);
    CHECK(handler.find("handleNetSnifferConfigPost") != std::string::npos);
    CHECK(handler.find("replaceSnifferSectionJson") != std::string::npos);
    CHECK(handler.find("saveSection(\"sniffer\")") != std::string::npos);
    CHECK(handler.find("netSnifferIntegrationReloadConfig") != std::string::npos);
    CHECK(handler.find("netSnifferCsvFlushNow") != std::string::npos);
    CHECK(handler.find("sec[\"enabled\"] = enable") != std::string::npos);
    CHECK(handler.find("write(") == std::string::npos);
    CHECK(handler.find("sendVirtualMessage") == std::string::npos);
    CHECK(handler.find("Serial.") == std::string::npos);
    CHECK(routes.find("registerApiRoute(\"GET\", \"/api/net-sniffer/config\"") != std::string::npos);
    CHECK(routes.find("registerApiRoute(\"POST\", \"/api/net-sniffer/config\"") != std::string::npos);

    const std::string api = stripComments(readSrc("net_sniffer.cpp"));
    CHECK(api.find("bool netSnifferSetEnabled(bool enable)") != std::string::npos);
    CHECK(api.find("netSnifferStop();") != std::string::npos);
    CHECK(api.find("return netSnifferBegin();") != std::string::npos);
}


TEST_CASE("sniffer integration writes CSV through modbus_csv and injects RX lines") {
    const std::string integ = stripComments(
        readSrc("net_sniffer_integration.cpp"));
    CHECK(integ.find("modbusCsvAppendBufferForDay(buf, len, \"SNIFFER\", SNIFFER_RAW_HEADER, day)") != std::string::npos);
    CHECK(integ.find("modbusCsvAppendBufferForDay(buf, len, \"MODBUS\", nullptr, day)") != std::string::npos);
    CHECK(integ.find("NET_SNIFFER_CSV_BUF_CAP = 262144u") != std::string::npos);
    CHECK(integ.find("NET_SNIFFER_CSV_FLUSH_AT = 196608u") != std::string::npos);
    CHECK(integ.find("snifferDayFromTs") != std::string::npos);
    CHECK(integ.find("netSnifferRuleHits") != std::string::npos);
    CHECK(integ.find("netSnifferResolveSymbol") != std::string::npos);
    CHECK(integ.find("netSnifferSymbolMatchesObs") != std::string::npos);
    CHECK(integ.find("netSnifferEndpointFind") != std::string::npos);
    CHECK(integ.find("obs->clientIp") != std::string::npos);
    CHECK(integ.find("netSnifferRuleMatches(&rules[i], obs)") != std::string::npos);
    CHECK(integ.find("netSnifferIntegrationReloadConfig") != std::string::npos);
    CHECK(integ.find("MALLOC_CAP_SPIRAM") != std::string::npos);
    CHECK(integ.find("getSdcardFlushInterval()") != std::string::npos);
    CHECK(integ.find("portMUX_INITIALIZER_UNLOCKED") != std::string::npos);
    CHECK(integ.find("modbusCsvWriteCount") == std::string::npos); // direct count lives in modbus_csv
    CHECK(integ.find("injectFn(line, len)") != std::string::npos);
    CHECK(integ.find("NET_SNIFFER_PROTO_FINS) return") == std::string::npos);
    CHECK(integ.find("NET_SNIFFER_OBS_FINS_READ") != std::string::npos);

    const std::string cfg = stripComments(readSrc("rs232_config_impl.h"));
    CHECK(cfg.find("netSnifferIntegrationSetRxInject") != std::string::npos);
    CHECK(cfg.find("snifferInjectLine(line, len)") != std::string::npos);
    CHECK(cfg.find("netSnifferSetIntegrationCallbacks(netSnifferCsvLogObservation") !=
          std::string::npos);
    CHECK(cfg.find("netSnifferRxInjectObservation") != std::string::npos);

    const std::string csvH = stripComments(readSrc("modbus_csv.h"));
    CHECK(csvH.find("uint32_t modbusCsvWriteCount();") != std::string::npos);
    const std::string csvCpp = stripComments(readSrc("modbus_csv.cpp"));
    CHECK(csvCpp.find("modbusCsvCountWrite();") != std::string::npos);
    CHECK(csvCpp.find("uint32_t modbusCsvWriteCount()") != std::string::npos);

    const std::string handler = stripComments(
        readSrc("webpages/handlers_unified/net_sniffer_handler.cpp"));
    CHECK(handler.find("modbusCsvWriteCount()") != std::string::npos);
    CHECK(handler.find("netSnifferRxInjects()") != std::string::npos);
    CHECK(handler.find("netSnifferCsvRawLines()") != std::string::npos);
    CHECK(handler.find("netSnifferCsvDailyLines()") != std::string::npos);
    CHECK(handler.find("netSnifferCsvBufferedBytes()") != std::string::npos);
    CHECK(handler.find("handleNetSnifferHitsGet") != std::string::npos);
    CHECK(handler.find("netSnifferResolveSymbol") != std::string::npos);
    CHECK(handler.find("handleNetSnifferFlowsGet") != std::string::npos);
    CHECK(handler.find("handleNetSnifferLearnGet") != std::string::npos);
    CHECK(handler.find("netSnifferStoreRuntimeQueryFiltered") != std::string::npos);
    CHECK(handler.find("netSnifferEndpointLookup") != std::string::npos);
    CHECK(handler.find("outSymbols") != std::string::npos);
    CHECK(handler.find("symbols") != std::string::npos);
    CHECK(handler.find("netSnifferRuleHits") != std::string::npos);
    const std::string routeSrc = stripComments(
        readSrc("webpages/routes/web_routes_sniffer.cpp"));
    CHECK(routeSrc.find("registerApiRoute(\"GET\", \"/api/net-sniffer/hits\"") != std::string::npos);
}

TEST_CASE("sniffer enables MAC promiscuous via ETH ioctl and reports actual state") {
    const std::string eth = stripComments(readSrc("ethernet.cpp"));
    CHECK(eth.find("bool ethernetSetPromiscuous(bool enable)") != std::string::npos);
    CHECK(eth.find("ETH.handle()") != std::string::npos);
    CHECK(eth.find("ETH_CMD_S_PROMISCUOUS") != std::string::npos);
    CHECK(eth.find("esp_eth_ioctl") != std::string::npos);
    CHECK(eth.find("netSnifferNotifyEthernetReady()") != std::string::npos);

    const std::string api = stripComments(readSrc("net_sniffer.cpp"));
    CHECK(api.find("ethernetSetPromiscuous(enable)") != std::string::npos);
    CHECK(api.find("out->promiscuous = s_promiscuous.load") != std::string::npos);
    CHECK(api.find("out->promiscuous = false") == std::string::npos);
    CHECK(api.find("void netSnifferNotifyEthernetReady()") != std::string::npos);
    CHECK(api.find("netSnifferApplyPromiscuous(false)") != std::string::npos);
}

TEST_CASE("NODE32_TCP home Modules section links the sniffer page") {
    const std::string home = stripComments(readSrc("webpages/renderers/home_page_renderer.h"));
    // stripComments() removed the prose comment, so anchor on the Modbus TCP link.
    const size_t packPos = home.find("href='/modbus-tcp'");
    CHECK(packPos != std::string::npos);
    const size_t linkPos = home.find("href='/net-sniffer'", packPos);
    CHECK(linkPos != std::string::npos);
    CHECK(linkPos > packPos);
    CHECK(home.rfind("#if ENABLE_NET_SNIFFER==1", linkPos) > packPos);
}

TEST_CASE("ConfigManager persists sniffer options/rules in own file") {
    const std::string cmH = stripComments(readSrc("ConfigManager.h"));
    const std::string cmCpp = stripComments(readSrc("ConfigManager.cpp"));
    CHECK(cmH.find("SpiRamJsonDocument snifferDoc") != std::string::npos);
    CHECK(cmH.find("replaceSnifferSectionJson") != std::string::npos);
    CHECK(cmCpp.find("saveStem(STEM_SNIFFER, stemPath(\"sniffer\")") != std::string::npos);
    CHECK(cmCpp.find("parseJsonFile(snifferPath, snifferFileDoc") != std::string::npos);
    CHECK(cmCpp.find("writeJsonAtomic(stemPath(\"sniffer\")") != std::string::npos);
    CHECK(cmCpp.find("snifferDoc[\"sniffer\"][\"raw_csv\"]") != std::string::npos);
    CHECK(cmCpp.find("snifferDoc[\"sniffer\"][\"daily_csv\"]") != std::string::npos);
    CHECK(cmCpp.find("snifferDoc[\"sniffer\"][\"symbols\"]") != std::string::npos);
}

TEST_CASE("sniffer CSV flush streams PSRAM buffer to USB without internal-heap String copy") {
    const std::string csv = stripComments(readSrc("modbus_csv.cpp"));
    CHECK(csv.find("usbMscAppendFile(rel.c_str(), data, len)") != std::string::npos);
    CHECK(csv.find("String tmp;") == std::string::npos);
    CHECK(csv.find("tmp.reserve(len)") == std::string::npos);
    const std::string usbH = stripComments(readSrc("usb_msc_storage.h"));
    CHECK(usbH.find("bool usbMscAppendFile(const char* relPath, const char* data, size_t len)") != std::string::npos);
    const std::string usbC = stripComments(readSrc("usb_msc_storage.cpp"));
    CHECK(usbC.find("bool usbMscAppendFile(const char* relPath, const char* data, size_t len)") != std::string::npos);
    CHECK(usbC.find("fwrite(data, 1, n, f)") != std::string::npos);
}

TEST_CASE("sniffer PSRAM pools sized for burst/concurrency while data path stays off internal heap") {
    const std::string cap = stripComments(readSrc("net_sniffer_capture.h"));
    CHECK(cap.find("#define NET_SNIFFER_RING_SLOTS        256u") != std::string::npos);
    CHECK(cap.find("#define NET_SNIFFER_FLOW_CAPACITY     256u") != std::string::npos);
    const std::string tcp = stripComments(readSrc("net_sniffer_tcp.h"));
    CHECK(tcp.find("#define NET_SNIFFER_TCP_FLOW_CAPACITY      256u") != std::string::npos);
    const std::string store = stripComments(readSrc("net_sniffer_store.h"));
    CHECK(store.find("#define NET_SNIFFER_STORE_CAPACITY    4096u") != std::string::npos);
}

TEST_CASE("protocols page lists Sniffer as exclusive module; module CSVs buffer 256 KB / flush 192 KB / rotate 1 MB") {
    const std::string tcp = stripComments(readSrc("tcp_modules.cpp"));
    CHECK(tcp.find("TCP_MOD_SNIFFER") != std::string::npos);
    CHECK(tcp.find("netSnifferSetEnabled(false)") != std::string::npos);
    CHECK(tcp.find("netSnifferSetEnabled(true)") != std::string::npos);
    CHECK(tcp.find("\"sniffer\"") != std::string::npos);
    CHECK(tcp.find("setSnifferEnabled") != std::string::npos);
    const std::string handler = stripComments(readSrc("webpages/handlers_unified/net_sniffer_handler.cpp"));
    CHECK(handler.find("tcpModulesActivate(TCP_MOD_SNIFFER)") != std::string::npos);
    const std::string csv = stripComments(readSrc("modbus_csv.cpp"));
    CHECK(csv.find("MODBUS_CSV_BUF_BYTES = 262144UL") != std::string::npos);
    CHECK(csv.find("MODBUS_CSV_FLUSH_AT  = 196608UL") != std::string::npos);
    CHECK(csv.find("STORAGE_ROTATED_FILE_MAX_SIZE_BYTES") != std::string::npos);
    CHECK(csv.find("MODBUS_CSV_RAW_SNIFFER_ROTATE_BYTES") != std::string::npos);
    CHECK(csv.find("modbusCsvRotateLimitForSource") != std::string::npos);
    CHECK(csv.find("strcmp(source, \"SNIFFER\")") != std::string::npos);
    CHECK(csv.find("modbusCsvPickPart") != std::string::npos);
    CHECK(csv.find("modbusCsvFlushNow") != std::string::npos);
    CHECK(csv.find("modbusCsvLoop") != std::string::npos);
    const std::string loop = stripComments(readSrc("loop_impl.h"));
    CHECK(loop.find("modbusCsvLoop();") != std::string::npos);
}

TEST_CASE("USB pen CSV writes are serialized and mkdir only runs when parent is missing") {
    const std::string usb = stripComments(readSrc("usb_msc_storage.cpp"));
    CHECK(usb.find("static SemaphoreHandle_t s_fsMutex") != std::string::npos);
    CHECK(usb.find("xSemaphoreTake(s_fsMutex") != std::string::npos);
    CHECK(usb.find("xSemaphoreGive(s_fsMutex)") != std::string::npos);
    // Open first; only on failure create parent folders with an existence check.
    CHECK(usb.find("FILE* f = fopen(full, \"a\");\n    if (!f)") != std::string::npos);
    CHECK(usb.find("if (stat(full, &st) != 0) (void)mkdir(full, 0777);") != std::string::npos);
}

TEST_CASE("sniffer auto-learn, sampling interval, green RX match lines and full RX line limit") {
    const std::string integ = stripComments(readSrc("net_sniffer_integration.cpp"));
    CHECK(integ.find("netSnifferLearnSymbolsFromDevices") != std::string::npos);
    CHECK(integ.find("netSnifferAutoLearnFromDevices") != std::string::npos);
    CHECK(integ.find("if (!(dev[\"enabled\"] | false)) continue;") != std::string::npos);
    CHECK(integ.find("o[\"log_daily\"] = true;") != std::string::npos);
    CHECK(integ.find("raw_sample_interval_s") != std::string::npos);
    CHECK(integ.find("daily_sample_interval_s") != std::string::npos);
    CHECK(integ.find("csvSampleDecide") != std::string::npos);
    CHECK(integ.find("netSnifferSampleDue(seen, now, e->lastRawMs, rawIntervalMs)") != std::string::npos);
    CHECK(integ.find("netSnifferSampleDue(seen, now, e->lastDailyMs, dailyIntervalMs)") != std::string::npos);
    CHECK(integ.find("void netSnifferIntegrationClassify") != std::string::npos);
    CHECK(integ.find("s_dailyRuleLines") != std::string::npos);
    CHECK(integ.find("s_dailySymbolLines") != std::string::npos);
    CHECK(integ.find("s_dailyThrottled") != std::string::npos);
    CHECK(integ.find("s_dailyClockSkipped") != std::string::npos);
    CHECK(integ.find("s_lastDailyRow") != std::string::npos);
    CHECK(integ.find("auto_rule_new_symbols") != std::string::npos);
    CHECK(integ.find("c == '\"'") != std::string::npos);
    CHECK(integ.find("c == '\\\\'") != std::string::npos);
    CHECK(integ.find("if (!formatTimestamp(ts, sizeof(ts))) {") <
          integ.find("csvSampleDecide(obs, rawSampleMs, dailySampleMs"));   // clock checked before consuming sample slot
    CHECK(integ.find("s_lastObsMatched = (daily && hasMatch);") != std::string::npos);
    CHECK(integ.find("\"[MATCH] \"") != std::string::npos);
    const std::string rs = stripComments(readSrc("rs232_config_impl.h"));
    CHECK(rs.find("netSnifferAutoLearnFromDevices()") != std::string::npos);
    const std::string mbh = stripComments(readSrc("webpages/handlers_unified/modbus_handler.cpp"));
    CHECK(mbh.find("netSnifferAutoLearnFromDevices()") != std::string::npos);
    const std::string nsh = stripComments(readSrc("webpages/handlers_unified/net_sniffer_handler.cpp"));
    CHECK(nsh.find("raw_sample_interval_s") != std::string::npos);
    CHECK(nsh.find("daily_sample_interval_s") != std::string::npos);
    const std::string cm = stripComments(readSrc("ConfigManager.cpp"));
    CHECK(cm.find("snifferDoc[\"sniffer\"][\"raw_sample_interval_s\"]") != std::string::npos);
    CHECK(cm.find("snifferDoc[\"sniffer\"][\"daily_sample_interval_s\"]") != std::string::npos);
    const std::string page = stripComments(readSrc("webpages/assets/page_net_sniffer_asset.h"));
    CHECK(page.find("id='snifferRawSampleInterval'") != std::string::npos);
    CHECK(page.find("id='snifferDailySampleInterval'") != std::string::npos);
    CHECK(page.find("raw_sample_interval_s") != std::string::npos);
    CHECK(page.find("daily_sample_interval_s") != std::string::npos);
    CHECK(page.find("data-i18n='snifferQuickGuide'") != std::string::npos);
    CHECK(page.find("data-i18n='snifferDailyHowTitle'") != std::string::npos);
    CHECK(page.find("id='snifferCsvDiag'") != std::string::npos);
    CHECK(page.find("id='snifferLastDaily'") != std::string::npos);
    CHECK(page.find("id='snifferAutoRuleSym'") != std::string::npos);
    CHECK(page.find("snifferThCsvDest") != std::string::npos);
    CHECK(page.find("snifferThInterval") != std::string::npos);
    CHECK(page.find("snifferDestDailyRule") != std::string::npos);
    CHECK(page.find("snifferCsvIntervalText") != std::string::npos);
    CHECK(page.find("snifferAddRuleFromValue") != std::string::npos);
    CHECK(page.find("snifferToggleAllDaily") != std::string::npos);
    const std::string h = stripComments(readSrc("webpages/handlers_unified/net_sniffer_handler.cpp"));
    CHECK(h.find("csv_daily_rule") != std::string::npos);
    CHECK(h.find("csv_daily_symbol") != std::string::npos);
    CHECK(h.find("csv_daily_throttled") != std::string::npos);
    CHECK(h.find("csv_daily_clock_skip") != std::string::npos);
    CHECK(h.find("csv_last_daily") != std::string::npos);
    CHECK(h.find("netSnifferIntegrationClassify(&cobs, &cls)") != std::string::npos);
    CHECK(h.find("auto_rule_new_symbols") != std::string::npos);
    const std::string mon = stripComments(readSrc("webpages/handlers/monitor_buffer_handler.cpp"));
    CHECK(mon.find("readParamInt(request, \"max_bytes\", 0)") != std::string::npos);
    const std::string shared = stripComments(readSrc("web_shared_logic.cpp"));
    CHECK(shared.find("maxBytesWindow = (int)bufferDados.capacity()") != std::string::npos);
    CHECK(shared.find("seen >= limit") != std::string::npos);
    const std::string web = stripComments(readSrc("web_monitor_pages.cpp"));
    CHECK(web.find(".rx-match{") != std::string::npos);
    CHECK(web.find("snifferMarkLines") != std::string::npos);
    CHECK(web.find("[MATCH]") != std::string::npos);
    CHECK(web.find("replace(/\\r/g,'')") != std::string::npos);
    const std::string matchH = stripComments(readSrc("net_sniffer_match.h"));
    CHECK(matchH.find("obs->quality == NET_SNIFFER_QUALITY_DESYNCED") != std::string::npos);
    CHECK(matchH.find("if (obs->quality != NET_SNIFFER_QUALITY_OK) return false;") == std::string::npos);
}

TEST_CASE("sniffer Reset route/button, parser diagnostics, protocol guess column and content probe") {
    const std::string routes = stripComments(readSrc("webpages/routes/web_routes_sniffer.cpp"));
    CHECK(routes.find("registerApiRoute(\"POST\", \"/api/net-sniffer/reset\", handleNetSnifferResetPost)") != std::string::npos);
    const std::string handler = stripComments(readSrc("webpages/handlers_unified/net_sniffer_handler.cpp"));
    CHECK(handler.find("void handleNetSnifferResetPost") != std::string::npos);
    CHECK(handler.find("sharedWebClearReceivedBuffer") != std::string::npos);
    CHECK(handler.find("netSnifferCsvResetState") != std::string::npos);
    CHECK(handler.find("parse_malformed") != std::string::npos);
    CHECK(handler.find("\\\"s7diag\\\"") != std::string::npos);
    CHECK(handler.find("s7diag.sampleLen") != std::string::npos);
    const std::string s7h = stripComments(readSrc("net_sniffer_s7.h"));
    CHECK(s7h.find("netSnifferS7Reject(") != std::string::npos);
    CHECK(s7h.find("NET_SNIFFER_S7_REJ_COUNT") != std::string::npos);
    const std::string nh = stripComments(readSrc("net_sniffer.h"));
    CHECK(nh.find("NET_SNIFFER_S7_REJ_SLOTS") != std::string::npos);
    CHECK(nh.find("NetSnifferS7Diag s7diag;") != std::string::npos);
    CHECK(handler.find("\\\"g\\\":%u") != std::string::npos);
    const std::string integ = stripComments(readSrc("net_sniffer_integration.cpp"));
    CHECK(integ.find("void netSnifferCsvResetState()") != std::string::npos);
    const std::string pg = stripComments(readSrc("webpages/assets/page_net_sniffer_asset.h"));
    CHECK(pg.find("id='snifferReset'") != std::string::npos);
    CHECK(pg.find("customConfirm(snifferT('snifferResetConfirm'") != std::string::npos);
    CHECK(pg.find("id='snifferDiag'") != std::string::npos);
    CHECK(pg.find("id='snifferS7Diag'") != std::string::npos);
    CHECK(pg.find("id='snifferS7p'") != std::string::npos);
    CHECK(handler.find("\\\"s7p\\\"") != std::string::npos);
    const std::string s7plusH = stripComments(readSrc("net_sniffer_s7.h"));
    CHECK(s7plusH.find("netSnifferS7PlusHandleFrame") != std::string::npos);
    CHECK(s7plusH.find("NET_SNIFFER_S7P_FN_COUNT") != std::string::npos);
    CHECK(pg.find("snifferGuessLabel") != std::string::npos);
    CHECK(pg.find("snifferFlowProtoText") != std::string::npos);
    const std::string guess = stripComments(readSrc("net_sniffer_guess.h"));
    CHECK(guess.find("NET_SNIFFER_GUESS_TLS") != std::string::npos);
    CHECK(guess.find("netSnifferGuessFromBytes") != std::string::npos);
    const std::string proto = stripComments(readSrc("net_sniffer_proto.h"));
    CHECK(proto.find("prefix[5] == 0xF0u") != std::string::npos);
    const std::string cpp = stripComments(readSrc("net_sniffer.cpp"));
    CHECK(cpp.find("netSnifferGuessProtocol") != std::string::npos);
    CHECK(cpp.find("s_flowsUnknown") != std::string::npos);
    CHECK(cpp.find("netSnifferModbusRuntimeMalformedTotal") != std::string::npos);
}


TEST_CASE("EMAILDAY stages USB daily CSV to SD, excludes raw SNIFFER, flushes sniffer buffer") {
    const std::string exec = stripComments(readSrc("command_executor.cpp"));
    CHECK(exec.find("_emailDayStageUsbDailyCsvToSd(dateSuf)") != std::string::npos);
    CHECK(exec.find("rawSniffer") != std::string::npos);
    CHECK(exec.find("netSnifferCsvFlushNow()") != std::string::npos);
    const std::string smtp = stripComments(readSrc("smtp_core_impl.h"));
    CHECK(smtp.find("_sniffer_") != std::string::npos);
    const std::string gmail = stripComments(readSrc("google_email.cpp"));
    CHECK(gmail.find("_sniffer_") != std::string::npos);
    const std::string usb = stripComments(readSrc("usb_msc_storage.cpp"));
    CHECK(usb.find("bool usbMscLock(uint32_t timeoutMs)") != std::string::npos);
    CHECK(usb.find("void usbMscUnlock()") != std::string::npos);
}
