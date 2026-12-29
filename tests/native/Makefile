CXX       ?= g++
CXXFLAGS  ?= -std=c++11 -Wall -Wextra -Wno-sign-conversion -Wno-unused-parameter -g -O0 -MMD
LDFLAGS   ?= -static-libgcc -static-libstdc++

# Coverage support (Linux/GCC only; Windows/LLVM MinGW has known crash with C++ exceptions)
ifdef COVERAGE
CXXFLAGS += --coverage
LDFLAGS  += --coverage
endif

# Detect OS for binary extension and copy command.
# OBJ_TAG suffixes intermediate objects (.o/.d) per OS: Windows and Linux can
# share this folder (Samba) and both run the native tests without their
# incompatible object files colliding.
ifeq ($(OS),Windows_NT)
  BIN_EXT := .exe
  OBJ_TAG := _win
  RM      := del /f /q
  COPY    := copy /y
else
  BIN_EXT :=
  OBJ_TAG := _linux
  RM      := rm -f
  COPY    := cp
endif

SRC_DIR   := ../../chatgpt/src
STUBS_DIR := stubs

INCLUDES  := -I$(STUBS_DIR) -I$(SRC_DIR)

TEST_SRCS := test_modbus_crc test_charset test_string_utils test_recipient_matching test_unikon_checksum test_unikon_training test_grbl_parser test_grbl_resume test_grbl_rx_watchdog test_email_builder test_config_utils test_config_validator test_pack_validator test_ftp_client test_ftp_remote_parse test_probe_grid test_grbl_sender test_proximity_debounce test_proximity_oee test_proximity_goal_do test_proximity_persist test_dualfile_utils test_atomic_write test_storage_default test_bricon_mode test_config_registry test_config_parse test_littlefs_store test_route_registry test_auth test_alert_pipeline test_scheduler_commands test_day_report_fallback test_sensor_config_cycle test_config_defaults test_handler_json test_sensor_base_persist test_handler_post_persist test_radio_redirect test_radio_browser test_i2c_scan_logic test_radio_schedule_core test_radio_elapsed test_upnp_didl test_audio_i2s_poc test_audio_mp3_decoder test_audio_flac_decoder test_audio_source_buffer test_adts_parser test_wav_parser test_audio_limiter test_radio_favicon test_audio_timing test_audio_rolling_buffer test_audio_mp3_eof test_icy_demux test_audio_ring test_do_config test_shift_window test_email_body_format test_proximity_chart test_proximity_inactivity test_proximity_setup_routing test_alerts_save_safe test_chart_history_stream test_eth_config_mac test_usb_chip_table test_usb_ch340_divisor test_usb_ch340_init_seq test_proximity_day_aligned test_proximity_oee_csv test_proximity_day_oee test_proximity_oee_alerts test_proximity_shiftbase test_alerts_persist_real test_system_persist_real test_ntp_persist_real test_camera_stream test_camera_api test_camera_motion test_camera_stream_fps test_camera_sensor test_camera_autostart test_camera_initguard test_camera_p4_h264 test_camera_p4_vision test_camera_record_naming test_camera_record_error test_camera_record_pump test_camera_motion_uyvy test_camera_motion_jpeg test_camera_p4_perf test_camera_p4_isp test_camera_p4_usb_isoc test_camera_p4_uvc test_camera_psram_ring test_camera_stream_policy test_camera_stream_slots test_camera_rtsp_proto test_camera_p3_viewer_ring test_camera_resolution test_touch7_logic test_touch7_geo test_touch7_blit test_touch7_grid test_sd_layout test_sensor_history_sources test_sensor_rtc_tail test_proximity_csv_restore test_rtc_state_util test_reboot_anchor_logic test_nvs_write_guard test_chart_ring_serve test_email_day_dedupe test_email_day_sources test_storage_paths test_rs232_capture_policy test_ipg_laser_csv test_ogg_parser test_opus_head test_stb_vorbis_decode test_sensor_day_report test_email_body_archive test_lfs_mutex_guard test_email_flash_rpc test_usbip_protocol test_email_recipients test_email_event_fields test_ftp_status_store test_sd_mutex_guard test_ftp_stream_guard test_web_session_tracker test_email_validation test_alerts_limits test_alerts_options test_ua_classify test_storage_settings test_display_preview test_access_page_markup test_alerts_slot_merge test_chart_mirror_guard test_rs232_chart_serve test_sched_dt_slots test_commands_save_all test_daily_reboot_single_source test_commands_param_interval test_cmd_reply_nonjson test_config_int_field test_lang_gzip_tx test_password_field_input test_access_page_gate test_access_limits test_recipients_dont_copy test_recipients_save_all test_recipients_freq test_recipient_slot_json test_recipient_email_cap test_monitor_session_dead_state test_serial_monitor_render test_serial_monitor_window test_api_surface_contract test_modbus_reg_types test_modbus_block test_modbus_rx_line test_modbus_weekly test_weekly_rollup test_tdk_endurance test_modbus_page_contract test_api_boundaries test_camera_p4_timing_single_source test_tdk_lambda_parser test_screen_cards test_tdk_lambda_page test_tdk_csv_name test_ethernet_rx_watchdog test_psram_rules test_flash_media_gate test_p4_clock test_console_transport test_selftest_result test_tdk_program test_audio_stall_counter test_s7_client test_omron_client test_net_sniffer test_net_sniffer_contract test_ir test_ir_ac test_ir_routes_contract test_ir_schedule test_ir_control test_weather_station test_weather_routes_contract test_ir_log test_ir_runner test_ir_adaptive test_ir_smartir test_wifi_hybrid_logic
TEST_BINS := $(addsuffix $(BIN_EXT),$(TEST_SRCS))

# --- optional real ArduinoJson headers (PlatformIO libdeps) ------------------
# A few suites compile the REAL ConfigManager/NvsStore/ConfigValidator against
# the ArduinoJson 6 headers that PlatformIO downloads into .pio/libdeps
# (git-ignored). On a fresh clone they do not exist yet, so those suites are
# skipped with a visible marker instead of breaking the whole build.
REAL_AJ_DIR     := ../../chatgpt/.pio/libdeps/waveshare_8di8do/ArduinoJson/src
# test_recipient_email_cap links the REAL ConfigManager against the real
# ArduinoJson too (same objects as the *_real suites), so a clean checkout
# without .pio/libdeps must skip it instead of failing the build (TEST-1).
REAL_DEPS_TESTS := test_alerts_persist_real test_ntp_persist_real test_system_persist_real test_recipient_email_cap

ifneq ($(wildcard $(REAL_AJ_DIR)/ArduinoJson.h),)
  REAL_INCLUDES := -I$(REAL_AJ_DIR) $(INCLUDES)
  BUILD_BINS    := $(TEST_BINS)
  SKIPPED_BINS  :=
else
  REAL_INCLUDES := $(INCLUDES)
  BUILD_BINS    := $(filter-out $(addsuffix $(BIN_EXT),$(REAL_DEPS_TESTS)),$(TEST_BINS))
  SKIPPED_BINS  := $(REAL_DEPS_TESTS)
endif

CHARSET_SRC := $(SRC_DIR)/charset_conversion.cpp
CHARSET_OBJ := charset_conversion$(OBJ_TAG).o

-include *.d

.PHONY: all clean test

all: $(BUILD_BINS)
	@printf '%s\n' $(SKIPPED_BINS) > .skipped-tests

# --- modbus_crc: standalone (no prod .cpp needed) ---
test_modbus_crc$(BIN_EXT): test_modbus_crc.cpp $(SRC_DIR)/modbus_crc.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_modbus_crc.cpp

# --- charset: needs production .cpp + stub Arduino.h ---
$(CHARSET_OBJ): $(CHARSET_SRC) $(SRC_DIR)/charset_conversion.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

test_charset$(BIN_EXT): test_charset.cpp $(CHARSET_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_charset.cpp $(CHARSET_OBJ)

STRING_UTILS_SRC  := $(SRC_DIR)/string_utils.cpp
STRING_UTILS_STUB := string_utils_stub.cpp
STRING_UTILS_OBJ  := string_utils$(OBJ_TAG).o

# string_utils_stub.cpp is a copy of the production source, compiled from tests/native/
# so that "commands.h" resolves to stubs/commands.h (not the production one in src/).
ifeq ($(OS),Windows_NT)
$(STRING_UTILS_STUB): $(STRING_UTILS_SRC)
	copy /y $(subst /,\,$<) $(subst /,\,$@) > nul
else
$(STRING_UTILS_STUB): $(STRING_UTILS_SRC)
	$(COPY) $< $@
endif

$(STRING_UTILS_OBJ): $(STRING_UTILS_STUB) $(SRC_DIR)/string_utils.h $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/commands.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

test_string_utils$(BIN_EXT): test_string_utils.cpp $(STRING_UTILS_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_string_utils.cpp $(STRING_UTILS_OBJ)

# --- recipient_matching: uses production header (header-only, stubs provide String) ---
test_recipient_matching$(BIN_EXT): test_recipient_matching.cpp $(SRC_DIR)/recipient_matching_utils.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_recipient_matching.cpp

# --- unikon_checksum: uses production header (header-only) ---
test_unikon_checksum$(BIN_EXT): test_unikon_checksum.cpp $(SRC_DIR)/unikon_checksum.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_unikon_checksum.cpp

# --- unikon_training: standalone reimpl of training-send pure logic ---
test_unikon_training$(BIN_EXT): test_unikon_training.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_unikon_training.cpp

# --- tdk_program: pure sequencer maths (header-only) ---
test_tdk_program$(BIN_EXT): test_tdk_program.cpp $(SRC_DIR)/tdk_program.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_tdk_program.cpp

# --- audio_stall_counter: pure loop-gap accounting (header-only) ---
test_audio_stall_counter$(BIN_EXT): test_audio_stall_counter.cpp $(SRC_DIR)/audio_stall_counter.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_audio_stall_counter.cpp

# --- grbl_parser: uses production header (header-only) ---
test_grbl_parser$(BIN_EXT): test_grbl_parser.cpp $(SRC_DIR)/grbl_line_parser.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_grbl_parser.cpp
test_grbl_resume$(BIN_EXT): test_grbl_resume.cpp $(SRC_DIR)/grbl_resume_scan.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_grbl_resume.cpp

test_grbl_rx_watchdog$(BIN_EXT): test_grbl_rx_watchdog.cpp $(SRC_DIR)/grbl_rx_watchdog.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_grbl_rx_watchdog.cpp

# --- email_builder: uses production header (header-only, stubs provide String) ---
test_email_builder$(BIN_EXT): test_email_builder.cpp $(SRC_DIR)/email_parser.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_email_builder.cpp

# --- config_utils: uses production header (header-only, stubs provide String) ---
test_config_utils$(BIN_EXT): test_config_utils.cpp $(SRC_DIR)/config_utils.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_config_utils.cpp

CONFIGVALIDATOR_SRC := $(SRC_DIR)/ConfigValidator.cpp
CONFIGVALIDATOR_OBJ := config_validator$(OBJ_TAG).o

# --- config_validator: compiles production ConfigValidator.cpp (isSafeConfigJsonKey, no ArduinoJson needed) ---
$(CONFIGVALIDATOR_OBJ): $(CONFIGVALIDATOR_SRC) $(SRC_DIR)/ConfigValidator.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

test_config_validator$(BIN_EXT): test_config_validator.cpp $(CONFIGVALIDATOR_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_config_validator.cpp $(CONFIGVALIDATOR_OBJ)

# --- pack_validator: standalone reimpl (10 conflict/dependency rules) ---
test_pack_validator$(BIN_EXT): test_pack_validator.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_pack_validator.cpp

# --- ftp_client: standalone reimpl (PASV parse, filters, upload decisions) ---
test_ftp_client$(BIN_EXT): test_ftp_client.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_ftp_client.cpp

test_ftp_remote_parse$(BIN_EXT): test_ftp_remote_parse.cpp $(SRC_DIR)/ftp_client.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -I$(SRC_DIR) -o $@ test_ftp_remote_parse.cpp

# --- probe_grid: standalone reimpl (buildGridPoints + interpolateZ) ---
test_probe_grid$(BIN_EXT): test_probe_grid.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_probe_grid.cpp

# --- grbl_sender: standalone reimpl (state machine + FIFO + flow) ---
test_grbl_sender$(BIN_EXT): test_grbl_sender.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_grbl_sender.cpp

# --- proximity_debounce: standalone reimpl (debounce, burst, rate) ---
test_proximity_debounce$(BIN_EXT): test_proximity_debounce.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_proximity_debounce.cpp

# --- proximity_oee: compiles the REAL production header helpers — the exact
#     A/P/Q/OEE standard formula (Calculo TRS) + shift-duration planned time ---
test_proximity_oee$(BIN_EXT): test_proximity_oee.cpp $(SRC_DIR)/sensors/proximity_manager.h $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_proximity_oee.cpp

# --- proximity_goal_do: standalone reimpl (goal gating + DO pulse) ---
test_proximity_goal_do$(BIN_EXT): test_proximity_goal_do.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_proximity_goal_do.cpp

# --- proximity_persist: standalone reimpl (production JSON schema save/load) ---
test_proximity_persist$(BIN_EXT): test_proximity_persist.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(STUBS_DIR)/LittleFS.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_proximity_persist.cpp

# --- dualfile_utils: standalone reimpl (normalizePath, isPathSafe) ---
test_dualfile_utils$(BIN_EXT): test_dualfile_utils.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_dualfile_utils.cpp

# --- atomic_write: standalone reimpl (tmp->rename atomic pattern) ---
test_atomic_write$(BIN_EXT): test_atomic_write.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_atomic_write.cpp

# --- storage_default: files explorer default backend order (sd, flash, psram) ---
test_storage_default$(BIN_EXT): test_storage_default.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_storage_default.cpp

# --- bricon_mode: module exclusion (rambox XOR bricon) + RS232 profile rules ---
test_bricon_mode$(BIN_EXT): test_bricon_mode.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_bricon_mode.cpp

# --- config_registry: standalone reimpl (pages.reg slots + max_bytes) ---
test_config_registry$(BIN_EXT): test_config_registry.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_config_registry.cpp

# --- config_parse: standalone reimpl (JSON resilience + default merge) ---
test_config_parse$(BIN_EXT): test_config_parse.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_config_parse.cpp

LITTLEFS_STORE_SRC := $(SRC_DIR)/LittleFsStore.cpp
LITTLEFS_STORE_STUB := littlefs_store_stub.cpp
LITTLEFS_STORE_OBJ := littlefs_store$(OBJ_TAG).o

# littlefs_store_stub.cpp is a copy of the production source, compiled from tests/native/
# so that quoted includes ("littlefs_manager.h") resolve to stubs/ not src/.
ifeq ($(OS),Windows_NT)
$(LITTLEFS_STORE_STUB): $(LITTLEFS_STORE_SRC)
	copy /y $(subst /,\,$<) $(subst /,\,$@) > nul
else
$(LITTLEFS_STORE_STUB): $(LITTLEFS_STORE_SRC)
	$(COPY) $< $@
endif

$(LITTLEFS_STORE_OBJ): $(LITTLEFS_STORE_STUB) $(SRC_DIR)/LittleFsStore.h $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(STUBS_DIR)/LittleFS.h $(STUBS_DIR)/littlefs_manager.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c -o $@ $<

test_littlefs_store$(BIN_EXT): test_littlefs_store.cpp $(LITTLEFS_STORE_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_littlefs_store.cpp $(LITTLEFS_STORE_OBJ)

# --- real_ConfigManager: compiles the REAL production ConfigManager.cpp (+ NvsStore.cpp)
#     against the REAL ArduinoJson header-only library from the waveshare .pio libdeps,
#     so persistence bugs surface on the host with the exact pool/HW semantics of the board.
#     USER_CONFIG_H_ROOT skips user_config.h/feature_flags (no packs), FILESYSTEM_PROVIDER=1
#     plus ENABLE_FILESYSTEM=1 keep the LittleFS code paths active, and the mandatory
#     PACK_* macros are provided explicitly (ConfigManager.cpp:87 / :211 / :495).
REAL_AJ_FLAGS := -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 \
 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=1 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=1
REAL_CM_FLAGS := -DUSER_CONFIG_H_ROOT=1 -DFILESYSTEM_PROVIDER=1 -DENABLE_FILESYSTEM=1 \
 -DENABLE_SCHEDULER=0 -DENABLE_MODBUS=0 -DENABLE_NET_SNIFFER=0 \
 -DENABLE_CAMERA=0 -DENABLE_GRBL=0 -DENABLE_LCD_SCREEN=0 \
 -DPACK_EMAIL_SUBJECT=\"Node32-HUB\" -DPACK_SYSTEM_NAME=\"Node32-HUB\"
# REAL_INCLUDES is chosen at the top of this file (adds the real ArduinoJson
# headers only when the .pio libdeps copy is present).

CONFIGMGR_SRC  := $(SRC_DIR)/ConfigManager.cpp
CONFIGMGR_STUB := config_manager_stub.cpp
CONFIGMGR_OBJ  := config_manager$(OBJ_TAG).o
NVSSTORE_OBJ   := nvs_store$(OBJ_TAG).o
CM_HARNESS_OBJ := config_manager_harness$(OBJ_TAG).o
CONFIGVALIDATOR_AJ_SRC := $(SRC_DIR)/ConfigValidator.cpp
CONFIGVALIDATOR_AJ_OBJ := config_validator_aj$(OBJ_TAG).o

ifeq ($(OS),Windows_NT)
$(CONFIGMGR_STUB): $(CONFIGMGR_SRC)
	copy /y $(subst /,\,$<) $(subst /,\,$@) > nul
else
$(CONFIGMGR_STUB): $(CONFIGMGR_SRC)
	$(COPY) $< $@
endif

$(CONFIGMGR_OBJ): $(CONFIGMGR_STUB) $(SRC_DIR)/ConfigManager.h $(STUBS_DIR)/Preferences.h $(STUBS_DIR)/nvs_flash.h $(STUBS_DIR)/freertos/FreeRTOS.h $(STUBS_DIR)/LittleFS.h
	$(CXX) $(CXXFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) $(REAL_CM_FLAGS) -c -o $@ $<

$(CONFIGVALIDATOR_AJ_OBJ): $(CONFIGVALIDATOR_AJ_SRC) $(SRC_DIR)/ConfigValidator.h
	$(CXX) $(CXXFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) $(REAL_CM_FLAGS) -c -o $@ $<

$(NVSSTORE_OBJ): $(SRC_DIR)/NvsStore.cpp $(SRC_DIR)/NvsStore.h $(STUBS_DIR)/Preferences.h
	$(CXX) $(CXXFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) $(REAL_CM_FLAGS) -c -o $@ $<

$(CM_HARNESS_OBJ): config_manager_harness.cpp $(SRC_DIR)/ConfigManager.h $(STUBS_DIR)/Preferences.h $(STUBS_DIR)/LittleFS.h
	$(CXX) $(CXXFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) $(REAL_CM_FLAGS) -c -o $@ $<

test_alerts_persist_real$(BIN_EXT): test_alerts_persist_real.cpp $(CONFIGMGR_OBJ) $(NVSSTORE_OBJ) $(CM_HARNESS_OBJ) $(CONFIGVALIDATOR_AJ_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) $(REAL_CM_FLAGS) -o $@ test_alerts_persist_real.cpp $(CONFIGMGR_OBJ) $(NVSSTORE_OBJ) $(CM_HARNESS_OBJ) $(CONFIGVALIDATOR_AJ_OBJ)

test_system_persist_real$(BIN_EXT): test_system_persist_real.cpp $(CONFIGMGR_OBJ) $(NVSSTORE_OBJ) $(CM_HARNESS_OBJ) $(CONFIGVALIDATOR_AJ_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) $(REAL_CM_FLAGS) -o $@ test_system_persist_real.cpp $(CONFIGMGR_OBJ) $(NVSSTORE_OBJ) $(CM_HARNESS_OBJ) $(CONFIGVALIDATOR_AJ_OBJ)

# --- ntp_persist_real: compiles the REAL production NtpManager.cpp against the
# --- REAL ArduinoJson, so the timezone persistence bug surfaces on the host.
# --- ntp_manager_linux.cpp is a copy of the production source with the global
# --- `timezone` renamed to ntpTimeZoneGlobal (single token, GNU sed): glibc
# --- declares `extern long int timezone` under its feature macros, which would
# --- clash with the production `extern String timezone;` on the host. Silent
# --- only on Linux; Windows/MinGW would need the same rename.
NTPMGR_HARNESS_OBJ := ntp_manager_harness$(OBJ_TAG).o
NTPMGR_OBJ         := ntp_manager$(OBJ_TAG).o
NTPMGR_STUB        := ntp_manager_linux.cpp

ifeq ($(OS),Windows_NT)
$(NTPMGR_STUB): $(SRC_DIR)/NtpManager.cpp
	$(COPY) $(subst /,\,$<) $(subst /,\,$@)
else
$(NTPMGR_STUB): $(SRC_DIR)/NtpManager.cpp
	$(COPY) $< $@ && sed -i 's/\bextern String timezone;/\nextern String ntpTimeZoneGlobal;/; s/ timezone = / ntpTimeZoneGlobal = /g; s/^void configTzTime(const char\*, const char\*);//; a void configTzTime(const char*, const char*);' $@
endif

$(NTPMGR_OBJ): $(NTPMGR_STUB) $(SRC_DIR)/NtpManager.h $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/LittleFS.h $(STUBS_DIR)/littlefs_manager.h
	$(CXX) $(CXXFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) -c -o $@ $<

$(NTPMGR_HARNESS_OBJ): ntp_manager_harness.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/LittleFS.h
	$(CXX) $(CXXFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) -c -o $@ $<

test_ntp_persist_real$(BIN_EXT): test_ntp_persist_real.cpp $(NTPMGR_OBJ) $(NTPMGR_HARNESS_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) -o $@ test_ntp_persist_real.cpp $(NTPMGR_OBJ) $(NTPMGR_HARNESS_OBJ)

# --- route_registry: standalone reimpl (registration + lookup semantics) ---
test_route_registry$(BIN_EXT): test_route_registry.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_route_registry.cpp

# --- auth: standalone reimpl (Basic Auth decision logic, viewer read-only) ---
test_auth$(BIN_EXT): test_auth.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_auth.cpp

# --- alert_pipeline: uses MockConfigStore/MockEmailService/MockLogger ---
test_alert_pipeline$(BIN_EXT): test_alert_pipeline.cpp $(STUBS_DIR)/MockConfigStore.h $(STUBS_DIR)/MockEmailService.h $(STUBS_DIR)/MockLogger.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_alert_pipeline.cpp

# --- scheduler_commands: standalone reimpl (SYS prefix, dt slot, interval) ---
test_scheduler_commands$(BIN_EXT): test_scheduler_commands.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_scheduler_commands.cpp

# --- day_report_fallback: compiles production header (pure decision logic) ---
test_day_report_fallback$(BIN_EXT): test_day_report_fallback.cpp $(SRC_DIR)/day_report_fallback.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_day_report_fallback.cpp

# --- sensor_config_cycle: uses MockConfigStore (save/load round-trip) ---
test_sensor_config_cycle$(BIN_EXT): test_sensor_config_cycle.cpp $(STUBS_DIR)/MockConfigStore.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_sensor_config_cycle.cpp

# --- config_defaults: compiles production config_defaults.h (sentinel) ---
test_config_defaults$(BIN_EXT): test_config_defaults.cpp $(SRC_DIR)/config_defaults.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -I$(SRC_DIR) -o $@ test_config_defaults.cpp

# --- handler_json: standalone reimpl (jsonEscape, action/status JSON) ---
test_handler_json$(BIN_EXT): test_handler_json.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_handler_json.cpp

# --- handler_post_persist: POST /api/config persistence via MockConfigStore ---
# Mirrors config_handler.cpp::handleConfigPost() with real JSON round-trips.
test_handler_post_persist$(BIN_EXT): test_handler_post_persist.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(STUBS_DIR)/MockConfigStore.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_handler_post_persist.cpp

# --- sensor_base_persist: compiles production sensor_config_base.h CRTP ---
# sensor_config_base_stub.h is a copy of the production header so that its
# quoted include "../littlefs_manager.h" resolves via tests/littlefs_manager.h
# (forwarding to stubs/littlefs_manager.h) instead of src/. Needs -I$(SRC_DIR)/sensors
# for the production header itself and -I.. for the forwarding header.
SENSOR_BASE_SRC := $(SRC_DIR)/sensors/sensor_config_base.h
SENSOR_BASE_STUB := sensor_config_base_stub.h
ifeq ($(OS),Windows_NT)
$(SENSOR_BASE_STUB): $(SENSOR_BASE_SRC)
	copy /y $(subst /,\,$<) $(subst /,\,$@) > nul
else
$(SENSOR_BASE_STUB): $(SENSOR_BASE_SRC)
	$(COPY) $< $@
endif

test_sensor_base_persist$(BIN_EXT): test_sensor_base_persist.cpp $(SENSOR_BASE_STUB) $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(STUBS_DIR)/LittleFS.h $(STUBS_DIR)/littlefs_manager.h ../littlefs_manager.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -I$(SRC_DIR)/sensors -I.. -o $@ test_sensor_base_persist.cpp

# --- radio_redirect: standalone reimpl (3xx redirect chain decision) ---
test_radio_redirect$(BIN_EXT): test_radio_redirect.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_radio_redirect.cpp

# --- radio_browser: standalone reimpl (search URL + field simplification) ---
test_radio_browser$(BIN_EXT): test_radio_browser.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_radio_browser.cpp

# --- i2c_scan_logic: compiles production header (JSON builder + known-name table) ---
test_i2c_scan_logic$(BIN_EXT): test_i2c_scan_logic.cpp $(SRC_DIR)/i2c_scan_logic.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_i2c_scan_logic.cpp

# --- radio_schedule_core: compiles production header (pure weekly-window logic) ---
test_radio_schedule_core$(BIN_EXT): test_radio_schedule_core.cpp $(SRC_DIR)/radio_schedule_core.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_radio_schedule_core.cpp

# --- radio_elapsed: standalone reimpl (stream "minutes playing" accumulation) ---
test_radio_elapsed$(BIN_EXT): test_radio_elapsed.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_radio_elapsed.cpp

# --- upnp_didl: standalone reimpl (DIDL-Lite parser + SOAP BrowseMetadata flag) ---
test_upnp_didl$(BIN_EXT): test_upnp_didl.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_upnp_didl.cpp

# --- audio_i2s_poc: compiles production pure-PCM header (Phase 1 ESP_I2S PoC) ---
test_audio_i2s_poc$(BIN_EXT): test_audio_i2s_poc.cpp $(SRC_DIR)/audio_i2s_poc.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_audio_i2s_poc.cpp

# --- ogg_parser: compiles the production first-party OGG demuxer + Opus
# --- helpers (ogg_parser.h) against a real OGG Opus file + synthetic edges ---
test_ogg_parser$(BIN_EXT): test_ogg_parser.cpp $(SRC_DIR)/ogg_parser.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ogg_parser.cpp

# --- opus_head: OpusHead + TOC helpers from the production ogg_parser.h ---
test_opus_head$(BIN_EXT): test_opus_head.cpp $(SRC_DIR)/ogg_parser.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_opus_head.cpp

# --- stb_vorbis_decode: compiles the real stb_vorbis decoder (Unlicense)
# --- against a known OGG Vorbis vector. The implementation lives in a
# --- separate TU (stb_vorbis_impl.cpp) because the header leaks macros (C,
# --- CHECK) that collide with doctest.h.
STB_VORBIS_OBJ := stb_vorbis_impl$(OBJ_TAG).o

$(STB_VORBIS_OBJ): stb_vorbis_impl.cpp ../../chatgpt/lib/stb_vorbis/src/stb_vorbis.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I../../chatgpt/lib/stb_vorbis/src -c -o $@ $<

test_stb_vorbis_decode$(BIN_EXT): test_stb_vorbis_decode.cpp $(STB_VORBIS_OBJ) ../../chatgpt/lib/stb_vorbis/src/stb_vorbis.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -I../../chatgpt/lib/stb_vorbis/src -o $@ test_stb_vorbis_decode.cpp $(STB_VORBIS_OBJ)

# --- audio_mp3_decoder: compiles real minimp3 (CC0) against a known MP3 frame ---
test_audio_mp3_decoder$(BIN_EXT): test_audio_mp3_decoder.cpp ../../chatgpt/lib/minimp3/src/minimp3.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -I../../chatgpt/lib/minimp3/src -o $@ test_audio_mp3_decoder.cpp

# --- audio_flac_decoder: compiles real dr_flac (Unlicense) against a known FLAC frame ---
test_audio_flac_decoder$(BIN_EXT): test_audio_flac_decoder.cpp ../../chatgpt/lib/dr_flac/src/dr_flac.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -I../../chatgpt/lib/dr_flac/src -o $@ test_audio_flac_decoder.cpp

# --- audio_source_buffer: compiles production first-party AudioSourceBuffer
# --- against a mock source ---
test_audio_source_buffer$(BIN_EXT): test_audio_source_buffer.cpp $(SRC_DIR)/audio_source_buffer.cpp $(SRC_DIR)/audio_source_buffer.h $(SRC_DIR)/audio_core.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_audio_source_buffer.cpp $(SRC_DIR)/audio_source_buffer.cpp

# --- adts_parser: compiles production first-party ADTS header parser ---
test_adts_parser$(BIN_EXT): test_adts_parser.cpp $(SRC_DIR)/adts_parser.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_adts_parser.cpp

# --- wav_parser: compiles production first-party WAV header parser ---
test_wav_parser$(BIN_EXT): test_wav_parser.cpp $(SRC_DIR)/wav_parser.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_wav_parser.cpp

# --- audio_limiter: standalone reimpl of the EQ soft-knee limiter ---
test_audio_limiter$(BIN_EXT): test_audio_limiter.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_audio_limiter.cpp

# --- audio_timing: standalone reimpl of the I2S clock-accuracy math ---
test_audio_timing$(BIN_EXT): test_audio_timing.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_audio_timing.cpp

# --- audio_rolling_buffer: decoder's rolling input-buffer algorithm ---
test_audio_rolling_buffer$(BIN_EXT): test_audio_rolling_buffer.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_audio_rolling_buffer.cpp

# --- audio_mp3_eof: real minimp3 + device rolling loop vs teste.mp3 ---
test_audio_mp3_eof$(BIN_EXT): test_audio_mp3_eof.cpp ../../chatgpt/lib/minimp3/src/minimp3.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -I../../chatgpt/lib/minimp3/src -o $@ test_audio_mp3_eof.cpp

# --- radio_favicon: compiles production first-party favicon derivation header ---
test_radio_favicon$(BIN_EXT): test_radio_favicon.cpp $(SRC_DIR)/radio_favicon.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_radio_favicon.cpp

# --- icy_demux: production Shoutcast/Icecast metadata demuxer (pure) ---
test_icy_demux$(BIN_EXT): test_icy_demux.cpp $(SRC_DIR)/icy_demux.cpp $(SRC_DIR)/icy_demux.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_icy_demux.cpp $(SRC_DIR)/icy_demux.cpp

# --- audio_ring: production PSRAM ring + producer pump (pure) ---
test_audio_ring$(BIN_EXT): test_audio_ring.cpp $(SRC_DIR)/audio_ring.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_audio_ring.cpp

# --- do_config: standalone reimpl (DO name/invert/label decision logic) ---
test_do_config$(BIN_EXT): test_do_config.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_do_config.cpp

# --- shift_window: standalone reimpl of shift detection + window math ---
test_shift_window$(BIN_EXT): test_shift_window.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_shift_window.cpp

# --- email_body_format: standalone reimpl of shift email body format ---
test_email_body_format$(BIN_EXT): test_email_body_format.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_email_body_format.cpp

# --- camera_stream: standalone reimpl of MJPEG/recorder stability policies ---
test_camera_stream$(BIN_EXT): test_camera_stream.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_stream.cpp

# --- camera_stream_fps: compiles the production header (pure, no Arduino deps) ---
test_camera_stream_fps$(BIN_EXT): test_camera_stream_fps.cpp $(SRC_DIR)/camera_stream_fps.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_stream_fps.cpp

# --- camera_p4_h264: compiles the production header (pure, no Arduino deps) ---
test_camera_p4_h264$(BIN_EXT): test_camera_p4_h264.cpp $(SRC_DIR)/camera_p4_h264.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_p4_h264.cpp

# --- camera_p4_vision: compiles the production header (pure, no Arduino deps) ---
test_camera_p4_vision$(BIN_EXT): test_camera_p4_vision.cpp $(SRC_DIR)/camera_p4_vision.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_p4_vision.cpp

# --- ethernet_rx_watchdog: compiles the production header (pure, no ESP deps) ---
test_ethernet_rx_watchdog$(BIN_EXT): test_ethernet_rx_watchdog.cpp $(SRC_DIR)/ethernet_rx_watchdog.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ethernet_rx_watchdog.cpp

# --- psram_rules: alignment/tile maths (pure, no ESP deps) ---
test_psram_rules$(BIN_EXT): test_psram_rules.cpp $(SRC_DIR)/psram_rules.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_psram_rules.cpp

# --- flash_media_gate: defer/forced decision (pure, no ESP deps) ---
test_flash_media_gate$(BIN_EXT): test_flash_media_gate.cpp $(SRC_DIR)/flash_media_gate.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_flash_media_gate.cpp

# --- p4_clock: one-clock-read helpers (pure, no ESP deps) ---
test_p4_clock$(BIN_EXT): test_p4_clock.cpp $(SRC_DIR)/p4_clock.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_p4_clock.cpp

# --- console_transport: which console carries commands (pure, no ESP deps) ---
test_console_transport$(BIN_EXT): test_console_transport.cpp $(SRC_DIR)/console_transport.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_console_transport.cpp

# --- selftest_result: PASS/WARN/FAIL/SKIP model (pure, no ESP deps) ---
test_selftest_result$(BIN_EXT): test_selftest_result.cpp $(SRC_DIR)/selftest_result.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_selftest_result.cpp

# --- camera_record_naming: compiles the production header (pure, no Arduino deps) ---
test_camera_record_naming$(BIN_EXT): test_camera_record_naming.cpp $(SRC_DIR)/camera_record_naming.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_record_naming.cpp

# --- camera_record_error: compiles the production header (pure, no Arduino deps) ---
test_camera_record_error$(BIN_EXT): test_camera_record_error.cpp $(SRC_DIR)/camera_record_error.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_record_error.cpp

# --- camera_record_pump: P2 staging-pump feed + idle-pump fallback (pure) ---
test_camera_record_pump$(BIN_EXT): test_camera_record_pump.cpp $(SRC_DIR)/camera_stream_policy.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_record_pump.cpp

# --- camera_motion_uyvy: compiles the production header (pure, no Arduino deps) ---
test_camera_motion_uyvy$(BIN_EXT): test_camera_motion_uyvy.cpp $(SRC_DIR)/camera_motion_uyvy.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_motion_uyvy.cpp

# --- camera_motion_jpeg: P8 JPEG dims/scale + RGB565 box downsample ---
test_camera_motion_jpeg$(BIN_EXT): test_camera_motion_jpeg.cpp $(SRC_DIR)/camera_motion_jpeg.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_motion_jpeg.cpp

# --- camera_p4_perf: standalone reimpl of resList ordering + P4 fps clamp ---
test_camera_p4_perf$(BIN_EXT): test_camera_p4_perf.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_p4_perf.cpp

# --- camera_stream_policy: viewer cap + pump decisions, production header (pure) ---
test_camera_stream_policy$(BIN_EXT): test_camera_stream_policy.cpp $(SRC_DIR)/camera_stream_policy.h $(SRC_DIR)/camera_stream_slots.h $(SRC_DIR)/camera_stream_wire.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_stream_policy.cpp

# --- camera_stream_slots: MJPEG slot ring selection, production header (pure) ---
test_camera_stream_slots$(BIN_EXT): test_camera_stream_slots.cpp $(SRC_DIR)/camera_stream_slots.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_stream_slots.cpp

# --- camera_rtsp_proto: RTSP request/transport, SDP, RTP-JPEG, SRT (pure) ---
test_camera_rtsp_proto$(BIN_EXT): test_camera_rtsp_proto.cpp $(SRC_DIR)/camera_rtsp_proto.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_rtsp_proto.cpp

# --- camera_p3_viewer_ring: 3-slot viewer ring, pin/unpin hand-off (pure) ---
test_camera_p3_viewer_ring$(BIN_EXT): test_camera_p3_viewer_ring.cpp $(SRC_DIR)/camera_stream_slots.h $(SRC_DIR)/camera_stream_policy.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_p3_viewer_ring.cpp

# --- camera_p4_usb_isoc: isoc verdict/tokens, production header (pure) ---
test_camera_p4_usb_isoc$(BIN_EXT): test_camera_p4_usb_isoc.cpp $(SRC_DIR)/camera_p4_usb_isoc.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_p4_usb_isoc.cpp

# --- camera_p4_isp: ISP colour profiles + gamma invariants (pure) ---
test_camera_p4_isp$(BIN_EXT): test_camera_p4_isp.cpp $(SRC_DIR)/camera_p4_isp.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_p4_isp.cpp

# --- camera_p4_uvc: UVC transfer sizes + USB mode selection (pure) ---
test_camera_p4_uvc$(BIN_EXT): test_camera_p4_uvc.cpp $(SRC_DIR)/camera_p4_uvc.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_p4_uvc.cpp

# --- camera_psram_ring: compiles the production header (pure, no Arduino deps) ---
test_camera_psram_ring$(BIN_EXT): test_camera_psram_ring.cpp $(SRC_DIR)/camera_psram_ring.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_psram_ring.cpp

# --- camera_resolution: compiles the production parser + mode table (pure C, no Arduino deps) ---
test_camera_resolution$(BIN_EXT): test_camera_resolution.cpp $(SRC_DIR)/camera_resolution.h $(SRC_DIR)/camera_stream_profile.h $(SRC_DIR)/camera_resolution.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_resolution.cpp

# --- camera_sensor: compiles production header (PID -> name/max framesize) ---
test_camera_sensor$(BIN_EXT): test_camera_sensor.cpp $(SRC_DIR)/camera_sensor_map.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_camera_sensor.cpp

# --- camera_api: standalone reimpl of /api/camera/config POST pipeline ---
test_camera_api$(BIN_EXT): test_camera_api.cpp $(SRC_DIR)/camera_stream_profile.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_api.cpp

# --- camera_motion: standalone reimpl of motion integration guards ---
test_camera_motion$(BIN_EXT): test_camera_motion.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_motion.cpp

# --- camera_initguard: standalone reimpl of init/stop serialisation ---
test_camera_initguard$(BIN_EXT): test_camera_initguard.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_initguard.cpp

# --- touch7_logic: compiles the production header (pure, no Arduino deps) ---
test_touch7_logic$(BIN_EXT): test_touch7_logic.cpp $(SRC_DIR)/touch7_peers_logic.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_touch7_logic.cpp

# --- touch7_geo: compiles the production header (pure, no Arduino deps) ---
test_touch7_geo$(BIN_EXT): test_touch7_geo.cpp $(SRC_DIR)/touch7_geo.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_touch7_geo.cpp

# --- touch7_blit: peer picture fit (production header, pure, no deps) ---
test_touch7_blit$(BIN_EXT): test_touch7_blit.cpp $(SRC_DIR)/touch7_blit.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_touch7_blit.cpp

# --- touch7_grid: cells, card anatomy, sections (production header) ---
test_touch7_grid$(BIN_EXT): test_touch7_grid.cpp $(SRC_DIR)/touch7_grid.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_touch7_grid.cpp

# --- camera_autostart: standalone reimpl of Task 3 boot auto-start hooks ---
test_camera_autostart$(BIN_EXT): test_camera_autostart.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_camera_autostart.cpp

# --- proximity_oee_csv: standalone reimpl of weekly OEE CSV pure helpers ---
test_proximity_oee_csv$(BIN_EXT): test_proximity_oee_csv.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(SRC_DIR)/sensors/proximity_manager.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_proximity_oee_csv.cpp

# --- proximity_shiftbase: standalone reimpl of shift-baseline restore guard ---
test_proximity_shiftbase$(BIN_EXT): test_proximity_shiftbase.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_proximity_shiftbase.cpp

test_proximity_chart$(BIN_EXT): test_proximity_chart.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(SRC_DIR)/sensors/proximity_manager.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_proximity_chart.cpp
test_proximity_inactivity$(BIN_EXT): test_proximity_inactivity.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_proximity_inactivity.cpp
# --- proximity_setup_routing: standalone reimpl (gate-OFF pulses -> setup_count) ---
test_proximity_setup_routing$(BIN_EXT): test_proximity_setup_routing.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_proximity_setup_routing.cpp
# --- proximity_day_aligned: compiles the REAL production header — validates the exact
#     shift-aligned day logic shared by the CSV writer and the SHIFTDAY reads ---
test_proximity_day_aligned$(BIN_EXT): test_proximity_day_aligned.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(SRC_DIR)/sensors/proximity_manager.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_proximity_day_aligned.cpp
# --- proximity_day_oee: compiles the REAL production header — validates the
#     day-key rollover detector and the day-so-far OEE window math ---
test_proximity_day_oee$(BIN_EXT): test_proximity_day_oee.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(SRC_DIR)/sensors/proximity_manager.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_proximity_day_oee.cpp
# --- proximity_oee_alerts: compiles the REAL production header — validates the
#     OEE-alert fire decision used by proximityOeeAlertTick (alertas OEE tab) ---
test_proximity_oee_alerts$(BIN_EXT): test_proximity_oee_alerts.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(SRC_DIR)/sensors/proximity_manager.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_proximity_oee_alerts.cpp
test_chart_history_stream$(BIN_EXT): test_chart_history_stream.cpp $(SRC_DIR)/chart_stream_decimate.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_chart_history_stream.cpp

# --- alerts_save_safe: standalone reimpl (sanitize + writeJsonAtomic verify + heal-on-load) ---
test_alerts_save_safe$(BIN_EXT): test_alerts_save_safe.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_alerts_save_safe.cpp

# --- eth_config_mac: standalone reimpl (MAC override preserved vs applied decision) ---
test_eth_config_mac$(BIN_EXT): test_eth_config_mac.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ test_eth_config_mac.cpp

# --- usb_chip_table: extract header (chip auto-detect, pure logic) ---
test_usb_chip_table$(BIN_EXT): test_usb_chip_table.cpp $(SRC_DIR)/usb_chip_table.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_usb_chip_table.cpp

# --- usb_ch340_divisor: extract header (baud divisor encoding, pure logic) ---
test_usb_ch340_divisor$(BIN_EXT): test_usb_ch340_divisor.cpp $(SRC_DIR)/usb_ch340_divisor.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_usb_ch340_divisor.cpp

# --- usb_ch340_init_seq: extract header (kernel configure order + gates, pure logic) ---
test_usb_ch340_init_seq$(BIN_EXT): test_usb_ch340_init_seq.cpp $(SRC_DIR)/usb_ch340_init_seq.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_usb_ch340_init_seq.cpp

test_usbip_protocol$(BIN_EXT): test_usbip_protocol.cpp $(SRC_DIR)/usbip_allowlist.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -I$(SRC_DIR) -o $@ test_usbip_protocol.cpp

# --- run all ---
test: $(BUILD_BINS)
	$(info Run each test binary individually from the CI script.)

clean:
	$(RM) *.o
	$(RM) test_modbus_crc$(BIN_EXT) test_charset$(BIN_EXT) test_string_utils$(BIN_EXT) test_recipient_matching$(BIN_EXT) test_unikon_checksum$(BIN_EXT) test_grbl_parser$(BIN_EXT) test_grbl_resume$(BIN_EXT) test_grbl_rx_watchdog$(BIN_EXT) test_email_builder$(BIN_EXT) test_config_utils$(BIN_EXT) test_config_validator$(BIN_EXT) test_pack_validator$(BIN_EXT) test_probe_grid$(BIN_EXT) test_grbl_sender$(BIN_EXT) test_proximity_debounce$(BIN_EXT) test_proximity_oee$(BIN_EXT) test_proximity_goal_do$(BIN_EXT) test_proximity_persist$(BIN_EXT) test_dualfile_utils$(BIN_EXT) test_atomic_write$(BIN_EXT) test_config_registry$(BIN_EXT) test_config_parse$(BIN_EXT) test_littlefs_store$(BIN_EXT) test_route_registry$(BIN_EXT) test_auth$(BIN_EXT) test_alert_pipeline$(BIN_EXT) test_scheduler_commands$(BIN_EXT) test_day_report_fallback$(BIN_EXT) test_sensor_config_cycle$(BIN_EXT) test_config_defaults$(BIN_EXT) test_handler_json$(BIN_EXT) test_sensor_base_persist$(BIN_EXT) test_handler_post_persist$(BIN_EXT) test_radio_redirect$(BIN_EXT) test_radio_browser$(BIN_EXT) test_i2c_scan_logic$(BIN_EXT) test_radio_schedule_core$(BIN_EXT) test_radio_elapsed$(BIN_EXT) test_upnp_didl$(BIN_EXT) test_audio_i2s_poc$(BIN_EXT) test_audio_mp3_decoder$(BIN_EXT) test_audio_flac_decoder$(BIN_EXT) test_audio_source_buffer$(BIN_EXT) test_adts_parser$(BIN_EXT) test_wav_parser$(BIN_EXT) test_audio_limiter$(BIN_EXT) test_radio_favicon$(BIN_EXT) test_audio_timing$(BIN_EXT) test_audio_rolling_buffer$(BIN_EXT) test_audio_mp3_eof$(BIN_EXT) test_icy_demux$(BIN_EXT) test_audio_ring$(BIN_EXT) test_do_config$(BIN_EXT) test_shift_window$(BIN_EXT) test_email_body_format$(BIN_EXT) test_proximity_chart$(BIN_EXT) test_proximity_inactivity$(BIN_EXT) test_proximity_setup_routing$(BIN_EXT) test_alerts_save_safe$(BIN_EXT) test_chart_history_stream$(BIN_EXT) test_eth_config_mac$(BIN_EXT) test_usb_chip_table$(BIN_EXT) test_usb_ch340_divisor$(BIN_EXT) test_usb_ch340_init_seq$(BIN_EXT) test_proximity_day_aligned$(BIN_EXT) test_proximity_day_oee$(BIN_EXT) test_proximity_oee_alerts$(BIN_EXT) test_proximity_oee_csv$(BIN_EXT) test_proximity_shiftbase$(BIN_EXT) test_alerts_persist_real$(BIN_EXT) test_system_persist_real$(BIN_EXT) test_ntp_persist_real$(BIN_EXT) test_camera_stream$(BIN_EXT) test_camera_api$(BIN_EXT) test_camera_motion$(BIN_EXT) test_camera_sensor$(BIN_EXT) test_camera_autostart$(BIN_EXT) test_camera_initguard$(BIN_EXT) test_camera_record_naming$(BIN_EXT) test_camera_record_error$(BIN_EXT) test_camera_record_pump$(BIN_EXT) test_touch7_logic$(BIN_EXT) test_touch7_geo$(BIN_EXT) test_touch7_blit$(BIN_EXT) test_touch7_grid$(BIN_EXT) test_sensor_rtc_tail$(BIN_EXT) test_proximity_csv_restore$(BIN_EXT) test_camera_resolution$(BIN_EXT) test_sd_layout$(BIN_EXT) test_sensor_history_sources$(BIN_EXT) test_rtc_state_util test_reboot_anchor_logic$(BIN_EXT) test_nvs_write_guard$(BIN_EXT) test_ogg_parser$(BIN_EXT) test_opus_head$(BIN_EXT) test_stb_vorbis_decode$(BIN_EXT) test_sensor_day_report$(BIN_EXT) test_email_body_archive$(BIN_EXT) test_lfs_mutex_guard$(BIN_EXT) test_email_flash_rpc$(BIN_EXT) test_usbip_protocol$(BIN_EXT) test_email_recipients$(BIN_EXT) test_email_event_fields$(BIN_EXT) test_ftp_status_store$(BIN_EXT) test_sd_mutex_guard$(BIN_EXT) test_ftp_stream_guard$(BIN_EXT) test_web_session_tracker$(BIN_EXT) test_email_validation$(BIN_EXT) test_alerts_limits$(BIN_EXT) test_alerts_options$(BIN_EXT) test_ua_classify$(BIN_EXT) test_storage_settings$(BIN_EXT) test_display_preview$(BIN_EXT) test_access_page_markup$(BIN_EXT) test_alerts_slot_merge$(BIN_EXT) test_chart_mirror_guard$(BIN_EXT) test_rs232_chart_serve$(BIN_EXT) test_sched_dt_slots$(BIN_EXT) test_commands_save_all$(BIN_EXT) test_daily_reboot_single_source$(BIN_EXT) test_commands_param_interval$(BIN_EXT) test_config_int_field$(BIN_EXT) test_lang_gzip_tx$(BIN_EXT) test_password_field_input$(BIN_EXT) test_access_page_gate$(BIN_EXT) test_access_limits$(BIN_EXT) test_recipients_dont_copy$(BIN_EXT) test_recipients_save_all$(BIN_EXT) test_recipients_freq$(BIN_EXT) test_recipient_slot_json$(BIN_EXT) test_recipient_email_cap$(BIN_EXT) test_monitor_session_dead_state$(BIN_EXT) test_serial_monitor_render$(BIN_EXT) test_serial_monitor_window$(BIN_EXT) test_cmd_reply_nonjson$(BIN_EXT) test_unikon_training$(BIN_EXT) test_ftp_client$(BIN_EXT) test_storage_default$(BIN_EXT) test_bricon_mode$(BIN_EXT) test_camera_stream_fps$(BIN_EXT) test_camera_p4_h264$(BIN_EXT) test_camera_p4_vision$(BIN_EXT) test_camera_motion_uyvy$(BIN_EXT) test_camera_motion_jpeg$(BIN_EXT) test_camera_p4_perf$(BIN_EXT) test_camera_p4_usb_isoc$(BIN_EXT) test_camera_p4_uvc$(BIN_EXT) test_camera_p4_isp$(BIN_EXT) test_camera_psram_ring$(BIN_EXT) test_camera_stream_policy$(BIN_EXT) test_camera_stream_slots$(BIN_EXT) test_camera_p3_viewer_ring$(BIN_EXT) test_rtc_state_util$(BIN_EXT) test_chart_ring_serve$(BIN_EXT) test_email_day_dedupe$(BIN_EXT) test_email_day_sources$(BIN_EXT) test_storage_paths$(BIN_EXT) test_rs232_capture_policy$(BIN_EXT) test_ipg_laser_csv$(BIN_EXT) test_api_surface_contract$(BIN_EXT) test_modbus_reg_types$(BIN_EXT) test_modbus_block$(BIN_EXT) test_modbus_rx_line$(BIN_EXT) test_modbus_weekly$(BIN_EXT) test_weekly_rollup$(BIN_EXT) test_tdk_endurance$(BIN_EXT) test_modbus_page_contract$(BIN_EXT) test_api_boundaries$(BIN_EXT) test_camera_p4_timing_single_source$(BIN_EXT) test_tdk_lambda_parser$(BIN_EXT) test_screen_cards$(BIN_EXT) test_tdk_lambda_page$(BIN_EXT) test_tdk_csv_name$(BIN_EXT) test_ethernet_rx_watchdog$(BIN_EXT) test_psram_rules$(BIN_EXT) test_flash_media_gate$(BIN_EXT) test_p4_clock$(BIN_EXT) test_console_transport$(BIN_EXT) test_selftest_result$(BIN_EXT) test_tdk_program$(BIN_EXT) test_audio_stall_counter$(BIN_EXT) test_s7_client$(BIN_EXT) test_omron_client$(BIN_EXT) test_net_sniffer$(BIN_EXT) test_net_sniffer_contract$(BIN_EXT) test_ir$(BIN_EXT) test_ir_ac$(BIN_EXT) test_ir_routes_contract$(BIN_EXT) test_ir_schedule$(BIN_EXT) test_ir_control$(BIN_EXT) test_weather_station$(BIN_EXT) test_weather_routes_contract$(BIN_EXT) test_ir_log$(BIN_EXT) test_ir_runner$(BIN_EXT) test_ir_adaptive$(BIN_EXT) test_ir_smartir$(BIN_EXT) test_camera_rtsp_proto$(BIN_EXT)
	$(RM) charset_conversion*.o config_validator*.o string_utils*.o string_utils_stub.cpp
	$(RM) stb_vorbis_impl*.o
	$(RM) littlefs_store*.o littlefs_store_stub.cpp
	$(RM) config_manager*.o nvs_store*.o config_manager_stub.cpp config_manager_harness*.o config_validator_aj*.o
	$(RM) ntp_manager*.o ntp_manager_harness*.o ntp_manager_linux.cpp
	$(RM) sensor_config_base_stub.h
	$(RM) *.gcda *.gcno *.gcov *.d
	$(RM) .skipped-tests

# --- sd_layout: central SD path convention (all packs) ---
test_sd_layout$(BIN_EXT): test_sd_layout.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_sd_layout.cpp

# --- sensor_history_sources: pure source-selection / tail-budget helpers ---
test_sensor_history_sources$(BIN_EXT): test_sensor_history_sources.cpp $(SRC_DIR)/sensor_history_merge.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_sensor_history_sources.cpp

# --- sensor_day_report: pure ShiftEnd-style SensorDay body (resumo + 24 barras) ---
test_sensor_day_report$(BIN_EXT): test_sensor_day_report.cpp $(SRC_DIR)/sensor_day_report.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_sensor_day_report.cpp

# --- email_body_archive: T24 tipo-por-subject + path /{sys}/<tipo>_<data>_<hora>.txt ---
test_email_body_archive$(BIN_EXT): test_email_body_archive.cpp $(SRC_DIR)/email_body_archive.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_email_body_archive.cpp

# --- lfs_mutex_guard: WDT-safe sliced lock wait + race-free lazy publication ---
test_lfs_mutex_guard$(BIN_EXT): test_lfs_mutex_guard.cpp $(SRC_DIR)/lfs_mutex_guard.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_lfs_mutex_guard.cpp

# --- chart_mirror_guard: RS232 .chart LittleFS mirror cadence + record bytes (SD-8) ---
test_chart_mirror_guard$(BIN_EXT): test_chart_mirror_guard.cpp $(SRC_DIR)/chart_mirror_guard.h $(SRC_DIR)/chart_record_write.h $(STUBS_DIR)/LittleFS.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_chart_mirror_guard.cpp

# --- alerts_slot_merge: disabled alert rows keep their values (ALERTS-6) ---
test_alerts_slot_merge$(BIN_EXT): test_alerts_slot_merge.cpp $(SRC_DIR)/alerts_slot_merge.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_alerts_slot_merge.cpp

# --- access_page_markup: session list + terminate-all hooks (ACC-1) ---
test_access_page_markup$(BIN_EXT): test_access_page_markup.cpp $(SRC_DIR)/webpages/assets/page_access_asset.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_access_page_markup.cpp

# --- sdcard_page_body: /sdcard body order + commands card (SD-2/SD-3) ---
test_storage_settings$(BIN_EXT): test_storage_settings.cpp $(SRC_DIR)/webpages/assets/fragments_storage_asset.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_storage_settings.cpp $(SRC_DIR)/webpages/assets/fragments_storage_asset.cpp

# --- display_preview: /api/display JSON + line-3 content switch (T58) ---
test_display_preview$(BIN_EXT): test_display_preview.cpp $(SRC_DIR)/screen/screen_preview.h $(SRC_DIR)/screen/screen_cards.h $(SRC_DIR)/screen/screen_capabilities.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSELECTED_PACK=0 -DENABLE_LCD_SCREEN=1 -DSCREEN_TYPE=1 -o $@ test_display_preview.cpp

# --- ua_classify: phone -> /m, desktop/tablet -> full controller (UID 288) ---
test_ua_classify$(BIN_EXT): test_ua_classify.cpp $(SRC_DIR)/ua_classify.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ua_classify.cpp

# --- alerts_options: the slot markup that ships (options + live-state div) ---
test_alerts_options$(BIN_EXT): test_alerts_options.cpp $(SRC_DIR)/alerts_max_per_day_options.h $(SRC_DIR)/alerts_limits.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_alerts_options.cpp

# --- alerts_limits: one max/day range for the alerts UI and the API ---
test_alerts_limits$(BIN_EXT): test_alerts_limits.cpp $(SRC_DIR)/alerts_limits.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_alerts_limits.cpp

# --- email_validation: alert slot e-mail rule (shared by handlers + page JS) ---
test_email_validation$(BIN_EXT): test_email_validation.cpp $(SRC_DIR)/email_validation.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_email_validation.cpp

# --- web_session_tracker: multi-client staleness rule (heartbeat == activity) ---
test_web_session_tracker$(BIN_EXT): test_web_session_tracker.cpp $(SRC_DIR)/web_session_tracker.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_web_session_tracker.cpp

# --- ftp_stream_guard: storage lock scope for the FTP upload stream ---
test_ftp_stream_guard$(BIN_EXT): test_ftp_stream_guard.cpp $(SRC_DIR)/ftp_stream_guard.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ftp_stream_guard.cpp

# --- sd_mutex_guard: SD mutex watchdog thresholds (WARN -> RESET) ---
test_sd_mutex_guard$(BIN_EXT): test_sd_mutex_guard.cpp $(SRC_DIR)/sd_mutex_guard.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_sd_mutex_guard.cpp

# --- email_flash_rpc: PSRAM-stack flash RPC state machine (single-slot pub/sub) ---
test_email_flash_rpc$(BIN_EXT): test_email_flash_rpc.cpp $(SRC_DIR)/email_flash_rpc_core.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_email_flash_rpc.cpp

# --- sensor_rtc_tail: pure newest-K mirror math over the wrapped ring ---
test_sensor_rtc_tail$(BIN_EXT): test_sensor_rtc_tail.cpp $(SRC_DIR)/sensor_rtc_tail.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_sensor_rtc_tail.cpp

# --- proximity_csv_restore: compiles the REAL production header — validates the
#     absolute-row CSV parsing used by the power-cut SD restore point ---
test_proximity_csv_restore$(BIN_EXT): test_proximity_csv_restore.cpp $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h $(SRC_DIR)/sensors/proximity_manager.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_proximity_csv_restore.cpp

# --- rtc_state_util: pure RTC-RAM runtime-state math (continuous uptime +
#     FTP schedule phase anchor) ---
test_rtc_state_util$(BIN_EXT): test_rtc_state_util.cpp $(SRC_DIR)/rtc_state_util.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_rtc_state_util.cpp
test_reboot_anchor_logic$(BIN_EXT): test_reboot_anchor_logic.cpp $(SRC_DIR)/reboot_anchor_logic.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_reboot_anchor_logic.cpp
test_nvs_write_guard$(BIN_EXT): test_nvs_write_guard.cpp $(SRC_DIR)/nvs_write_guard.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_nvs_write_guard.cpp
# --- email_day_dedupe: pure duplicate-send guard for the day-email funnel ---
test_email_day_dedupe$(BIN_EXT): test_email_day_dedupe.cpp $(SRC_DIR)/email_day_dedupe.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_email_day_dedupe.cpp
# --- ipg_laser_csv: standard day row for the IPG channel (UID368) ---
test_ipg_laser_csv$(BIN_EXT): test_ipg_laser_csv.cpp $(SRC_DIR)/ipg_laser_csv.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ipg_laser_csv.cpp
# --- rs232_capture_policy: one .csv per port (T52 follow-up) ---
test_rs232_capture_policy$(BIN_EXT): test_rs232_capture_policy.cpp $(SRC_DIR)/rs232_capture_policy.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_rs232_capture_policy.cpp
# --- storage_paths: SD path <-> /data mirror rule (T52/UID368) ---
test_storage_paths$(BIN_EXT): test_storage_paths.cpp $(SRC_DIR)/storage_paths.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_storage_paths.cpp
# --- email_day_sources: one day-folder -> LittleFS roots resolver (T52) ---
test_email_day_sources$(BIN_EXT): test_email_day_sources.cpp $(SRC_DIR)/email_day_sources.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_email_day_sources.cpp
# --- email_recipients: pure recipient normalization (dedupe/trim, one envelope) ---
test_email_recipients$(BIN_EXT): test_email_recipients.cpp $(SRC_DIR)/email_recipients.h $(STUBS_DIR)/Arduino.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_email_recipients.cpp
# --- email_event_fields: pure EMAIL_PIPELINE details formatter (err=...) ---
test_email_event_fields$(BIN_EXT): test_email_event_fields.cpp $(SRC_DIR)/email_event_fields.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_email_event_fields.cpp
# --- ftp_status_store: persisted last-sends state (FTP page, survives reboot) ---
test_ftp_status_store$(BIN_EXT): test_ftp_status_store.cpp $(SRC_DIR)/ftp_status_store.h $(STUBS_DIR)/Arduino.h $(STUBS_DIR)/ArduinoJson.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ftp_status_store.cpp
# --- cmd_reply_nonjson: shared reply reader + both senders (MON-4) ---
test_cmd_reply_nonjson$(BIN_EXT): test_cmd_reply_nonjson.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_cmd_reply_nonjson.cpp

# --- serial_monitor_render: incremental rows + adaptive poll (MON-3) ---
test_serial_monitor_render$(BIN_EXT): test_serial_monitor_render.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_serial_monitor_render.cpp

# --- serial_monitor_window: /api/serial-monitor until/since window math ---
test_serial_monitor_window$(BIN_EXT): test_serial_monitor_window.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_serial_monitor_window.cpp

# --- monitor_session_dead_state: MON-2 removal contract ---
test_monitor_session_dead_state$(BIN_EXT): test_monitor_session_dead_state.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_monitor_session_dead_state.cpp

# --- recipient_email_cap: real ConfigManager truncates emails to 256 (RECIP-8) ---
test_recipient_email_cap$(BIN_EXT): test_recipient_email_cap.cpp $(CONFIGMGR_OBJ) $(NVSSTORE_OBJ) $(CM_HARNESS_OBJ) $(CONFIGVALIDATOR_AJ_OBJ)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(REAL_INCLUDES) $(REAL_AJ_FLAGS) $(REAL_CM_FLAGS) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_recipient_email_cap.cpp $(CONFIGMGR_OBJ) $(NVSSTORE_OBJ) $(CM_HARNESS_OBJ) $(CONFIGVALIDATOR_AJ_OBJ)

# --- commands_save_all: aggregate Save All on both command pages (CMD-4) ---
test_commands_save_all$(BIN_EXT): test_commands_save_all.cpp $(SRC_DIR)/webpages/assets/page_commands_asset.cpp $(SRC_DIR)/webpages/assets/page_commands_datetime_asset.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_commands_save_all.cpp

# --- api_boundaries: request limits, transport parity and language headers ---
test_api_boundaries$(BIN_EXT): test_api_boundaries.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_api_boundaries.cpp

# --- api_surface_contract: page<->API payload/route parity (LPT-1/STR-1/GS-1/DO-1/HX-2) ---
test_api_surface_contract$(BIN_EXT): test_api_surface_contract.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_api_surface_contract.cpp

# --- modbus_reg_types: type/byte-order mapping for the Modbus editor (MODBUS-1) ---
test_modbus_reg_types$(BIN_EXT): test_modbus_reg_types.cpp $(SRC_DIR)/modbus_reg_types.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_modbus_reg_types.cpp

# --- modbus_block: contiguous-read grouping for the master poll loop ---
test_modbus_block$(BIN_EXT): test_modbus_block.cpp $(SRC_DIR)/modbus_block.h $(SRC_DIR)/modbus_core.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_modbus_block.cpp

# --- modbus_rx_line: RX-buffer line for alerts/recipients (all OK regs) ---
test_modbus_rx_line$(BIN_EXT): test_modbus_rx_line.cpp $(SRC_DIR)/modbus_rx_line.h $(SRC_DIR)/modbus_core.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_modbus_rx_line.cpp

test_tdk_lambda_parser$(BIN_EXT): test_tdk_lambda_parser.cpp $(SRC_DIR)/tdk_lambda_scpi.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_tdk_lambda_parser.cpp

test_screen_cards$(BIN_EXT): test_screen_cards.cpp $(SRC_DIR)/screen/screen_card_logic.h $(SRC_DIR)/screen/screen_cards.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_screen_cards.cpp

# --- tdk_csv_name: the FTP/EMAILDAY file predicate (real header) -------------
test_tdk_csv_name$(BIN_EXT): test_tdk_csv_name.cpp $(SRC_DIR)/ftp_client.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_tdk_csv_name.cpp

# --- tdk_lambda_page: the /tdk-lambda page asset markup contract ------------
test_tdk_lambda_page$(BIN_EXT): test_tdk_lambda_page.cpp $(SRC_DIR)/webpages/assets/page_tdk_lambda_asset.h $(SRC_DIR)/webpages/assets/page_tdk_lambda_asset.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_tdk_lambda_page.cpp $(SRC_DIR)/webpages/assets/page_tdk_lambda_asset.cpp

# --- modbus_weekly: day CSV -> weekly row (parse, min/max, delta, ISO week) ---
test_modbus_weekly$(BIN_EXT): test_modbus_weekly.cpp $(SRC_DIR)/modbus_weekly.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_modbus_weekly.cpp

# --- s7_client: production source, feature enabled (our own S7comm codec) ---
test_s7_client$(BIN_EXT): test_s7_client.cpp $(SRC_DIR)/s7_client.cpp $(SRC_DIR)/s7_client.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DENABLE_S7_CLIENT=1 -o $@ test_s7_client.cpp

test_omron_client$(BIN_EXT): test_omron_client.cpp $(SRC_DIR)/omron_client.cpp $(SRC_DIR)/omron_client.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DENABLE_OMRON_CLIENT=1 -o $@ test_omron_client.cpp

# --- weekly_rollup: TDK/Amada/IPG day CSV -> weekly row + email body ---------
test_weekly_rollup$(BIN_EXT): test_weekly_rollup.cpp $(SRC_DIR)/weekly_rollup.h $(SRC_DIR)/tdk_weekly.h $(SRC_DIR)/tdk_lambda_scpi.h $(SRC_DIR)/amada_weekly.h $(SRC_DIR)/ipg_weekly.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_weekly_rollup.cpp

# --- tdk_endurance: run name + daily average row --------------------------
test_tdk_endurance$(BIN_EXT): test_tdk_endurance.cpp $(SRC_DIR)/tdk_endurance.h $(SRC_DIR)/tdk_weekly.h $(SRC_DIR)/tdk_lambda_scpi.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_tdk_endurance.cpp

# --- modbus_page_contract: TCP editor field ids the JS reads back ---
test_modbus_page_contract$(BIN_EXT): test_modbus_page_contract.cpp $(SRC_DIR)/webpages/assets/page_modbus_asset.h $(SRC_DIR)/webpages/assets/page_modbus_asset.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_modbus_page_contract.cpp $(SRC_DIR)/webpages/assets/page_modbus_asset.cpp

# --- commands_param_interval: strict interval parsing for the commands API (CMD-6) ---
test_commands_param_interval$(BIN_EXT): test_commands_param_interval.cpp $(SRC_DIR)/commands_params.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_commands_param_interval.cpp

# --- daily_reboot_single_source: one persistence path for daily reboots (CMD-5) ---
test_daily_reboot_single_source$(BIN_EXT): test_daily_reboot_single_source.cpp $(SRC_DIR)/daily_reboot_slots.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_daily_reboot_single_source.cpp

# --- camera_p4_timing_single_source: the 1080p ISP timing has one source (CAM-88) ---
test_camera_p4_timing_single_source$(BIN_EXT): test_camera_p4_timing_single_source.cpp $(SRC_DIR)/camera_resolution.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_camera_p4_timing_single_source.cpp

# --- sched_dt_slots: 16 date/time slots are one shared contract (CMD-2) ---
test_sched_dt_slots$(BIN_EXT): test_sched_dt_slots.cpp $(SRC_DIR)/sched_dt_limits.h $(SRC_DIR)/config_utils.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_sched_dt_slots.cpp

# --- recipient_slot_json: shared slot shape incl. active (RECIP-6) ---
test_recipient_slot_json$(BIN_EXT): test_recipient_slot_json.cpp $(SRC_DIR)/recipient_slot_json.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_recipient_slot_json.cpp

# --- recipients_freq: freq 0 = always round-trips (RECIP-5) ---
test_recipients_freq$(BIN_EXT): test_recipients_freq.cpp $(SRC_DIR)/webpages/assets/page_recipients_asset.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_recipients_freq.cpp

# --- recipients_save_all: aggregate Save All feedback (RECIP-4) ---
test_recipients_save_all$(BIN_EXT): test_recipients_save_all.cpp $(SRC_DIR)/webpages/assets/page_recipients_asset.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_recipients_save_all.cpp

# --- recipients_dont_copy: sender-copy save feedback (RECIP-3) ---
test_recipients_dont_copy$(BIN_EXT): test_recipients_dont_copy.cpp $(SRC_DIR)/webpages/assets/page_recipients_asset.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_recipients_dont_copy.cpp

# --- access_limits: page controls match the API range table (ACC-5) ---
test_access_limits$(BIN_EXT): test_access_limits.cpp $(SRC_DIR)/access_limits.h $(SRC_DIR)/webpages/assets/page_access_asset.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_access_limits.cpp

# --- access_page_gate: ENABLE_PAGE_ACCESS guards the /access page (ACC-4) ---
test_access_page_gate$(BIN_EXT): test_access_page_gate.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_access_page_gate.cpp

# --- password_field_input: empty password = keep current (ACC-3) ---
test_password_field_input$(BIN_EXT): test_password_field_input.cpp $(SRC_DIR)/password_field_input.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_password_field_input.cpp

# --- lang_gzip_tx: /api/lang gzip truncation accounting (SD-11) ---
test_lang_gzip_tx$(BIN_EXT): test_lang_gzip_tx.cpp $(SRC_DIR)/lang_gzip_tx.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_lang_gzip_tx.cpp

# --- config_int_field: strict numeric POST validation (ACC-2) ---
test_config_int_field$(BIN_EXT): test_config_int_field.cpp $(SRC_DIR)/config_int_field.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_config_int_field.cpp

# --- net_sniffer: pure capture ring/filter/hook contract (T6 Fase 1) ---
test_net_sniffer$(BIN_EXT): test_net_sniffer.cpp $(SRC_DIR)/net_sniffer_capture.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_net_sniffer.cpp

# --- net_sniffer_contract: no send sockets, read-only hook and GET-only routes (Phase 6) ---
test_net_sniffer_contract$(BIN_EXT): test_net_sniffer_contract.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_net_sniffer_contract.cpp

# --- rs232_chart_serve: RS232 file+ring union serve pieces (SD-9) ---
test_rs232_chart_serve$(BIN_EXT): test_rs232_chart_serve.cpp $(SRC_DIR)/rs232_chart_serve.h $(SRC_DIR)/chart_ring_serve.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_rs232_chart_serve.cpp

# --- chart_ring_serve: pure PSRAM-first serve math shared by all .chart endpoints ---
test_chart_ring_serve$(BIN_EXT): test_chart_ring_serve.cpp $(SRC_DIR)/chart_ring_serve.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_chart_ring_serve.cpp


# --- ir: Node32-IR NEC encode/decode + raw timing helpers (MIT, header-only) ---
test_ir$(BIN_EXT): test_ir.cpp $(SRC_DIR)/ir_tx.h $(SRC_DIR)/ir_rx.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ir.cpp

# --- ir_ac: AC profiles + learning + config JSON (MIT) ---
test_ir_ac$(BIN_EXT): test_ir_ac.cpp $(SRC_DIR)/ir_ac_profiles.h $(SRC_DIR)/ir_ac_profiles.cpp $(SRC_DIR)/ir_learning.h $(SRC_DIR)/ir_learning.cpp $(SRC_DIR)/ir_config.h $(SRC_DIR)/ir_config.cpp $(SRC_DIR)/ir_schedule.h $(SRC_DIR)/ir_schedule.cpp $(SRC_DIR)/ir_control.h $(SRC_DIR)/ir_control.cpp $(SRC_DIR)/ir_tx.h $(SRC_DIR)/ir_rx.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ir_ac.cpp $(SRC_DIR)/ir_ac_profiles.cpp $(SRC_DIR)/ir_learning.cpp $(SRC_DIR)/ir_config.cpp $(SRC_DIR)/ir_schedule.cpp $(SRC_DIR)/ir_control.cpp

# --- ir_routes_contract: static contract for IR page/routes/handlers ---
test_ir_routes_contract$(BIN_EXT): test_ir_routes_contract.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_ir_routes_contract.cpp

# --- ir_schedule: calendar/holidays/DST/nextTransition (MIT) + config round-trip ---
test_ir_schedule$(BIN_EXT): test_ir_schedule.cpp $(SRC_DIR)/ir_schedule.h $(SRC_DIR)/ir_schedule.cpp $(SRC_DIR)/ir_ac_profiles.h $(SRC_DIR)/ir_config.h $(SRC_DIR)/ir_config.cpp $(SRC_DIR)/ir_learning.h $(SRC_DIR)/ir_learning.cpp $(SRC_DIR)/ir_control.h $(SRC_DIR)/ir_control.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ir_schedule.cpp $(SRC_DIR)/ir_schedule.cpp $(SRC_DIR)/ir_ac_profiles.cpp $(SRC_DIR)/ir_config.cpp $(SRC_DIR)/ir_learning.cpp $(SRC_DIR)/ir_control.cpp

# --- ir_control: deterministic thermostat/controller decisions (MIT) ---
test_ir_control$(BIN_EXT): test_ir_control.cpp $(SRC_DIR)/ir_control.h $(SRC_DIR)/ir_control.cpp $(SRC_DIR)/ir_ac_profiles.h $(SRC_DIR)/ir_ac_profiles.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ir_control.cpp $(SRC_DIR)/ir_control.cpp $(SRC_DIR)/ir_ac_profiles.cpp

# --- weather_station: pure weather math/helpers (MIT) ---
test_weather_station$(BIN_EXT): test_weather_station.cpp $(SRC_DIR)/weather_station.h $(SRC_DIR)/weather_station.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_weather_station.cpp $(SRC_DIR)/weather_station.cpp

# --- weather_routes_contract: static contract for weather routes/handler ---
test_weather_routes_contract$(BIN_EXT): test_weather_routes_contract.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -DSRC_DIR_PATH='"$(abspath $(SRC_DIR))"' -o $@ test_weather_routes_contract.cpp


# --- ir_log: IR day CSV formatting and EMAILDAY aggregation (MIT) ---
test_ir_log$(BIN_EXT): test_ir_log.cpp $(SRC_DIR)/ir_log.h $(SRC_DIR)/ir_log.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ir_log.cpp $(SRC_DIR)/ir_log.cpp


# --- ir_runner: schedule-to-send decisions (MIT) ---
test_ir_runner$(BIN_EXT): test_ir_runner.cpp $(SRC_DIR)/ir_runner.h $(SRC_DIR)/ir_runner.cpp $(SRC_DIR)/ir_schedule.h $(SRC_DIR)/ir_schedule.cpp $(SRC_DIR)/ir_ac_profiles.h $(SRC_DIR)/ir_ac_profiles.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ir_runner.cpp $(SRC_DIR)/ir_runner.cpp $(SRC_DIR)/ir_schedule.cpp $(SRC_DIR)/ir_ac_profiles.cpp


# --- ir_adaptive: adaptive-start rate learning (MIT) ---
test_ir_adaptive$(BIN_EXT): test_ir_adaptive.cpp $(SRC_DIR)/ir_adaptive.h $(SRC_DIR)/ir_adaptive.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ir_adaptive.cpp $(SRC_DIR)/ir_adaptive.cpp


# --- ir_smartir: SmartIR JSON / Broadlink Base64 import (MIT) ---
test_ir_smartir$(BIN_EXT): test_ir_smartir.cpp $(SRC_DIR)/ir_smartir.h $(SRC_DIR)/ir_smartir.cpp
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_ir_smartir.cpp $(SRC_DIR)/ir_smartir.cpp

# --- wifi_hybrid_logic: pure hybrid WiFi state names + retry source selection ---
test_wifi_hybrid_logic$(BIN_EXT): test_wifi_hybrid_logic.cpp $(SRC_DIR)/network_hybrid_logic.h
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $(INCLUDES) -o $@ test_wifi_hybrid_logic.cpp
