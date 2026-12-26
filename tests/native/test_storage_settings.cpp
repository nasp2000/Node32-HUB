// Native tests for the Storage tab body (chatgpt/src/webpages/assets/fragments_storage_asset.cpp)
// and its place inside /printer.
//
// SD-2: a second, dead initSdcardPage() used to ship in the page body; the body
// must stay script-free (auto.js owns the behaviour).
// SD-3: the EMAILDAY/LOGDAY/SENSORDAY card belongs to /recipients, not here.
// T54: storage moved from its own /sdcard page into the Storage tab of /printer;
// the fragment carries no page shell, and the descriptions are one line each.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <Arduino.h>

#include "webpages/assets/fragments_storage_asset.h"
#include "sd_status_flags.h"

#include <cstdio>
#include <string>

#ifndef SRC_DIR_PATH
#define SRC_DIR_PATH "../../chatgpt/src"
#endif

namespace {

std::string body() { return std::string(PAGE_STORAGE_SETTINGS); }

size_t countOf(const std::string& hay, const std::string& needle) {
    size_t n = 0, pos = 0;
    while ((pos = hay.find(needle, pos)) != std::string::npos) { n++; pos += needle.size(); }
    return n;
}

// Characters a reader sees: tags and numeric entities removed.
size_t visibleLen(const std::string& html) {
    size_t n = 0;
    for (size_t i = 0; i < html.size();) {
        if (html[i] == '<') {
            const size_t gt = html.find('>', i);
            i = (gt == std::string::npos) ? html.size() : gt + 1;
        } else if (html.compare(i, 2, "&#") == 0) {
            const size_t semi = html.find(';', i);
            i = (semi == std::string::npos) ? html.size() : semi + 1;
        } else {
            n++; i++;
        }
    }
    return n;
}

std::string readSrc(const char* rel) {
    const std::string path = std::string(SRC_DIR_PATH) + "/" + rel;
    FILE* f = fopen(path.c_str(), "rb");
    REQUIRE_MESSAGE(f != nullptr, "cannot read " << rel);
    std::string out;
    char buf[4096];
    size_t got;
    while ((got = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, got);
    fclose(f);
    return out;
}

} // namespace

TEST_CASE("the fragment is a tab body, not a page") {
    const std::string html = body();
    // No shell, no title, no navigation: /printer provides all of them.
    CHECK(html.find("<div class='page") == std::string::npos);
    CHECK(html.find("<h1") == std::string::npos);
    CHECK(html.find("nav-inicio") == std::string::npos);
    CHECK(html.find("<script") == std::string::npos);
    CHECK(html.find("</script>") == std::string::npos);
    // The first element is the status card auto.js fills.
    const size_t info = html.find("id='sd_info'");
    CHECK(info != std::string::npos);
    CHECK(html.find("<div", 0) < info);
}

TEST_CASE("SD-3: the day-command card stays on /recipients") {
    const std::string html = body();
    CHECK(html.find("data-i18n='sdCommandsTitle'") == std::string::npos);
    CHECK(html.find("EMAILDAY") == std::string::npos);
    CHECK(html.find("LOGDAY") == std::string::npos);
    CHECK(html.find("SENSORDAY") == std::string::npos);
    const size_t settings = html.find("data-i18n='sdSavingTitle'");
    const size_t save = html.find("id='sd_save'");
    CHECK(settings != std::string::npos);
    CHECK(save != std::string::npos);
    CHECK(settings < save);
}

TEST_CASE("the markup auto.js's initSdcardPage() needs is intact") {
    const std::string html = body();
    const char* ids[] = {
        "sd_info", "sd_mount", "sd_unmount", "sd_refresh", "sd_save", "sd_config_msg", "sd_msg",
        "sd_write_pause_ms", "sd_active", "sd_format", "sd_email",
        "sd_cleanup_threshold", "sd_keep_days",
    };
    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
        CHECK(html.find(std::string("id='") + ids[i] + "'") != std::string::npos);
    }
    CHECK(html.find("<option value='1800000' selected>30m</option>") != std::string::npos);
    CHECK(html.find("<option value='0' selected>&#8734;</option>") != std::string::npos);
}

TEST_CASE("SD-4: action feedback target exists, stays empty and sits by the buttons") {
    const std::string html = body();
    CHECK(countOf(html, "id='sd_msg'") == 1);
    const size_t refresh = html.find("id='sd_refresh'");
    const size_t msg = html.find("id='sd_msg'");
    const size_t saving = html.find("data-i18n='sdSavingTitle'");
    REQUIRE(refresh != std::string::npos);
    REQUIRE(msg != std::string::npos);
    REQUIRE(saving != std::string::npos);
    CHECK(refresh < msg);
    CHECK(msg < saving);
    CHECK(html.find("id='sd_msg' class='desc' style='margin-top:10px;text-align:center;font-size:12px' role='status' aria-live='polite'></div>") != std::string::npos);
}

TEST_CASE("T54: every explanation is one short line") {
    const std::string html = body();
    const char* keys[] = {
        "sdInfoBuf", "sdInfoActive", "sdInfoFormat", "sdInfoEmail",
        "sdInfoModes", "sdInfoFolder",
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        const std::string tag = std::string("data-i18n-html='") + keys[i] + "'";
        const size_t at = html.find(tag);
        REQUIRE(at != std::string::npos);
        const size_t end = html.find("</div>", at);
        REQUIRE(end != std::string::npos);
        const size_t textStart = html.find('>', at) + 1;   // skip the opening tag
        const std::string line = html.substr(textStart, end - textStart);
        CHECK(line.find("<br>") == std::string::npos);   // no wrapped paragraph
        CHECK(visibleLen(line) < 120);                   // one short line
    }
    // PSRAM volatility folded into the "where" line, no separate warning block.
    CHECK(html.find("sdInfoPsram") == std::string::npos);
}

TEST_CASE("T54: the shipped EN and PT descriptions are short too") {
    const char* packs[] = {"languages/lang_en_ui.h", "languages/lang_pt_ui.h"};
    const char* keys[] = {
        "sdInfoBuf", "sdInfoActive", "sdInfoFormat", "sdInfoEmail",
        "sdInfoModes", "sdInfoFolder", "sdAutoCleanupNote",
    };
    for (size_t p = 0; p < sizeof(packs) / sizeof(packs[0]); p++) {
        const std::string src = readSrc(packs[p]);
        for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
            const std::string tag = std::string("\"") + keys[i] + "\": \"";
            const size_t at = src.find(tag);
            REQUIRE_MESSAGE(at != std::string::npos, packs[p] << " missing " << keys[i]);
            const size_t start = at + tag.size();
            const size_t end = src.find("\",", start);
            REQUIRE_MESSAGE(end != std::string::npos, packs[p] << " unterminated " << keys[i]);
            const std::string value = src.substr(start, end - start);
            CHECK_MESSAGE(value.find("<br>") == std::string::npos, packs[p] << " " << keys[i]);
            CHECK_MESSAGE(visibleLen(value) < 140, packs[p] << " " << keys[i] << " is " << visibleLen(value));
        }
    }
}

TEST_CASE("T54: /printer renders the fragment as the Storage tab panel") {
    const std::string renderer = readSrc("webpages/renderers/printer_page_renderer.cpp");
    const size_t guard = renderer.find("#if ENABLE_PAGE_SDCARD==1");
    const size_t panel = renderer.find("id='sec-storage'");
    const size_t frag = renderer.find("PAGE_STORAGE_SETTINGS");
    REQUIRE(guard != std::string::npos);
    REQUIRE(panel != std::string::npos);
    REQUIRE(frag != std::string::npos);
    CHECK(guard < panel);              // panel is inside the storage flag
    CHECK(panel < frag);               // wrapper opens before the fragment
    CHECK(renderer.find("#endif", frag) != std::string::npos);

    const std::string asset = readSrc("webpages/assets/page_printer_asset.cpp");
    const char* panels[] = {"sec-system", "sec-language"};
    for (size_t i = 0; i < sizeof(panels) / sizeof(panels[0]); i++) {
        CHECK(asset.find(std::string("id='") + panels[i] + "'") != std::string::npos);
        CHECK(asset.find(std::string("data-panel='") + panels[i] + "'") != std::string::npos);
    }
    // T59: NTP is a block inside the Language panel, not a tab of its own.
    CHECK(asset.find("id='sec-ntp'") == std::string::npos);
    CHECK(asset.find("data-panel='sec-ntp'") == std::string::npos);
    const size_t lang = asset.find("id='sec-language'");
    const size_t tz = asset.find("id='timezone_select'");
    const size_t ntp = asset.find("id='ntp_server'");
    REQUIRE(lang != std::string::npos);
    REQUIRE(tz != std::string::npos);
    REQUIRE(ntp != std::string::npos);
    CHECK(lang < tz);
    CHECK(lang < ntp);
    CHECK(asset.find("data-panel='sec-storage'") != std::string::npos);
    CHECK(asset.find("data-i18n='settTabStorage'") != std::string::npos);
    // Tab labels are translated, never hardcoded Portuguese.
    CHECK(renderer.find("'Nome'") == std::string::npos);
}

TEST_CASE("T59: Home keeps one settings tile, no separate storage shortcut") {
    const std::string home = readSrc("webpages/renderers/home_page_renderer.h");
    CHECK(home.find("navSdcard") == std::string::npos);
    CHECK(home.find("/printer#storage") == std::string::npos);
    CHECK(home.find("systemSectionSettingsButton") != std::string::npos);
}

TEST_CASE("SD-4: /api/sd-status reports disabled for no backend or saving off") {
    CHECK(sdStatusDisabled(true, false));    // user switched saving off
    CHECK(sdStatusDisabled(false, true));    // build without SD
    CHECK(sdStatusDisabled(false, false));
    CHECK_FALSE(sdStatusDisabled(true, true));   // normal: mounted/missing card handled by "mounted"
}

TEST_CASE("Storage tab carries the optional USB pen support toggle") {
    const std::string html = body();
    CHECK(html.find("id='sd_usb_pen_row'") != std::string::npos);
    CHECK(html.find("id='sd_usb_pen'") != std::string::npos);
    CHECK(html.find("data-i18n='sdUsbPen'") != std::string::npos);
    CHECK(html.find("data-i18n-title='sdTipUsbPen'") != std::string::npos);
}

TEST_CASE("Status and Storage surfaces render the USB pen when reported") {
    const std::string st = readSrc("webpages/renderers/status_page_renderer.cpp");
    CHECK(st.find("statusSecUsbPen") != std::string::npos);
    CHECK(st.find("usb_pen_mounted") != std::string::npos);
    const std::string aj = readSrc("webpages/auto_js.h");
    CHECK(aj.find("sdStatusUsbPen") != std::string::npos);
    CHECK(aj.find("usb_pen_mounted") != std::string::npos);
}

TEST_CASE("USB pen status details and delete safety") {
    const std::string usb = readSrc("usb_msc_storage.cpp");
    CHECK(usb.find("(void)mscSyncCache();") != std::string::npos);
    CHECK(usb.find("return mscSyncCache() ? RES_OK : RES_ERROR;") == std::string::npos);
    CHECK(usb.find("storNoteUsbWrite(n)") != std::string::npos);
    const std::string st = readSrc("webpages/renderers/status_page_renderer.cpp");
    CHECK(st.find("usb_pen_active") != std::string::npos);
    CHECK(st.find("usb_pen_format") != std::string::npos);
    CHECK(st.find("usb_pen_write_count_total") != std::string::npos);
    CHECK(st.find("usb_pen_today_writes") != std::string::npos);
    CHECK(st.find("usb_pen_life_used_pct") != std::string::npos);
    CHECK(st.find("_wear(j.usb_pen_life_used_pct,usbAvg)") != std::string::npos);
    const std::string payload = readSrc("system_status_payload.h");
    CHECK(payload.find("usb_pen_avg_writes_day") != std::string::npos);
    CHECK(payload.find("usb_pen_bytes_written_total_mb") != std::string::npos);
    CHECK(payload.find("usb_pen_life_used_pct") != std::string::npos);
    const std::string tasks = readSrc("sd_tasks_impl.h");
    CHECK(tasks.find("storNoteUsbWrite") != std::string::npos);
    CHECK(tasks.find("\"usbtw\"") != std::string::npos);
}

TEST_CASE("T54: printer tab buttons are gated by the same flags as their panels") {
    const std::string renderer = readSrc("webpages/renderers/printer_page_renderer.cpp");
    CHECK(renderer.find("#if ENABLE_PAGE_SDCARD==1\n    out.print(FPSTR(PAGE_PRINTER_TAB_STORAGE));") != std::string::npos);
    CHECK(renderer.find("#if ENABLE_LCD_SCREEN==1\n    out.print(FPSTR(PAGE_PRINTER_TAB_DISPLAY));") != std::string::npos);
    const std::string asset = readSrc("webpages/assets/page_printer_asset.cpp");
    CHECK(asset.find("PAGE_PRINTER_TAB_DISPLAY[] PROGMEM") != std::string::npos);
    CHECK(asset.find("data-panel='sec-display'") != std::string::npos);
    CHECK(asset.find("PAGE_PRINTER_BODY_REST[] PROGMEM") != std::string::npos);
}

TEST_CASE("T59b: pack names and home hero subtitles") {
    const std::string rs232 = readSrc("../packs/pack_rs232.h");
    CHECK(rs232.find("#define PACK_BRAND_NAME \"Node32-RS232\"") != std::string::npos);
    const std::string tcp = readSrc("../packs/pack_node32_tcp.h");
    CHECK(tcp.find("#define PACK_SYSTEM_NAME   \"Node32-TCP\"") != std::string::npos);
    CHECK(tcp.find("#define PACK_BRAND_NAME    \"Node32-TCP\"") != std::string::npos);
    CHECK(tcp.find("#define PACK_EMAIL_SUBJECT \"Node32-TCP\"") != std::string::npos);
    CHECK(tcp.find("Node32-Ethernet") == std::string::npos);
    const std::string usbServer = readSrc("../packs/pack_p4_usb_server.h");
    CHECK(usbServer.find("#define PACK_SYSTEM_NAME \"Node32-USBServer\"") != std::string::npos);
    CHECK(usbServer.find("#define PACK_BRAND_NAME \"Node32-USBServer\"") != std::string::npos);
    CHECK(usbServer.find("#define PACK_EMAIL_SUBJECT \"Node32-USBServer\"") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_FTP_CLIENT 1") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_PAGE_FTP 1") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_USB_MSC_STORAGE 1") != std::string::npos);
    // USB/IP pack trims email/pages/scheduler but keeps the 00:00 daily reboot.
    CHECK(usbServer.find("#define ENABLE_SCHEDULER 0") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_DAILY_REBOOT 1") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_PAGE_COMMANDS 0") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_PAGE_RECIPIENTS 0") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_PAGE_ALERTS 0") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_SMTP 0") != std::string::npos);
    CHECK(usbServer.find("#define ENABLE_GOOGLE_EMAIL 0") != std::string::npos);
    const std::string autoJs = readSrc("webpages/auto_js.h");
    CHECK(autoJs.find("PACK_P4_USB_SERVER") == std::string::npos);
    const std::string home = readSrc("webpages/renderers/home_page_renderer.h");
    CHECK(home.find("TCP/IP Automation Node") != std::string::npos);
    CHECK(home.find("RS232 Automation Node") != std::string::npos);
}

TEST_CASE("DualFile entry moved from Home to File Explorer on every P4 pack") {
    const std::string home = readSrc("webpages/renderers/home_page_renderer.h");
    CHECK(home.find("href='/dualfile'") == std::string::npos);
    const std::string files = readSrc("webpages/handlers/files_page_handler.cpp");
    CHECK(files.find("#if ENABLE_DUALFILE==1") != std::string::npos);
    CHECK(files.find("<div class='actions nav-inicio'><a href='/' class='btn' data-i18n='btnHome' title='Back to the home page' data-i18n-title='filesTipHome'>&#127968; Home</a></div>") != std::string::npos);
    CHECK(files.find("<div class='files-dual-row' style='display:flex;flex-direction:row;flex-wrap:nowrap;align-items:center;justify-content:space-between;gap:12px") != std::string::npos);
    CHECK(files.find("<a href='/dualfile' target='_blank' rel='noopener' class='btn files-dual-btn' style='margin-left:auto;flex:0 0 auto;") != std::string::npos);
    CHECK(files.find("background:linear-gradient(135deg,#2563eb,#1d4ed8)!important") != std::string::npos);
    CHECK(files.find("data-i18n='filesDualDesc'") != std::string::npos);
    CHECK(readSrc("../packs/pack_p4_cnc.h").find("#define ENABLE_DUALFILE 1") != std::string::npos);
    CHECK(readSrc("../packs/pack_p4_usb_server.h").find("#define ENABLE_DUALFILE 1") != std::string::npos);
    CHECK(readSrc("../packs/pack_node32_tcp.h").find("#define ENABLE_DUALFILE 1") != std::string::npos);
    CHECK(readSrc("../packs/pack_p4_cam.h").find("#define ENABLE_DUALFILE 1") != std::string::npos);
}

TEST_CASE("All P4 packs mount USB pens and DualFile browses USB storage") {
    CHECK(readSrc("../packs/pack_p4_cnc.h").find("#define ENABLE_USB_MSC_STORAGE 1") != std::string::npos);
    CHECK(readSrc("setup_impl.h").find("#if ENABLE_USB_MSC_STORAGE==1\n#include \"usb_msc_storage.h\"") != std::string::npos);
    CHECK(readSrc("../packs/pack_p4_cam.h").find("#define ENABLE_USB_MSC_STORAGE 1") != std::string::npos);
    CHECK(readSrc("../packs/pack_p4_usb_server.h").find("#define ENABLE_USB_MSC_STORAGE 1") != std::string::npos);
    CHECK(readSrc("../packs/pack_node32_tcp.h").find("#define ENABLE_USB_MSC_STORAGE 1") != std::string::npos);
    const std::string df = readSrc("webpages/handlers_unified/dualfile_handler.cpp");
    CHECK(df.find("storageType == \"usb\"") != std::string::npos);
    CHECK(df.find("usbMscFileSystem()") != std::string::npos);
    CHECK(df.find("usbMscSpace(total, freeBytes)") != std::string::npos);
    CHECK(df.find("st == \"sd\" && !isSdOperationAllowed()") != std::string::npos);
    CHECK(df.find("if (st == \"sd\") updateSdOperationTime();") != std::string::npos);
    const std::string asset = readSrc("webpages/assets/page_dualfile_asset.h");
    CHECK(asset.find("<option value=\"usb\">USB</option>") != std::string::npos);
    CHECK(asset.find("storages=['sd','flash','psram','usb','ftp']") != std::string::npos);
}

TEST_CASE("DualFile remote FTP panel is writable via FTP Upload config") {
    const std::string df = readSrc("webpages/handlers_unified/dualfile_handler.cpp");
    CHECK(df.find("#include \"../../ftp_client.h\"") != std::string::npos);
    CHECK(df.find("ftpRemoteDirListPage(") != std::string::npos);
    CHECK(df.find("ftpRemoteReadFilePage(") != std::string::npos);
    CHECK(df.find("ftpRemoteStoreBuffer(") != std::string::npos);
    CHECK(df.find("ftpRemoteStoreFile(") != std::string::npos);
    CHECK(df.find("ftpRemoteRetrieveToFile(") != std::string::npos);
    CHECK(df.find("MALLOC_CAP_SPIRAM") != std::string::npos);
    const std::string asset = readSrc("webpages/assets/page_dualfile_asset.h");
    CHECK(asset.find("<option value=\"ftp\">FTP</option>") != std::string::npos);
    CHECK(asset.find("{ label: 'FTP Remote'") != std::string::npos);
    CHECK(asset.find("window.open('/ftp'") == std::string::npos);
    CHECK(asset.find("FTP remote is read-only") == std::string::npos);
    const std::string ftp = readSrc("ftp_client.cpp");
    CHECK(ftp.find("ftpRemoteDirListPage(") != std::string::npos);
    CHECK(ftp.find("ftpRemoteReadFilePage(") != std::string::npos);
    CHECK(ftp.find("ftpRemoteStoreBuffer(") != std::string::npos);
    CHECK(ftp.find("ftpRemoteStoreFile(") != std::string::npos);
    CHECK(ftp.find("ftpRemoteRetrieveToFile(") != std::string::npos);
    CHECK(ftp.find("ftpRemoteMakeDir(") != std::string::npos);
    CHECK(ftp.find("ftpRemoteRename(") != std::string::npos);
    CHECK(ftp.find("ftpRemoteDelete(") != std::string::npos);
    const std::string fh = readSrc("webpages/handlers_unified/files_handler.cpp");
    CHECK(fh.find("st == \"ftp\"") != std::string::npos);
    CHECK(fh.find("ftpRemoteMakeDir(") != std::string::npos);
    CHECK(fh.find("ftpRemoteRename(") != std::string::npos);
    CHECK(fh.find("ftpRemoteDelete(") != std::string::npos);
    const std::string api = readSrc("webpages/handlers/files_api_handler.cpp");
    CHECK(api.find("ftpRemoteReadAll(") != std::string::npos);
}

TEST_CASE("DualFile copies any size safely and uses center status box") {
    const std::string df = readSrc("webpages/handlers_unified/dualfile_handler.cpp");
    CHECK(df.find("if (srcSt == dstSt && src == dst)") != std::string::npos);
    CHECK(df.find("const size_t kBufSize = 32768;") != std::string::npos);
    CHECK(df.find("size_t wr = dstFile.write(buf, rd);") != std::string::npos);
    CHECK(df.find("if (wr != rd) { failReason = \"Write failed\"; break; }") != std::string::npos);
    CHECK(df.find("if (failReason) dstFs.fs->remove(dst.c_str());") != std::string::npos);
    CHECK(df.find("Incomplete upload") != std::string::npos);
    const std::string fh = readSrc("webpages/handlers_unified/files_handler.cpp");
    CHECK(fh.find("(src[0] == '/') ? src") != std::string::npos);
    CHECK(fh.find("bool renamed = fsr.fs->rename(") != std::string::npos);
    CHECK(fh.find("rename_failed") != std::string::npos);
    const std::string asset = readSrc("webpages/assets/page_dualfile_asset.h");
    CHECK(asset.find("function showOperation(") != std::string::npos);
    CHECK(asset.find("function finishOperation(") != std::string::npos);
    CHECK(asset.find("DF_STATUS_I18N") != std::string::npos);
    CHECK(asset.find("function _dfJsonFetch(") != std::string::npos);
    CHECK(asset.find("r.status===429") != std::string::npos);
    CHECK(asset.find("prompt(") == std::string::npos);
    CHECK(asset.find("confirm(") == std::string::npos);
    CHECK(asset.find("copy-start") != std::string::npos);
    CHECK(asset.find("copy-status") != std::string::npos);
    CHECK(asset.find("context-menu") != std::string::npos);
    CHECK(asset.find("onRowContextMenu") != std::string::npos);
    CHECK(df.find("handleDualFileCopyStartPost") != std::string::npos);
    CHECK(df.find("handleDualFileCopyStatusGet") != std::string::npos);
    CHECK(df.find("xTaskCreatePinnedToCore(dualFileCopyTask") != std::string::npos);
}

TEST_CASE("USB Server allowlist and client disconnect wiring") {
    const std::string cfg = readSrc("ConfigManager.cpp");
    CHECK(cfg.find("config[\"usb_server\"][\"allowed_clients\"] = \"\";") != std::string::npos);
    const std::string srv = readSrc("usbip_server.cpp");
    CHECK(srv.find("#include \"usbip_allowlist.h\"") != std::string::npos);
    CHECK(srv.find("rejected by allowlist") != std::string::npos);
    CHECK(srv.find("usbipServerDisconnectClients()") != std::string::npos);
    CHECK(srv.find("MALLOC_CAP_SPIRAM") != std::string::npos);
    const std::string shared = readSrc("web_shared_logic.cpp");
    CHECK(shared.find("active_import_ip") != std::string::npos);
    CHECK(shared.find("allowed_clients_invalido") != std::string::npos);
    const std::string page = readSrc("webpages/assets/page_usb_server_asset.cpp");
    CHECK(page.find("id='usb_server_allowed'") != std::string::npos);
    CHECK(page.find("id='usb_server_disconnect'") != std::string::npos);
    CHECK(page.find("class='usb-card'") != std::string::npos);
    CHECK(page.find("id='usb_server_blocked'") != std::string::npos);
    CHECK(cfg.find("config[\"usb_server\"][\"blocked_devices\"] = \"\";") != std::string::npos);
    CHECK(srv.find("#include \"usb_device_blocklist.h\"") != std::string::npos);
    CHECK(srv.find("usbipServerIsDeviceExported(") != std::string::npos);
    CHECK(shared.find("blocked_devices_invalido") != std::string::npos);
    CHECK(shared.find("exported") != std::string::npos);
    CHECK(srv.find("USBIP_ERR_EACCES") != std::string::npos);
    CHECK(srv.find("s_runtimeCfg.read_only") != std::string::npos);
    CHECK(cfg.find("config[\"usb_server\"][\"read_only\"] = false;") != std::string::npos);
    CHECK(page.find("id='usb_server_read_only'") != std::string::npos);
    CHECK(page.find("read_only") != std::string::npos);
    CHECK(page.find("id='usb_server_aliases'") != std::string::npos);
    CHECK(cfg.find("config[\"usb_server\"][\"device_aliases\"] = \"\";") != std::string::npos);
    CHECK(shared.find("device_aliases_invalido") != std::string::npos);
    CHECK(shared.find("usb_device_aliases.h") != std::string::npos);
    CHECK(readSrc("usb_msc_storage.h").find("usbMscSafeEject()") != std::string::npos);
    CHECK(readSrc("usb_msc_storage.cpp").find("s_req_eject") != std::string::npos);
    CHECK(page.find("id='usb_server_eject_pen'") != std::string::npos);
    CHECK(page.find("id='usb_server_restart_host'") != std::string::npos);
    CHECK(readSrc("webpages/handlers_unified/network_handler.cpp").find("/api/usb-pen-eject") == std::string::npos);
    CHECK(readSrc("webpages/handlers_unified/network_handler.cpp").find("handleUsbPenEjectPost") != std::string::npos);
    CHECK(readSrc("webpages/handlers_unified/network_handler.cpp").find("usbHostRequestRestart()") != std::string::npos);
    CHECK(shared.find("usb_pen_mounted") != std::string::npos);
    CHECK(readSrc("usb_host_manager.h").find("usbHostResetSlot(uint8_t slot)") != std::string::npos);
    CHECK(readSrc("usb_host_manager.cpp").find("s_resetReqSlot") != std::string::npos);
    CHECK(page.find("/api/usb-server-reset-slot") != std::string::npos);
    CHECK(readSrc("webpages/handlers_unified/network_handler.cpp").find("handleUsbServerResetSlotPost") != std::string::npos);
    CHECK(page.find("id='usb_server_howto'") != std::string::npos);
    CHECK(page.find("<summary title=") != std::string::npos);
    CHECK(page.find("data-i18n-title='usbTipHowTo'") != std::string::npos);
    CHECK(page.find("data-i18n='usbServerHowToSummary'") != std::string::npos);
    CHECK(page.find("data-i18n='usbServerHowToStep1'") != std::string::npos);
    CHECK(page.find("data-i18n='usbServerHowToStep2'") != std::string::npos);
    CHECK(page.find("data-i18n='usbServerHowToStep3'") != std::string::npos);
    CHECK(page.find("class='js-board-ip'") != std::string::npos);
    CHECK(page.find("usbip attach -r ") != std::string::npos);
    CHECK(page.find("usbip.exe attach -r ") != std::string::npos);
    CHECK(page.find("usb_server_howto .js-board-ip") != std::string::npos);
}

TEST_CASE("Node32-TCP protocol modules: one active module at a time plus independent sniffer") {
    const std::string hdr = readSrc("tcp_modules.h");
    CHECK(hdr.find("TCP_MOD_MODBUS_TCP") != std::string::npos);
    CHECK(hdr.find("TCP_MOD_S7") != std::string::npos);
    CHECK(hdr.find("TCP_MOD_OMRON") != std::string::npos);
    CHECK(hdr.find("tcpModuleAllowsProtocol") != std::string::npos);
    const std::string cpp = readSrc("tcp_modules.cpp");
    CHECK(cpp.find("configManager.setModbusModuleActive") != std::string::npos);
    CHECK(cpp.find("modbusRuntimeApplyActiveProtocol()") != std::string::npos);
    CHECK(cpp.find("if (proto == 0u) return TCP_MOD_MODBUS_TCP") != std::string::npos);
    CHECK(cpp.find("deriveFromDevices") != std::string::npos);
    const std::string poll = readSrc("modbus_poll.cpp");
    CHECK(poll.find("if (!tcpModuleAllowsProtocol(dev.protocol)) return;") != std::string::npos);
    const std::string runtime = readSrc("modbus_runtime.cpp");
    CHECK(runtime.find("bool modbusShouldRunPollTask()") != std::string::npos);
    CHECK(runtime.find("bool modbusShouldRunSlave()") != std::string::npos);
    CHECK(runtime.find("modbusAnyEnabledOmron") != std::string::npos);
    const std::string cfg = readSrc("ConfigManager.h");
    CHECK(cfg.find("getModbusModuleActive") != std::string::npos);
    CHECK(cfg.find("setModbusModuleFlags") != std::string::npos);
    const std::string h = readSrc("webpages/handlers_unified/tcp_modules_handler.cpp");
    CHECK(h.find("action == \"activate\"") != std::string::npos);
    CHECK(h.find("handleTcpModulesGet") != std::string::npos);
    const std::string page = readSrc("webpages/assets/page_protocols_asset.h");
    CHECK(page.find("PAGE_PROTOCOLS_HTML") != std::string::npos);
    CHECK(page.find("/api/tcp-modules") != std::string::npos);
    const std::string home = readSrc("webpages/renderers/home_page_renderer.h");
    CHECK(home.find("homeProtocols") != std::string::npos);
    CHECK(home.find("tcpModulesActive()") != std::string::npos);
    CHECK(home.find("tcpModulesActive() == TCP_MOD_MODBUS_TCP") != std::string::npos);
    const std::string routes = readSrc("webpages/routes/web_routes_config.cpp");
    CHECK(routes.find("/api/tcp-modules") != std::string::npos);
    CHECK(routes.find("registerPageGet(\"/protocols\"") != std::string::npos);
    const std::string handler = readSrc("webpages/handlers_unified/modbus_handler.cpp");
    CHECK(handler.find("module_active") != std::string::npos);
    CHECK(handler.find("modbusShouldRunPollTask()") != std::string::npos);
    const std::string hud = readSrc("webpages/handlers_unified/modbus_handler.cpp");
    CHECK(hud.find("tcpModuleAllowsProtocol(0u)") != std::string::npos);
}
