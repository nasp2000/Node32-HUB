#pragma once
#include <Arduino.h>
#include "../../feature_flags.h"

enum ApiFeat : uint8_t {
  F_NONE = 0,
  F_RS232 = 1,
  F_SNIFFER = 2,
  F_MODBUS = 3,
  F_SENSORS = 4,
  F_PROXIMITY = 5,
  F_SDCARD = 6,
  F_OTA = 7,
  F_GRBL = 8,
  F_CAMERA = 9,
  F_UDA1334A = 10,
  F_DO_OUT = 11,
  F_TELNET = 12,
  F_ETHERNET = 13,
  F_MQ135 = 14,
  F_DEBUG_API = 15,
  F_IR = 16,
  F_WEATHER = 17,
  F_NET_SNIFFER = 18,
  F_CAN = 19,
  F_DUALFILE = 20,
  F_TDK = 21,
  F_TOUCH7 = 22,
  F_USB_SERVER = 23,
  F_UNIKON = 24,
  F_BRICON = 25,
  F_BUZZER = 26,
  F_IPG = 27,
  F_FTP = 28,
  F_HX711 = 29,
  F_INA226 = 30,
  F_MAX31865 = 31,
  F_SOUND = 32,
  F_BH1750 = 33,
  F_DISPLAY = 34,
};

struct ApiRow {
  uint8_t feat;   // ApiFeat
  char method;    // G P D
  const char* route;
  const char* key;   // i18n key (also used as stable id)
  const char* name;  // EN fallback name
};

struct ApiSec {
  uint8_t feat;   // section-level gate
  const char* i18n;
  const char* title; // EN fallback (short)
  const ApiRow* rows;
  uint8_t count;
};

static const ApiRow API_ROWS_0[] PROGMEM = {
  {F_NONE, 'G', "/api/status", "apiRefDescAStatus", "System state (IP, heap, version, uptime)"},
  {F_NONE, 'G', "/api/nvs-stats", "apiRefDescANvsStats", "NVS storage usage"},
  {F_NONE, 'G', "/api/monitor-status", "apiRefDescAMonitorStatus", "Monitor session state"},
  {F_NONE, 'G', "/api/received-text", "apiRefDescAReceivedText", "Received text buffer (RS232/LPT)"},
  {F_NONE, 'G', "/api/serial-monitor", "apiRefDescASerialMonitor", "Serial monitor buffer as JSON"},
  {F_NONE, 'P', "/api/monitor-open", "apiRefDescAMonitorOpen", "Opens a monitor session"},
  {F_NONE, 'P', "/api/monitor-close", "apiRefDescAMonitorClose", "Closes the monitor session"},
  {F_NONE, 'P', "/api/clear-buffer", "apiRefDescAClearBuffer", "Clears the reception buffer"},
  {F_NONE, 'G', "/api/sensor-flags", "apiRefDescASensorFlags", "Sensor enable flags"},
  {F_NONE, 'G', "/api/self-test", "apiRefDescASelfTest", "Full device audit (features, pages, config health, modules)"},
  {F_NONE, 'G', "/api/test-manifest", "apiRefDescATestManifest", "Test contract for the AI agent (device, capabilities, pages, api)"},
  {F_NONE, 'G', "/api/health", "apiRefDescAHealth", "Health check (minimal status)"},
  {F_NONE, 'G', "/api/i2c-scan", "apiRefDescAI2cScan", "I2C bus scan result"},
  {F_NONE, 'G', "/api/selftest", "apiRefDescASelftest", "Self-test report (alias)"},
  {F_DISPLAY, 'G', "/api/display", "apiRefDescADisplay", "Display/OLED configuration"},
  {F_DISPLAY, 'P', "/api/display", "apiRefDescADisplay02", "Saves display/OLED configuration"},
  {F_BUZZER, 'G', "/api/buzzer-config", "apiRefDescABuzzerConfig", "Buzzer configuration"},
  {F_BUZZER, 'P', "/api/buzzer-stop", "apiRefDescABuzzerStop", "Stops the buzzer"},
  {F_NONE, 'G', "/api/bootstrap-status", "apiRefDescABootstrapStatus", "Bootstrap status (startup diagnostics)"},
  {F_NONE, 'G', "/api/heap-snapshot", "apiRefDescAHeapSnapshot", "Heap snapshot (memory usage by region)"},
  {F_NONE, 'G', "/api/version", "apiRefDescAVersion", "Firmware version and build info"},
  {F_NONE, 'G', "/api/status-basic", "apiRefDescAStatusBasic", "Basic system status (lightweight)"},
  {F_BUZZER, 'P', "/api/buzzer-test", "apiRefDescABuzzerTest", "Runs a buzzer test pattern"},
  {F_NONE, 'G', "/api-reference", "apiRefDescAApiReference", "This API reference page"},
};

static const ApiRow API_ROWS_1[] PROGMEM = {
  {F_NONE, 'G', "/api/config", "apiRefDescAConfig", "Reads config per section (required: ?section=wifi|email|rs232|system|recipients|scheduler)"},
  {F_NONE, 'P', "/api/config", "apiRefDescAConfig02", "Saves config per section (section is required in the payload)"},
  {F_NONE, 'G', "/api/configs", "apiRefDescAConfigs", "List of config snapshots (backup/restore)"},
  {F_NONE, 'G', "/api/lang", "apiRefDescALang", "Active language JSON for i18n"},
  {F_NONE, 'P', "/api/datetime-set", "apiRefDescADatetimeSet", "Sets device date/time"},
  {F_NONE, 'G', "/api/config/email", "apiRefDescAConfigEmail", "Email configuration"},
  {F_NONE, 'G', "/api/config/printer", "apiRefDescAConfigPrinter", "Printer configuration"},
  {F_NONE, 'G', "/api/config/rs232", "apiRefDescAConfigRs232", "RS232 configuration"},
  {F_NONE, 'G', "/api/config/structures", "apiRefDescAConfigStructures", "Structures configuration"},
  {F_NONE, 'G', "/api/config/wifi", "apiRefDescAConfigWifi", "WiFi configuration"},
};

static const ApiRow API_ROWS_2[] PROGMEM = {
  {F_NONE, 'G', "/api/rs232-templates", "apiRefDescARs232Templates", "Lists RS232 templates"},
  {F_NONE, 'P', "/api/rs232-templates", "apiRefDescARs232Templates02", "Creates/updates an RS232 template"},
  {F_NONE, 'D', "/api/rs232-templates", "apiRefDescARs232Templates03", "Removes a template by name"},
  {F_NONE, 'P', "/api/rs232-apply", "apiRefDescARs232Apply", "Applies a template as active config"},
  {F_NONE, 'G', "/api/rs232-status", "apiRefDescARs232Status", "RS232 port state (baud, parity, etc.)"},
  {F_NONE, 'P', "/api/test-rs232", "apiRefDescATestRs232", "Sends a test string via RS232"},
  {F_NONE, 'P', "/api/rs232/persist-current-template", "apiRefDescARs232PersistCurrentTemplate", "Persists the current RS232 config as a template"},
  {F_NONE, 'P', "/api/rs232-command", "apiRefDescARs232Command", "Sends an RS232 command"},
  {F_NONE, 'G', "/api/rs232-cols", "apiRefDescARs232Cols", "RS232 chart column settings"},
  {F_NONE, 'G', "/api/rs232-history-files", "apiRefDescARs232HistoryFiles", "Lists RS232 history files on SD"},
  {F_NONE, 'G', "/api/rs232-history", "apiRefDescARs232History", "RS232 history data (paginated)"},
  {F_RS232, 'G', "/api/rs232-modules", "apiRefDescARs232Modules", "Lists RS232 modules/profiles"},
  {F_RS232, 'P', "/api/rs232-modules", "apiRefDescARs232Modules02", "Activates an RS232 module/profile"},
};

static const ApiRow API_ROWS_3[] PROGMEM = {
  {F_NONE, 'G', "/api/wifi-scan", "apiRefDescAWifiScan", "Scans for available WiFi networks"},
  {F_NONE, 'G', "/api/wifi-status", "apiRefDescAWifiStatus", "Current WiFi link state"},
  {F_NONE, 'G', "/api/wifi-intelligent-status", "apiRefDescAWifiIntelligentStatus", "Hybrid manager state (STA+AP)"},
  {F_NONE, 'G', "/api/wifi-runtime-status", "apiRefDescAWifiRuntimeStatus", "WiFi runtime state (disabled, connected, IP, SSID)"},
  {F_NONE, 'G', "/api/config/saved_networks", "apiRefDescAConfigSavedNetworks", "Lists saved WiFi profiles"},
  {F_NONE, 'P', "/api/config/saved_networks", "apiRefDescAConfigSavedNetworks02", "Adds/updates a saved WiFi profile"},
  {F_NONE, 'D', "/api/config/saved_networks", "apiRefDescAConfigSavedNetworks03", "Removes a WiFi profile"},
  {F_NONE, 'G', "/api/config/access-point", "apiRefDescAConfigAccessPoint", "AP mode configuration"},
  {F_NONE, 'P', "/api/config/access-point", "apiRefDescAConfigAccessPoint02", "Saves the AP mode configuration"},
  {F_NONE, 'P', "/api/wifi-reconnect", "apiRefDescAWifiReconnect", "Forces a WiFi reconnect"},
  {F_NONE, 'P', "/api/wifi-switch-network", "apiRefDescAWifiSwitchNetwork", "Switches to a specific saved network"},
  {F_NONE, 'P', "/api/wifi-disable", "apiRefDescAWifiDisable", "Disables WiFi at runtime and persists the disable flag"},
  {F_NONE, 'P', "/api/wifi-enable", "apiRefDescAWifiEnable", "Re-enables the WiFi flag (reboot needed to apply the driver)"},
  {F_NONE, 'P', "/api/wifi-force-ap", "apiRefDescAWifiForceAp", "Forces AP mode"},
  {F_NONE, 'P', "/api/wifi-disable-ap", "apiRefDescAWifiDisableAp", "Disables AP mode"},
  {F_NONE, 'P', "/api/clear-ap-lock", "apiRefDescAClearApLock", "Clears the AP lock (re-enables STA attempts)"},
  {F_TELNET, 'G', "/api/telnet-status", "apiRefDescATelnetStatus", "Telnet server state"},
  {F_TELNET, 'P', "/api/telnet-toggle", "apiRefDescATelnetToggle", "Enables/disables Telnet"},
  {F_ETHERNET, 'G', "/api/eth-status", "apiRefDescAEthStatus", "Ethernet link state (W5500)"},
  {F_ETHERNET, 'P', "/api/eth-config", "apiRefDescAEthConfig", "Saves Ethernet config (static IP, gateway)"},
  {F_TELNET, 'P', "/api/telnet-config", "apiRefDescATelnetConfig", "Saves Telnet configuration"},
  {F_USB_SERVER, 'G', "/api/usb-server-status", "apiRefDescAUsbServerStatus", "USB server status"},
  {F_USB_SERVER, 'G', "/api/usb-server-config", "apiRefDescAUsbServerConfig", "USB server configuration"},
  {F_USB_SERVER, 'G', "/api/usb-server-devices", "apiRefDescAUsbServerDevices", "USB server connected devices"},
  {F_USB_SERVER, 'P', "/api/usb-server-config", "apiRefDescAUsbServerConfig02", "Saves USB server configuration"},
  {F_USB_SERVER, 'P', "/api/usb-server-disconnect", "apiRefDescAUsbServerDisconnect", "Disconnects USB/IP clients"},
  {F_USB_SERVER, 'P', "/api/usb-pen-eject", "apiRefDescAUsbPenEject", "Safely eject the mounted USB pen"},
  {F_USB_SERVER, 'P', "/api/usb-server-restart-host", "apiRefDescAUsbServerRestartHost", "Restart the USB host (re-enumerate)"},
  {F_USB_SERVER, 'P', "/api/usb-server-reset-slot", "apiRefDescAUsbServerResetSlot", "Reset one USB slot (re-enumerate)"},
};

static const ApiRow API_ROWS_4[] PROGMEM = {
  {F_NONE, 'P', "/api/email-test", "apiRefDescAEmailTest", "Sends a test email"},
  {F_NONE, 'G', "/api/recipients", "apiRefDescARecipients", "Lists all email recipients"},
  {F_NONE, 'G', "/api/recipient-slots", "apiRefDescARecipientSlots", "Recipient slot capacity"},
  {F_NONE, 'G', "/api/recipient-slot", "apiRefDescARecipientSlot", "Gets a recipient slot by index"},
  {F_NONE, 'P', "/api/recipient-slot", "apiRefDescARecipientSlot02", "Saves a recipient slot"},
  {F_NONE, 'P', "/api/inactivity-alert-config", "apiRefDescAInactivityAlertConfig", "Inactivity alert configuration"},
  {F_NONE, 'G', "/api/emailday-extra-emails", "apiRefDescAEmaildayExtraEmails", "Extra recipients for the SD daily report"},
  {F_NONE, 'P', "/api/emailday-extra-emails", "apiRefDescAEmaildayExtraEmails02", "Saves extra recipients for the SD daily report"},
  {F_NONE, 'G', "/api/logday-extra-emails", "apiRefDescALogdayExtraEmails", "Extra recipients for the logs daily report"},
  {F_NONE, 'P', "/api/logday-extra-emails", "apiRefDescALogdayExtraEmails02", "Saves extra recipients for the logs daily report"},
  {F_NONE, 'P', "/api/email-reset", "apiRefDescAEmailReset", "Resets email state/counters"},
  {F_NONE, 'P', "/api/inactivity-alert-test", "apiRefDescAInactivityAlertTest", "Sends a test inactivity alert"},
  {F_NONE, 'G', "/api/oee-alert-config", "apiRefDescAOeeAlertConfig", "OEE alert configuration"},
  {F_NONE, 'P', "/api/oee-alert-config", "apiRefDescAOeeAlertConfig02", "Saves OEE alert configuration"},
};

static const ApiRow API_ROWS_26[] PROGMEM = {
  {F_FTP, 'G', "/api/ftp-status", "apiRefDescAFtpStatus", "FTP client status"},
  {F_FTP, 'P', "/api/ftp-test", "apiRefDescAFtpTest", "Tests FTP connection"},
  {F_FTP, 'P', "/api/ftp-upload-now", "apiRefDescAFtpUploadNow", "Triggers an FTP upload now"},
  {F_FTP, 'G', "/api/ftp-folders", "apiRefDescAFtpFolders", "Lists FTP folders"},
};

static const ApiRow API_ROWS_5[] PROGMEM = {
  {F_NONE, 'G', "/api/scheduled-command-slots", "apiRefDescAScheduledCommandSlots", "Lists interval-scheduled commands"},
  {F_NONE, 'G', "/api/scheduled-command-slot", "apiRefDescAScheduledCommandSlot", "Gets a command slot by index"},
  {F_NONE, 'P', "/api/scheduled-command-slot", "apiRefDescAScheduledCommandSlot02", "Saves a scheduled command slot"},
  {F_NONE, 'G', "/api/scheduled-datetime-slots", "apiRefDescAScheduledDatetimeSlots", "Lists date/time-scheduled commands"},
  {F_NONE, 'G', "/api/scheduled-datetime-slot", "apiRefDescAScheduledDatetimeSlot", "Gets a date/time slot by index"},
  {F_NONE, 'P', "/api/scheduled-datetime-slot", "apiRefDescAScheduledDatetimeSlot02", "Saves a date/time slot"},
  {F_NONE, 'G', "/api/daily-reboot", "apiRefDescADailyReboot", "Daily reboot configuration"},
  {F_NONE, 'P', "/api/daily-reboot", "apiRefDescADailyReboot02", "Saves the daily reboot time"},
  {F_NONE, 'P', "/api/system-command", "apiRefDescASystemCommand", "Runs a system command"},
  {F_MODBUS, 'P', "/api/modbus-command", "apiRefDescAModbusCommand", "Runs a Modbus command"},
};

static const ApiRow API_ROWS_6[] PROGMEM = {
  {F_NONE, 'G', "/api/sensor-config", "apiRefDescASensorConfig", "Full sensor configuration"},
  {F_NONE, 'P', "/api/sensor-config", "apiRefDescASensorConfig02", "Saves the sensor configuration"},
  {F_NONE, 'G', "/api/sensor-slots", "apiRefDescASensorSlots", "Sensor slots and last values"},
  {F_NONE, 'P', "/api/sensor-measure", "apiRefDescASensorMeasure", "Triggers an immediate sensor reading"},
  {F_NONE, 'P', "/api/sensor-reset-stats", "apiRefDescASensorResetStats", "Resets the min/max/avg accumulators"},
  {F_NONE, 'P', "/api/sensor-flush", "apiRefDescASensorFlush", "Forces the pending SD write"},
  {F_NONE, 'G', "/api/sensor-history", "apiRefDescASensorHistory", "SD sensor history (paginated)"},
  {F_NONE, 'G', "/api/sensor-history-files", "apiRefDescASensorHistoryFiles", "Lists sensor history files"},
  {F_NONE, 'G', "/api/sensor-history-file", "apiRefDescASensorHistoryFile", "Downloads a history file"},
  {F_NONE, 'G', "/api/chart-caps", "apiRefDescAChartCaps", "Chart capabilities (PSRAM, max slots)"},
  {F_NONE, 'P', "/api/sensor-charts-session", "apiRefDescASensorChartsSession", "Opens a live charts session"},
  {F_NONE, 'P', "/api/sensor-charts-heartbeat", "apiRefDescASensorChartsHeartbeat", "Charts session heartbeat"},
  {F_NONE, 'D', "/api/sensor-charts-session", "apiRefDescASensorChartsSession02", "Closes the charts session"},
  {F_NONE, 'P', "/api/sensor-charts-session-end", "apiRefDescASensorChartsSessionEnd", "Ends the charts session (alternative to DELETE)"},
  {F_MQ135, 'G', "/api/mq135-config", "apiRefDescAMq135Config", "MQ-135 sensor configuration"},
  {F_MQ135, 'P', "/api/mq135-config", "apiRefDescAMq135Config02", "Saves the MQ-135 configuration"},
  {F_MQ135, 'P', "/api/mq135-measure", "apiRefDescAMq135Measure", "Immediate MQ-135 reading"},
  {F_MQ135, 'P', "/api/mq135-calibrate-r0", "apiRefDescAMq135CalibrateR0", "Ro calibration in clean air"},
  {F_NONE, 'P', "/api/sensor-history-compact", "apiRefDescASensorHistoryCompact", "Compacts/cleans sensor history"},
  {F_HX711, 'G', "/api/hx711-config", "apiRefDescAHx711Config", "HX711 scale configuration"},
  {F_HX711, 'P', "/api/hx711-measure", "apiRefDescAHx711Measure", "Immediate HX711 reading"},
  {F_HX711, 'P', "/api/hx711-tare", "apiRefDescAHx711Tare", "Tares the HX711 scale"},
  {F_INA226, 'G', "/api/ina226-config", "apiRefDescAIna226Config", "INA226 configuration"},
  {F_INA226, 'P', "/api/ina226-measure", "apiRefDescAIna226Measure", "Immediate INA226 reading"},
  {F_MAX31865, 'G', "/api/max31865-config", "apiRefDescAMax31865Config", "MAX31865 configuration"},
  {F_MAX31865, 'P', "/api/max31865-measure", "apiRefDescAMax31865Measure", "Immediate MAX31865 reading"},
  {F_SOUND, 'G', "/api/sound-config", "apiRefDescASoundConfig", "Sound sensor configuration"},
  {F_SOUND, 'P', "/api/sound-measure", "apiRefDescASoundMeasure", "Immediate sound sensor reading"},
  {F_BH1750, 'G', "/api/bh1750-config", "apiRefDescABh1750Config", "BH1750 light sensor configuration"},
  {F_BH1750, 'P', "/api/bh1750-measure", "apiRefDescABh1750Measure", "Immediate BH1750 reading"},
};

static const ApiRow API_ROWS_7[] PROGMEM = {
  {F_NONE, 'G', "/api/proximity", "apiRefDescAProximity", "Counter state (all channels)"},
  {F_NONE, 'G', "/api/proximity/config", "apiRefDescAProximityConfig", "Channel configuration (GPIO, mode, goal…)"},
  {F_NONE, 'P', "/api/proximity/config", "apiRefDescAProximityConfig02", "Saves the channel configuration"},
  {F_NONE, 'P', "/api/proximity/reset", "apiRefDescAProximityReset", "Resets one channel counter"},
  {F_NONE, 'P', "/api/proximity/reset-all", "apiRefDescAProximityResetAll", "Resets all counters"},
  {F_NONE, 'G', "/api/proximity/shift-config", "apiRefDescAProximityShiftConfig", "Shift configuration"},
  {F_NONE, 'P', "/api/proximity/shift-config", "apiRefDescAProximityShiftConfig02", "Saves the shift configuration"},
  {F_NONE, 'G', "/api/proximity/shiftday-emails", "apiRefDescAProximityShiftdayEmails", "Shift-day report emails"},
  {F_NONE, 'P', "/api/proximity/shiftday-emails", "apiRefDescAProximityShiftdayEmails02", "Saves the shift-day report emails"},
  {F_NONE, 'G', "/api/proximity-chart-files", "apiRefDescAProximityChartFiles", "Proximity chart files on SD"},
  {F_NONE, 'G', "/api/proximity-chart-cols", "apiRefDescAProximityChartCols", "Proximity chart columns"},
  {F_NONE, 'G', "/api/proximity-chart-data", "apiRefDescAProximityChartData", "Proximity chart data"},
  {F_DO_OUT, 'G', "/api/proximity/tca9554", "apiRefDescAProximityTca9554", "TCA9554 output relay configuration (DO)"},
  {F_DO_OUT, 'P', "/api/proximity/tca9554", "apiRefDescAProximityTca955402", "Saves the TCA9554 relay configuration"},
  {F_PROXIMITY, 'G', "/api/proximity/events", "apiRefDescAProximityEvents", "Proximity event log"},
  {F_PROXIMITY, 'G', "/api/proximity/oee", "apiRefDescAProximityOee", "OEE summary from proximity"},
  {F_PROXIMITY, 'G', "/api/proximity/shift-history", "apiRefDescAProximityShiftHistory", "Shift history"},
  {F_PROXIMITY, 'P', "/api/proximity/reset-total", "apiRefDescAProximityResetTotal", "Resets total counter"},
  {F_PROXIMITY, 'P', "/api/proximity/oee-reset", "apiRefDescAProximityOeeReset", "Resets OEE counters"},
  {F_PROXIMITY, 'P', "/api/proximity/test-email", "apiRefDescAProximityTestEmail", "Sends a proximity test email"},
  {F_PROXIMITY, 'P', "/api/proximity/save-all", "apiRefDescAProximitySaveAll", "Saves all proximity settings"},
};

static const ApiRow API_ROWS_8[] PROGMEM = {
  {F_NONE, 'G', "/api/modbus/config", "apiRefDescAModbusConfig", "Modbus configuration (devices + registers)"},
  {F_NONE, 'P', "/api/modbus/config", "apiRefDescAModbusConfig02", "Saves the Modbus RTU configuration"},
  {F_NONE, 'G', "/api/modbus/live", "apiRefDescAModbusLive", "Live values of the Modbus registers"},
  {F_NONE, 'P', "/api/modbus/poll-now", "apiRefDescAModbusPollNow", "Forces an immediate Modbus read"},
  {F_NONE, 'P', "/api/modbus/rtu-write", "apiRefDescAModbusRtuWrite", "Writes an RTU/TCP register by slaveId+addr"},
  {F_NONE, 'P', "/api/modbus/write", "apiRefDescAModbusWrite", "Writes a register by deviceIndex+regIndex"},
  {F_NONE, 'P', "/api/modbus/scan-rtu", "apiRefDescAModbusScanRtu", "Starts an RTU bus scan (IDs 1–247)"},
  {F_NONE, 'G', "/api/modbus/scan-status", "apiRefDescAModbusScanStatus", "Scan progress and devices found"},
  {F_NONE, 'P', "/api/modbus/scan-stop", "apiRefDescAModbusScanStop", "Cancels the running scan"},
  {F_NONE, 'P', "/api/modbus/scan-tcp", "apiRefDescAModbusScanTcp", "TCP subnet scan (port 502)"},
  {F_NONE, 'G', "/api/modbus/stats", "apiRefDescAModbusStats", "Poll/error statistics per device"},
  {F_NONE, 'P', "/api/modbus/reset-stats", "apiRefDescAModbusResetStats", "Resets the poll/error counters"},
  {F_NONE, 'G', "/api/modbus-chart-files", "apiRefDescAModbusChartFiles", "Modbus chart files on SD"},
  {F_NONE, 'G', "/api/modbus-chart-cols", "apiRefDescAModbusChartCols", "Modbus chart columns"},
  {F_NONE, 'G', "/api/modbus-chart-data", "apiRefDescAModbusChartData", "Modbus chart data"},
};

static const ApiRow API_ROWS_9[] PROGMEM = {
  {F_NONE, 'G', "/api/sd-status", "apiRefDescASdStatus", "Presence, free space and mount state"},
  {F_NONE, 'G', "/api/sd-buffers", "apiRefDescASdBuffers", "SD write buffer state"},
  {F_NONE, 'G', "/api/sdcard-config", "apiRefDescASdcardConfig", "SD pipeline configuration (folders, sizes)"},
  {F_NONE, 'P', "/api/sdcard-config-save", "apiRefDescASdcardConfigSave", "Saves the SD pipeline configuration"},
  {F_NONE, 'P', "/api/sd-action", "apiRefDescASdAction", "SD administrative action (flush, rotate, etc.)"},
  {F_NONE, 'P', "/api/storage-retry-sd", "apiRefDescAStorageRetrySd", "Retries the SD initialization"},
  {F_NONE, 'P', "/api/sd/mount", "apiRefDescASdMount", "Mounts the SD card"},
  {F_NONE, 'P', "/api/sd/unmount", "apiRefDescASdUnmount", "Unmounts the SD card"},
  {F_NONE, 'G', "/api/sd/download", "apiRefDescASdDownload", "SD file download (streaming)"},
  {F_NONE, 'P', "/api/sd/create-file", "apiRefDescASdCreateFile", "Creates a new file on SD"},
  {F_NONE, 'P', "/api/sd/create-dir", "apiRefDescASdCreateDir", "Creates a new directory on SD"},
  {F_NONE, 'P', "/api/sd/rename", "apiRefDescASdRename", "Renames a file or directory"},
  {F_NONE, 'P', "/api/sd/delete", "apiRefDescASdDelete", "Removes a file or directory"},
  {F_NONE, 'P', "/api/sd/delete-multiple", "apiRefDescASdDeleteMultiple", "Removes multiple files at once"},
  {F_SDCARD, 'P', "/api/sd/mutex-reset", "apiRefDescASdMutexReset", "Resets the SD mutex"},
  {F_SDCARD, 'P', "/api/sd/reset-write-counter", "apiRefDescASdResetWriteCounter", "Resets the SD write counter"},
};

static const ApiRow API_ROWS_10[] PROGMEM = {
  {F_NONE, 'P', "/api/enable-ota", "apiRefDescAEnableOta", "Opens the OTA update window (temporary, auth required)"},
  {F_NONE, 'P', "/api/firmware-upload", "apiRefDescAFirmwareUpload", "Uploads a .bin file (multipart)"},
  {F_NONE, 'P', "/api/restart", "apiRefDescARestart", "Restarts the ESP32"},
  {F_NONE, 'P', "/api/factory-reset", "apiRefDescAFactoryReset", "Erases NVS and restarts (factory reset)"},
  {F_NONE, 'P', "/api/test", "apiRefDescATest", "Connectivity ping"},
  {F_DEBUG_API, 'G', "/api/db25-inject", "apiRefDescADb25Inject", "Injects test data into the DB25/LPT emulator"},
};

static const ApiRow API_ROWS_11[] PROGMEM = {
  {F_NONE, 'G', "/api/grbl/status", "apiRefDescAGrblStatus", "GRBL state (stream, positions, USB, errors)"},
  {F_NONE, 'G', "/api/grbl/debug", "apiRefDescAGrblDebug", "Dumps the PSRAM debug ring buffer"},
  {F_NONE, 'G', "/api/grbl/control-token", "apiRefDescAGrblControlToken", "Write token for concurrent control"},
  {F_NONE, 'G', "/api/grbl/events", "apiRefDescAGrblEvents", "SSE: console, production and state events"},
  {F_NONE, 'G', "/api/grbl/list-gcode", "apiRefDescAGrblListGcode", "Lists G-code files in /gcode/ on SD"},
  {F_NONE, 'G', "/api/grbl/read-gcode-text", "apiRefDescAGrblReadGcodeText", "Streams the text content of a G-code file"},
  {F_NONE, 'G', "/api/grbl/frame-bbox", "apiRefDescAGrblFrameBbox", "2D bounding box of a G-code file"},
  {F_NONE, 'G', "/api/grbl/psram-file", "apiRefDescAGrblPsramFile", "Info of the file loaded in PSRAM"},
  {F_NONE, 'G', "/api/grbl/psram-read-text", "apiRefDescAGrblPsramReadText", "PSRAM buffer content as text"},
  {F_NONE, 'P', "/api/grbl/send", "apiRefDescAGrblSend", "Sends a raw command to GRBL"},
  {F_NONE, 'P', "/api/grbl/stream", "apiRefDescAGrblStream", "Starts streaming an SD file to GRBL"},
  {F_NONE, 'P', "/api/grbl/queue-start", "apiRefDescAGrblQueueStart", "Runs an inline queue of G-code commands"},
  {F_NONE, 'P', "/api/grbl/queue-stop", "apiRefDescAGrblQueueStop", "Stops the local queue execution"},
  {F_NONE, 'P', "/api/grbl/pause", "apiRefDescAGrblPause", "Pauses the active GRBL stream"},
  {F_NONE, 'P', "/api/grbl/resume", "apiRefDescAGrblResume", "Resumes the paused GRBL stream"},
  {F_NONE, 'P', "/api/grbl/cancel", "apiRefDescAGrblCancel", "Cancels the active GRBL job/stream"},
  {F_NONE, 'P', "/api/grbl/poll-interval", "apiRefDescAGrblPollInterval", "Sets the state poll interval (ms)"},
  {F_NONE, 'P', "/api/grbl/usb-restart", "apiRefDescAGrblUsbRestart", "Restarts the USB Host stack"},
  {F_NONE, 'P', "/api/grbl/usb-line-coding", "apiRefDescAGrblUsbLineCoding", "Configures CDC (baud, data, stop, parity)"},
  {F_NONE, 'P', "/api/grbl/auto-detect-baud", "apiRefDescAGrblAutoDetectBaud", "Detects the baud rate automatically"},
  {F_NONE, 'P', "/api/grbl/create-dir", "apiRefDescAGrblCreateDir", "Creates a directory in /gcode/"},
  {F_NONE, 'P', "/api/grbl/delete-path", "apiRefDescAGrblDeletePath", "Deletes a file or directory in /gcode/"},
  {F_NONE, 'P', "/api/grbl/upload-gcode-stream", "apiRefDescAGrblUploadGcodeStream", "Uploads a G-code file to SD"},
  {F_NONE, 'P', "/api/grbl/psram-upload", "apiRefDescAGrblPsramUpload", "Uploads G-code to the PSRAM buffer"},
  {F_NONE, 'P', "/api/grbl/psram-stream", "apiRefDescAGrblPsramStream", "Starts streaming the PSRAM buffer to GRBL"},
  {F_NONE, 'P', "/api/grbl/psram-clear", "apiRefDescAGrblPsramClear", "Clears the PSRAM buffer"},
  {F_GRBL, 'P', "/api/grbl/transport", "apiRefDescAGrblTransport", "Selects GRBL transport"},
  {F_GRBL, 'P', "/api/grbl/override", "apiRefDescAGrblOverride", "Sends a real-time GRBL override"},
  {F_GRBL, 'P', "/api/grbl/resume-alarm", "apiRefDescAGrblResumeAlarm", "Resumes from GRBL alarm"},
  {F_GRBL, 'G', "/api/grbl/probe-grid", "apiRefDescAGrblProbeGrid", "Probe grid status/data"},
  {F_GRBL, 'P', "/api/grbl/probe-grid", "apiRefDescAGrblProbeGrid02", "Starts/configures probe grid"},
  {F_GRBL, 'P', "/api/grbl/probe-grid-cancel", "apiRefDescAGrblProbeGridCancel", "Cancels probe grid"},
  {F_GRBL, 'G', "/api/grbl/height-map", "apiRefDescAGrblHeightMap", "Height map data"},
  {F_GRBL, 'P', "/api/grbl/height-map-enable", "apiRefDescAGrblHeightMapEnable", "Enables/disables height map"},
  {F_GRBL, 'P', "/api/grbl/height-map-clear", "apiRefDescAGrblHeightMapClear", "Clears height map"},
};

static const ApiRow API_ROWS_12[] PROGMEM = {
  {F_NONE, 'G', "/api/camera/status", "apiRefDescACameraStatus", "Camera state (ready, model, FPS, heap)"},
  {F_NONE, 'G', "/cam/snapshot", "apiRefDescCSnapshot", "Captures a single JPEG frame (image/jpeg)"},
  {F_NONE, 'P', "/api/camera/start", "apiRefDescACameraStart", "Starts the camera asynchronously"},
  {F_CAMERA, 'G', "/api/camera/config", "apiRefDescACameraConfig", "Camera configuration"},
  {F_CAMERA, 'P', "/api/camera/config", "apiRefDescACameraConfig02", "Saves camera configuration"},
  {F_CAMERA, 'P', "/api/camera/stop", "apiRefDescACameraStop", "Stops the camera"},
  {F_CAMERA, 'G', "/api/camera/recording", "apiRefDescACameraRecording", "Recording state"},
  {F_CAMERA, 'P', "/api/camera/recording/start", "apiRefDescACameraRecordingStart", "Starts recording"},
  {F_CAMERA, 'P', "/api/camera/recording/stop", "apiRefDescACameraRecordingStop", "Stops recording"},
  {F_CAMERA, 'G', "/api/camera/last-photo", "apiRefDescACameraLastPhoto", "Last captured photo info"},
  {F_CAMERA, 'P', "/api/camera/photo", "apiRefDescACameraPhoto", "Captures a photo"},
  {F_CAMERA, 'G', "/api/camera/files", "apiRefDescACameraFiles", "Lists camera files"},
  {F_CAMERA, 'P', "/api/camera/delete", "apiRefDescACameraDelete", "Deletes a camera file"},
  {F_CAMERA, 'P', "/api/camera/motion/reset", "apiRefDescACameraMotionReset", "Resets motion detection state"},
  {F_CAMERA, 'P', "/api/camera/vision/burst", "apiRefDescACameraVisionBurst", "Triggers a vision burst"},
  {F_CAMERA, 'P', "/api/camera/vision/reset", "apiRefDescACameraVisionReset", "Resets vision state"},
};

static const ApiRow API_ROWS_13[] PROGMEM = {
  {F_NONE, 'G', "/api/radio/status", "apiRefDescARadioStatus", "Playback state (track, volume, state)"},
  {F_NONE, 'G', "/api/radio/queue", "apiRefDescARadioQueue", "Current playback queue"},
  {F_NONE, 'G', "/api/radio/favorites", "apiRefDescARadioFavorites", "Favorites list"},
  {F_NONE, 'P', "/api/radio/stop", "apiRefDescARadioStop", "Stop playback"},
  {F_NONE, 'P', "/api/radio/next", "apiRefDescARadioNext", "Next track in queue"},
  {F_NONE, 'P', "/api/radio/random", "apiRefDescARadioRandom", "Random track from queue"},
  {F_NONE, 'P', "/api/radio/volume", "apiRefDescARadioVolume", "Set volume (0-100)"},
  {F_NONE, 'P', "/api/radio/play-url", "apiRefDescARadioPlayUrl", "Play stream URL"},
  {F_NONE, 'P', "/api/radio/play-sd", "apiRefDescARadioPlaySd", "Play MP3 file from SD"},
  {F_NONE, 'P', "/api/radio/queue", "apiRefDescARadioQueue02", "Set playback queue"},
  {F_NONE, 'P', "/api/radio/favorites/add", "apiRefDescARadioFavoritesAdd", "Add favorite"},
  {F_NONE, 'P', "/api/radio/favorites/remove", "apiRefDescARadioFavoritesRemove", "Remove favorite by index"},
  {F_NONE, 'P', "/api/radio/favorites/play", "apiRefDescARadioFavoritesPlay", "Play favorite by index"},
  {F_NONE, 'G', "/api/uda1334a-config", "apiRefDescAUda1334aConfig", "UDA1334A DAC configuration"},
  {F_NONE, 'P', "/api/uda1334a-config", "apiRefDescAUda1334aConfig02", "Saves the DAC configuration"},
  {F_NONE, 'P', "/api/uda1334a-test", "apiRefDescAUda1334aTest", "Test tone on the DAC"},
  {F_NONE, 'P', "/api/uda1334a-timing", "apiRefDescAUda1334aTiming", "60s test: measures the real I2S clock vs expected"},
  {F_UDA1334A, 'P', "/api/radio/toggle", "apiRefDescARadioToggle", "Toggles play/pause"},
  {F_UDA1334A, 'P', "/api/radio/seek", "apiRefDescARadioSeek", "Seeks within current track"},
  {F_UDA1334A, 'G', "/api/radio/artwork", "apiRefDescARadioArtwork", "Current artwork image"},
  {F_UDA1334A, 'G', "/api/radio/search", "apiRefDescARadioSearch", "Searches radio/library"},
  {F_UDA1334A, 'G', "/api/radio/stations/search", "apiRefDescARadioStationsSearch", "Searches radio stations"},
  {F_UDA1334A, 'G', "/api/radio/stations/tags", "apiRefDescARadioStationsTags", "Lists station tags"},
  {F_UDA1334A, 'G', "/api/radio/stations/countries", "apiRefDescARadioStationsCountries", "Lists station countries"},
  {F_UDA1334A, 'G', "/api/radio/stations/default", "apiRefDescARadioStationsDefault", "Default station list"},
  {F_UDA1334A, 'G', "/api/radio/library", "apiRefDescARadioLibrary", "Lists local media library"},
  {F_UDA1334A, 'G', "/api/radio/library/art", "apiRefDescARadioLibraryArt", "Library item artwork"},
  {F_UDA1334A, 'G', "/api/radio/playlists", "apiRefDescARadioPlaylists", "Lists playlists"},
  {F_UDA1334A, 'P', "/api/radio/playlist/save", "apiRefDescARadioPlaylistSave", "Saves a playlist"},
  {F_UDA1334A, 'P', "/api/radio/playlist/load", "apiRefDescARadioPlaylistLoad", "Loads a playlist"},
  {F_UDA1334A, 'P', "/api/radio/playlist/delete", "apiRefDescARadioPlaylistDelete", "Deletes a playlist"},
  {F_UDA1334A, 'P', "/api/radio/shuffle", "apiRefDescARadioShuffle", "Toggles shuffle"},
  {F_UDA1334A, 'P', "/api/radio/repeat", "apiRefDescARadioRepeat", "Sets repeat mode"},
  {F_UDA1334A, 'G', "/api/radio/resume", "apiRefDescARadioResume", "Resume state"},
  {F_UDA1334A, 'P', "/api/radio/resume", "apiRefDescARadioResume02", "Saves/sets resume state"},
  {F_UDA1334A, 'P', "/api/radio/sleep", "apiRefDescARadioSleep", "Sets sleep timer"},
  {F_UDA1334A, 'G', "/api/radio/eq", "apiRefDescARadioEq", "Equalizer settings"},
  {F_UDA1334A, 'G', "/api/radio/schedule", "apiRefDescARadioSchedule", "Radio schedule"},
  {F_UDA1334A, 'G', "/api/radio/upnp/servers", "apiRefDescARadioUpnpServers", "Lists UPnP/DLNA servers"},
  {F_UDA1334A, 'G', "/api/radio/upnp/browse", "apiRefDescARadioUpnpBrowse", "Browses UPnP/DLNA content"},
  {F_UDA1334A, 'P', "/api/radio/upnp/discover", "apiRefDescARadioUpnpDiscover", "Discovers UPnP/DLNA servers"},
  {F_UDA1334A, 'P', "/api/radio/i2s-poc", "apiRefDescARadioI2sPoc", "I2S proof-of-concept test"},
  {F_UDA1334A, 'P', "/api/radio/mp3-test", "apiRefDescARadioMp3Test", "MP3 playback test"},
};

static const ApiRow API_ROWS_14[] PROGMEM = {
  {F_NONE, 'G', "/api/access-config", "apiRefDescAAccessConfig", "Authentication and active sessions configuration"},
  {F_NONE, 'P', "/api/access-config", "apiRefDescAAccessConfig02", "Saves the access configuration (password, etc.)"},
  {F_NONE, 'G', "/api/session-history", "apiRefDescASessionHistory", "Web session history (IP, user-agent, timestamp)"},
  {F_NONE, 'P', "/api/access-kick-all", "apiRefDescAAccessKickAll", "Ends all active sessions (forces re-authentication)"},
};

static const ApiRow API_ROWS_15[] PROGMEM = {
  {F_NONE, 'G', "/api/do/status", "apiRefDescADoStatus", "Current state of the digital outputs (TCA9554 / DO)"},
  {F_NONE, 'P', "/api/do/set", "apiRefDescADoSet", "Enables or disables a digital output by index"},
  {F_DO_OUT, 'G', "/api/do/config", "apiRefDescADoConfig", "Digital outputs configuration"},
};

static const ApiRow API_ROWS_16[] PROGMEM = {
  {F_IR, 'G', "/api/ir/status", "apiRefDescAIrStatus", "IR status"},
  {F_IR, 'G', "/api/ir/config", "apiRefDescAIrConfig", "IR configuration"},
  {F_IR, 'P', "/api/ir/config", "apiRefDescAIrConfig02", "Saves IR configuration"},
  {F_IR, 'P', "/api/ir/ac/send", "apiRefDescAIrAcSend", "Sends AC IR command"},
  {F_IR, 'P', "/api/ir/override", "apiRefDescAIrOverride", "Overrides IR state"},
  {F_IR, 'P', "/api/ir/learn/start", "apiRefDescAIrLearnStart", "Starts IR learning"},
  {F_IR, 'P', "/api/ir/learn/stop", "apiRefDescAIrLearnStop", "Stops IR learning"},
  {F_IR, 'P', "/api/ir/learn/save", "apiRefDescAIrLearnSave", "Saves learned IR code"},
  {F_IR, 'P', "/api/ir/learn/delete", "apiRefDescAIrLearnDelete", "Deletes learned IR code"},
  {F_IR, 'P', "/api/ir/learn/send", "apiRefDescAIrLearnSend", "Sends learned IR code"},
  {F_IR, 'G', "/api/ir/schedule/next", "apiRefDescAIrScheduleNext", "Next IR schedule event"},
  {F_IR, 'G', "/api/ir/holidays", "apiRefDescAIrHolidays", "IR holiday calendar"},
  {F_IR, 'G', "/api/ir/remotes", "apiRefDescAIrRemotes", "Lists IR remotes"},
  {F_IR, 'P', "/api/ir/remotes", "apiRefDescAIrRemotes02", "Saves IR remotes"},
  {F_IR, 'G', "/api/ir/smartir", "apiRefDescAIrSmartir", "SmartIR state"},
  {F_IR, 'P', "/api/ir/smartir/import", "apiRefDescAIrSmartirImport", "Imports SmartIR profile"},
  {F_IR, 'P', "/api/ir/smartir/delete", "apiRefDescAIrSmartirDelete", "Deletes SmartIR profile"},
  {F_IR, 'P', "/api/ir/smartir/send", "apiRefDescAIrSmartirSend", "Sends SmartIR command"},
  {F_IR, 'G', "/api/ir/smartir/catalog", "apiRefDescAIrSmartirCatalog", "SmartIR catalog"},
};
static const ApiRow API_ROWS_17[] PROGMEM = {
  {F_WEATHER, 'G', "/api/weather/now", "apiRefDescAWeatherNow", "Current weather reading"},
  {F_WEATHER, 'G', "/api/weather/history", "apiRefDescAWeatherHistory", "Weather history"},
  {F_WEATHER, 'G', "/api/weather/outdoor", "apiRefDescAWeatherOutdoor", "Outdoor weather data"},
  {F_WEATHER, 'P', "/api/weather/geocode", "apiRefDescAWeatherGeocode", "Geocodes weather location"},
};
static const ApiRow API_ROWS_18[] PROGMEM = {
  {F_NET_SNIFFER, 'G', "/api/net-sniffer/status", "apiRefDescANetSnifferStatus", "Network sniffer status"},
  {F_NET_SNIFFER, 'G', "/api/net-sniffer/values", "apiRefDescANetSnifferValues", "Sniffer captured values"},
  {F_NET_SNIFFER, 'P', "/api/net-sniffer/enable", "apiRefDescANetSnifferEnable", "Enables/disables sniffer"},
  {F_NET_SNIFFER, 'G', "/api/net-sniffer/config", "apiRefDescANetSnifferConfig", "Sniffer configuration"},
  {F_NET_SNIFFER, 'P', "/api/net-sniffer/config", "apiRefDescANetSnifferConfig02", "Saves sniffer configuration"},
  {F_NET_SNIFFER, 'G', "/api/net-sniffer/hits", "apiRefDescANetSnifferHits", "Sniffer hit counters"},
  {F_NET_SNIFFER, 'G', "/api/net-sniffer/flows", "apiRefDescANetSnifferFlows", "Sniffer network flows"},
  {F_NET_SNIFFER, 'G', "/api/net-sniffer/learn", "apiRefDescANetSnifferLearn", "Sniffer learned data"},
  {F_NET_SNIFFER, 'P', "/api/net-sniffer/reset", "apiRefDescANetSnifferReset", "Stops capture, clears runtime/RX/counters and restores default sniffer config"},
};
static const ApiRow API_ROWS_19[] PROGMEM = {
  {F_CAN, 'G', "/api/can/status", "apiRefDescACanStatus", "CAN bus status"},
  {F_CAN, 'G', "/api/can/frames", "apiRefDescACanFrames", "Recent CAN frames"},
  {F_CAN, 'G', "/api/can/config", "apiRefDescACanConfig", "CAN configuration"},
  {F_CAN, 'P', "/api/can/clear", "apiRefDescACanClear", "Clears CAN buffers/counters"},
  {F_CAN, 'P', "/api/can/restart", "apiRefDescACanRestart", "Restarts CAN interface"},
  {F_CAN, 'P', "/api/can/send", "apiRefDescACanSend", "Sends a CAN frame"},
};
static const ApiRow API_ROWS_20[] PROGMEM = {
  {F_DUALFILE, 'G', "/api/dualfile/list", "apiRefDescADualfileList", "Lists files (dual pane)"},
  {F_DUALFILE, 'P', "/api/dualfile/copy", "apiRefDescADualfileCopy", "Copies a file"},
  {F_DUALFILE, 'P', "/api/dualfile/copy-start", "apiRefDescADualfileCopyStart", "Starts an async copy"},
  {F_DUALFILE, 'G', "/api/dualfile/copy-status", "apiRefDescADualfileCopyStatus", "Async copy progress/state"},
  {F_DUALFILE, 'G', "/api/dualfile/view", "apiRefDescADualfileView", "Views a file"},
  {F_DUALFILE, 'P', "/api/dualfile/write", "apiRefDescADualfileWrite", "Writes a file"},
  {F_DUALFILE, 'P', "/api/dualfile/upload", "apiRefDescADualfileUpload", "Uploads a file (raw body)"},
};
static const ApiRow API_ROWS_21[] PROGMEM = {
  {F_TDK, 'G', "/api/tdk-lambda-available", "apiRefDescATdkLambdaAvailable", "TDK-Lambda availability"},
  {F_TDK, 'G', "/api/tdk-lambda-status", "apiRefDescATdkLambdaStatus", "TDK-Lambda status"},
  {F_TDK, 'G', "/api/tdk-lambda-commands", "apiRefDescATdkLambdaCommands", "TDK-Lambda command log"},
  {F_TDK, 'G', "/api/tdk-lambda-log", "apiRefDescATdkLambdaLog", "TDK-Lambda device log"},
  {F_TDK, 'G', "/api/tdk-lambda-config", "apiRefDescATdkLambdaConfig", "TDK-Lambda configuration"},
  {F_TDK, 'P', "/api/tdk-lambda-config", "apiRefDescATdkLambdaConfig02", "Saves TDK-Lambda configuration"},
  {F_TDK, 'G', "/api/tdk-lambda-samples", "apiRefDescATdkLambdaSamples", "TDK-Lambda samples"},
  {F_TDK, 'G', "/api/tdk-lambda-csv", "apiRefDescATdkLambdaCsv", "TDK-Lambda CSV export"},
  {F_TDK, 'P', "/api/tdk-lambda-send", "apiRefDescATdkLambdaSend", "Sends command to TDK-Lambda"},
  {F_TDK, 'P', "/api/tdk-lambda-clear", "apiRefDescATdkLambdaClear", "Clears TDK-Lambda log/state"},
  {F_TDK, 'P', "/api/tdk-lambda-csv-flush", "apiRefDescATdkLambdaCsvFlush", "Flushes TDK-Lambda CSV"},
  {F_TDK, 'P', "/api/tdk-lambda-selftest", "apiRefDescATdkLambdaSelftest", "Runs TDK-Lambda self-test"},
  {F_TDK, 'P', "/api/tdk-lambda-rs232-defaults", "apiRefDescATdkLambdaRs232Defaults", "Applies TDK-Lambda RS232 defaults"},
  {F_TDK, 'G', "/api/tdk-program", "apiRefDescATdkProgram", "TDK program state"},
  {F_TDK, 'P', "/api/tdk-program", "apiRefDescATdkProgram02", "Saves TDK program"},
  {F_TDK, 'P', "/api/tdk-program-start", "apiRefDescATdkProgramStart", "Starts TDK program"},
  {F_TDK, 'P', "/api/tdk-program-stop", "apiRefDescATdkProgramStop", "Stops TDK program"},
};
static const ApiRow API_ROWS_22[] PROGMEM = {
  {F_TOUCH7, 'G', "/api/touch7-config", "apiRefDescATouch7Config", "Touch7 configuration"},
  {F_TOUCH7, 'G', "/api/touch7-forecast", "apiRefDescATouch7Forecast", "Touch7 weather forecast"},
  {F_TOUCH7, 'P', "/api/touch7-weather-refresh", "apiRefDescATouch7WeatherRefresh", "Refreshes Touch7 weather"},
  {F_TOUCH7, 'G', "/api/touch7-geo", "apiRefDescATouch7Geo", "Touch7 geolocation"},
  {F_TOUCH7, 'G', "/api/touch7-autoloc", "apiRefDescATouch7Autoloc", "Touch7 auto-location"},
  {F_TOUCH7, 'P', "/api/touch7-tap", "apiRefDescATouch7Tap", "Touch7 tap event"},
  {F_TOUCH7, 'G', "/api/touch7-frame", "apiRefDescATouch7Frame", "Touch7 frame/screenshot"},
  {F_TOUCH7, 'G', "/api/touch7-pclk", "apiRefDescATouch7Pclk", "Touch7 panel clock info"},
  {F_TOUCH7, 'P', "/api/touch7-peer-refresh", "apiRefDescATouch7PeerRefresh", "Refreshes Touch7 peers"},
  {F_TOUCH7, 'G', "/api/falas", "apiRefDescAFalas", "Falas (speech) list/status"},
  {F_TOUCH7, 'P', "/api/falas-play", "apiRefDescAFalasPlay", "Plays a fala"},
  {F_TOUCH7, 'P', "/api/falas-delete", "apiRefDescAFalasDelete", "Deletes a fala"},
};
static const ApiRow API_ROWS_23[] PROGMEM = {
  {F_UNIKON, 'G', "/api/unikon-status", "apiRefDescAUnikonStatus", "Unikon status"},
  {F_UNIKON, 'G', "/api/unikon-arrivals", "apiRefDescAUnikonArrivals", "Unikon arrivals"},
  {F_UNIKON, 'G', "/api/unikon-registrations", "apiRefDescAUnikonRegistrations", "Unikon registrations"},
  {F_UNIKON, 'G', "/api/unikon-contests", "apiRefDescAUnikonContests", "Unikon contests"},
  {F_UNIKON, 'G', "/api/unikon-pombal", "apiRefDescAUnikonPombal", "Unikon loft/pombal data"},
  {F_UNIKON, 'P', "/api/unikon-sync-pombal", "apiRefDescAUnikonSyncPombal", "Syncs Unikon pombal"},
  {F_UNIKON, 'P', "/api/unikon-email-pombal", "apiRefDescAUnikonEmailPombal", "Emails Unikon pombal report"},
  {F_UNIKON, 'P', "/api/unikon-poll", "apiRefDescAUnikonPoll", "Polls Unikon device"},
  {F_UNIKON, 'P', "/api/unikon-sync-zp", "apiRefDescAUnikonSyncZp", "Syncs Unikon ZP"},
  {F_UNIKON, 'P', "/api/unikon-poll-w", "apiRefDescAUnikonPollW", "Polls Unikon (W)"},
  {F_UNIKON, 'P', "/api/unikon-sync-calendar", "apiRefDescAUnikonSyncCalendar", "Syncs Unikon calendar"},
  {F_UNIKON, 'P', "/api/unikon-reset", "apiRefDescAUnikonReset", "Resets Unikon state"},
  {F_UNIKON, 'P', "/api/unikon-config", "apiRefDescAUnikonConfig", "Saves Unikon configuration"},
};
static const ApiRow API_ROWS_24[] PROGMEM = {
  {F_BRICON, 'G', "/api/bricon-status", "apiRefDescABriconStatus", "Bricon status"},
  {F_BRICON, 'G', "/api/bricon-arrivals", "apiRefDescABriconArrivals", "Bricon arrivals"},
  {F_BRICON, 'G', "/api/bricon-registrations", "apiRefDescABriconRegistrations", "Bricon registrations"},
  {F_BRICON, 'G', "/api/bricon-contests", "apiRefDescABriconContests", "Bricon contests"},
  {F_BRICON, 'G', "/api/bricon-pombal", "apiRefDescABriconPombal", "Bricon loft/pombal data"},
  {F_BRICON, 'P', "/api/bricon-config", "apiRefDescABriconConfig", "Saves Bricon configuration"},
  {F_BRICON, 'P', "/api/bricon-poll", "apiRefDescABriconPoll", "Polls Bricon device"},
  {F_BRICON, 'P', "/api/bricon-sync-pombal", "apiRefDescABriconSyncPombal", "Syncs Bricon pombal"},
  {F_BRICON, 'P', "/api/bricon-sync-calendar", "apiRefDescABriconSyncCalendar", "Syncs Bricon calendar"},
  {F_BRICON, 'P', "/api/bricon-reset", "apiRefDescABriconReset", "Resets Bricon state"},
  {F_BRICON, 'P', "/api/bricon-email-pombal", "apiRefDescABriconEmailPombal", "Emails Bricon pombal report"},
};
static const ApiRow API_ROWS_25[] PROGMEM = {
  {F_IPG, 'G', "/api/ipg-laser-available", "apiRefDescAIpgLaserAvailable", "IPG laser module availability"},
  {F_IPG, 'G', "/api/ipg-laser-status", "apiRefDescAIpgLaserStatus", "IPG laser status"},
  {F_IPG, 'G', "/api/ipg-laser-commands", "apiRefDescAIpgLaserCommands", "IPG laser command log"},
  {F_IPG, 'G', "/api/ipg-laser-log", "apiRefDescAIpgLaserLog", "IPG laser device log"},
  {F_IPG, 'P', "/api/ipg-laser-send", "apiRefDescAIpgLaserSend", "Sends a command to the IPG laser"},
  {F_IPG, 'P', "/api/ipg-laser-clear", "apiRefDescAIpgLaserClear", "Clears IPG laser state/log"},
};
static const ApiSec API_SECS[] PROGMEM = {
  {F_NONE, "apiRefSecStatus", "Status & Monitor", API_ROWS_0, 24 },
  {F_NONE, "apiRefSecConfig", "Config Global", API_ROWS_1, 10 },
  {F_RS232, "apiRefSecRs232", "RS232", API_ROWS_2, 13 },
  {F_NONE, "apiRefSecNetwork", "Rede / WiFi / Ethernet", API_ROWS_3, 29 },
  {F_NONE, "apiRefSecEmail", "Email", API_ROWS_4, 14 },
  {F_NONE, "apiRefSecScheduled", "Comandos Agendados", API_ROWS_5, 10 },
  {F_SENSORS, "apiRefSecSensors", "Sensores", API_ROWS_6, 30 },
  {F_PROXIMITY, "apiRefSecProximity", "Proximidade", API_ROWS_7, 21 },
  {F_MODBUS, "apiRefSecModbus", "Modbus", API_ROWS_8, 15 },
  {F_NONE, "apiRefSecSdcard", "SD Card / Files", API_ROWS_9, 16 },
  {F_OTA, "apiRefSecOta", "OTA & Sistema", API_ROWS_10, 6 },
  {F_GRBL, "apiRefSecGrbl", "GRBL G-Code Sender", API_ROWS_11, 35 },
  {F_CAMERA, "apiRefSecCamera", "Camera", API_ROWS_12, 16 },
  {F_UDA1334A, "apiRefSecAudio", "Audio / Radio", API_ROWS_13, 43 },
  {F_NONE, "apiRefSecAccess", "Access Control", API_ROWS_14, 4 },
  {F_DO_OUT, "apiRefSecDigitalOut", "Digital Outputs", API_ROWS_15, 3 },
  {F_IR, "apiRefSecIr", "IR / Climate", API_ROWS_16, 19 },
  {F_WEATHER, "apiRefSecWeather", "Weather", API_ROWS_17, 4 },
  {F_NET_SNIFFER, "apiRefSecNetSniffer", "Network Sniffer", API_ROWS_18, 9 },
  {F_CAN, "apiRefSecCan", "CAN Bus", API_ROWS_19, 6 },
  {F_DUALFILE, "apiRefSecDualfile", "Dual File Manager", API_ROWS_20, 7 },
  {F_TDK, "apiRefSecTdk", "TDK-Lambda", API_ROWS_21, 17 },
  {F_TOUCH7, "apiRefSecTouch7", "Touch7 / Falas", API_ROWS_22, 12 },
  {F_UNIKON, "apiRefSecUnikon", "Unikon", API_ROWS_23, 13 },
  {F_BRICON, "apiRefSecBricon", "Bricon", API_ROWS_24, 11 },
  {F_IPG, "apiRefSecIpgLaser", "IPG Laser", API_ROWS_25, 6 },
  {F_FTP, "apiRefSecFtp", "FTP Client", API_ROWS_26, 4 },
};
static const uint8_t API_SEC_COUNT = 27;

inline bool apiFeatOn(uint8_t f) {
  switch (f) {
    case F_NONE: return true;
    case F_RS232: return ENABLE_RS232 == 1;
    case F_SNIFFER: return ENABLE_SNIFFER == 1;
    case F_MODBUS: return ENABLE_MODBUS == 1;
    case F_SENSORS: return (ENABLE_AHT20_BMP280 == 1 || ENABLE_MQ135 == 1 || ENABLE_HX711 == 1 || ENABLE_INA226 == 1 || ENABLE_SOUND_SENSOR == 1 || ENABLE_MAX31865 == 1 || ENABLE_BH1750 == 1 || ENABLE_RS232_CHARTS == 1);
    case F_PROXIMITY: return ENABLE_PROXIMITY == 1;
    case F_SDCARD: return ENABLE_SDCARD == 1;
    case F_OTA: return ENABLE_OTA == 1;
    case F_GRBL: return ENABLE_GRBL == 1;
    case F_CAMERA: return ENABLE_CAMERA == 1;
    case F_UDA1334A: return ENABLE_UDA1334A == 1;
    case F_DO_OUT:
#ifdef BOARD_HAS_TCA9554_DO
      return BOARD_HAS_TCA9554_DO == 1;
#else
      return false;
#endif
    case F_TELNET: return ENABLE_TELNET == 1;
    case F_ETHERNET: return ENABLE_ETHERNET == 1;
    case F_MQ135: return ENABLE_MQ135 == 1;
    case F_DEBUG_API:
#ifdef ENABLE_DEBUG_API
      return ENABLE_DEBUG_API == 1;
#else
      return false;
#endif
    case F_IR: return ENABLE_IR_CLIMATE == 1;
    case F_WEATHER: return ENABLE_WEATHER_STATION == 1;
    case F_NET_SNIFFER: return ENABLE_NET_SNIFFER == 1;
    case F_CAN: return ENABLE_CAN == 1;
    case F_DUALFILE: return ENABLE_DUALFILE == 1;
    case F_TDK: return ENABLE_TDK_LAMBDA == 1;
    case F_TOUCH7:
#if defined(SELECTED_PACK) && (SELECTED_PACK == PACK_S3_TOUCH7)
      return true;
#else
      return false;
#endif
    case F_USB_SERVER: return ENABLE_USBIP_SERVER == 1;
    case F_UNIKON: return ENABLE_UNIKON == 1;
    case F_BRICON: return ENABLE_BRICON == 1;
    case F_BUZZER: return ENABLE_BUZZER == 1;
    case F_IPG: return ENABLE_IPG_LASER == 1;
    case F_FTP: return ENABLE_FTP_CLIENT == 1;
    case F_HX711: return ENABLE_HX711 == 1;
    case F_INA226: return ENABLE_INA226 == 1;
    case F_MAX31865: return ENABLE_MAX31865 == 1;
    case F_SOUND: return ENABLE_SOUND_SENSOR == 1;
    case F_BH1750: return ENABLE_BH1750 == 1;
    case F_DISPLAY: return ENABLE_LCD_SCREEN == 1;
    default: return false;
  }
}
