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
  {F_SNIFFER, 'G', "/api/serial-monitor", "apiRefDescASerialMonitor", "Serial sniffer buffer as JSON"},
  {F_NONE, 'P', "/api/monitor-open", "apiRefDescAMonitorOpen", "Opens a monitor session"},
  {F_NONE, 'P', "/api/monitor-close", "apiRefDescAMonitorClose", "Closes the monitor session"},
  {F_NONE, 'P', "/api/clear-buffer", "apiRefDescAClearBuffer", "Clears the reception buffer"},
  {F_NONE, 'G', "/api/sensor-flags", "apiRefDescASensorFlags", "Sensor enable flags"},
  {F_NONE, 'G', "/api/self-test", "apiRefDescASelfTest", "Full device audit (features, pages, config health, modules)"},
  {F_NONE, 'G', "/api/test-manifest", "apiRefDescATestManifest", "Test contract for the AI agent (device, capabilities, pages, api)"},
};

static const ApiRow API_ROWS_1[] PROGMEM = {
  {F_NONE, 'G', "/api/config", "apiRefDescAConfig", "Reads config per section (required: ?section=wifi|email|rs232|system|recipients|scheduler)"},
  {F_NONE, 'P', "/api/config", "apiRefDescAConfig02", "Saves config per section (section is required in the payload)"},
  {F_NONE, 'G', "/api/configs", "apiRefDescAConfigs", "List of config snapshots (backup/restore)"},
  {F_NONE, 'G', "/api/lang", "apiRefDescALang", "Active language JSON for i18n"},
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
};

static const ApiRow API_ROWS_12[] PROGMEM = {
  {F_NONE, 'G', "/api/camera/status", "apiRefDescACameraStatus", "Camera state (ready, model, FPS, heap)"},
  {F_NONE, 'G', "/cam/snapshot", "apiRefDescCSnapshot", "Captures a single JPEG frame (image/jpeg)"},
  {F_NONE, 'P', "/api/camera/start", "apiRefDescACameraStart", "Starts the camera asynchronously"},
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
};

static const ApiSec API_SECS[] PROGMEM = {
  {F_NONE, "apiRefSecStatus", "Status & Monitor", API_ROWS_0, 11 },
  {F_NONE, "apiRefSecConfig", "Config Global", API_ROWS_1, 4 },
  {F_RS232, "apiRefSecRs232", "RS232", API_ROWS_2, 11 },
  {F_NONE, "apiRefSecNetwork", "Rede / WiFi / Ethernet", API_ROWS_3, 20 },
  {F_NONE, "apiRefSecEmail", "Email", API_ROWS_4, 10 },
  {F_NONE, "apiRefSecScheduled", "Comandos Agendados", API_ROWS_5, 10 },
  {F_SENSORS, "apiRefSecSensors", "Sensores", API_ROWS_6, 18 },
  {F_PROXIMITY, "apiRefSecProximity", "Proximidade", API_ROWS_7, 14 },
  {F_MODBUS, "apiRefSecModbus", "Modbus", API_ROWS_8, 15 },
  {F_SDCARD, "apiRefSecSdcard", "SD Card / Files", API_ROWS_9, 14 },
  {F_OTA, "apiRefSecOta", "OTA & Sistema", API_ROWS_10, 6 },
  {F_GRBL, "apiRefSecGrbl", "GRBL G-Code Sender", API_ROWS_11, 26 },
  {F_CAMERA, "apiRefSecCamera", "Camera", API_ROWS_12, 3 },
  {F_UDA1334A, "apiRefSecAudio", "Audio / Radio", API_ROWS_13, 17 },
  {F_NONE, "apiRefSecAccess", "Access Control", API_ROWS_14, 4 },
  {F_DO_OUT, "apiRefSecDigitalOut", "Digital Outputs", API_ROWS_15, 2 },
};
static const uint8_t API_SEC_COUNT = 16;

inline bool apiFeatOn(uint8_t f) {
  switch (f) {
    case F_NONE: return true;
    case F_RS232: return ENABLE_RS232 == 1;
    case F_SNIFFER: return ENABLE_SNIFFER == 1;
    case F_MODBUS: return ENABLE_MODBUS == 1;
    case F_SENSORS: return (ENABLE_AHT20_BMP280 == 1 || ENABLE_MQ135 == 1 || ENABLE_HX711 == 1 || ENABLE_INA226 == 1 || ENABLE_SOUND_SENSOR == 1 || ENABLE_MAX31865 == 1);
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
    default: return false;
  }
}
