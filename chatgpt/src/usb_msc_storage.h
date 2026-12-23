#pragma once
// usb_msc_storage.h — USB pen (Mass Storage) as an extra day-file sink.
//
// Compiled only when ENABLE_USB_MSC_STORAGE==1 (default 0), so when no pack
// enables it the firmware carries zero code and zero RAM for it.
//
// Sink order for data files: USB pen (mounted) → SD card → LittleFS mirror.
// One sink at a time, same rule as the rest of the firmware.
//
// Targets: ESP32-S3 and ESP32-P4 (both have the USB-OTG host controller).
// On the S3 the pen uses the single OTG port, so CDC/GRBL on that port cannot
// run at the same time.
//
// It reuses the TinyUSB host stack (requires ENABLE_USB_HOST=1) and the host
// MSC class already compiled into arduino-esp32 (CFG_TUH_MSC=1). Enabling it on
// a pack is the only change needed; the first flag-on build must be validated on
// the bench (see PAGES/BACKLOG.md USB-1).

#include <Arduino.h>
#include "feature_flags.h"

namespace fs { class FS; }

#if ENABLE_USB_MSC_STORAGE==1

// Kept for symmetry with other storage backends: the TinyUSB host task is
// started by usb_host_manager, so this only reports that the backend exists.
bool usbMscBegin();

// True while a pen is mounted at usbMscMountPoint().
bool usbMscReady();

// Mount point of a mounted pen ("/usb"), nullptr when not ready.
const char* usbMscMountPoint();

// Append len bytes to <mount>/<relPath>, creating parent folders. Flushes and
// closes the file on return so yanking the pen after the call is safe.
// The buffer may live in PSRAM; it is streamed directly with fwrite.
bool usbMscAppendFile(const char* relPath, const char* data, size_t len);
// Size of an existing file under the USB mount (0 if missing/unmounted).
uint32_t usbMscFileSize(const char* relPath);

// No-op: the TinyUSB host task pumps the driver.
void usbMscPoll();

// Runtime support toggle: false unmounts the pen, releases MSC and stops the
// USB host (frees internal heap); true restarts the host and mounts on hot-plug.
void usbMscSetEnabled(bool enabled);
bool usbMscIsEnabled();
// Safely flush/unmount the mounted pen and release its interfaces (host stays up).
bool usbMscSafeEject();

// VFS filesystem view for the /files explorer (nullptr when not mounted).
fs::FS* usbMscFileSystem();

// Serialize direct reads/listings with CSV appends on the mounted pen.
// Returns true when the filesystem mutex was acquired; always pair with Unlock.
bool usbMscLock(uint32_t timeoutMs);
void usbMscUnlock();

// Total/free bytes of the mounted FAT32 pen (false when not mounted).
bool usbMscSpace(uint64_t& totalBytes, uint64_t& freeBytes);

#else

static inline bool usbMscBegin() { return false; }
static inline bool usbMscReady() { return false; }
static inline const char* usbMscMountPoint() { return nullptr; }
static inline bool usbMscAppendFile(const char*, const char*, size_t) { return false; }
static inline uint32_t usbMscFileSize(const char*) { return 0; }
static inline void usbMscPoll() {}
static inline void usbMscSetEnabled(bool) {}
static inline bool usbMscIsEnabled() { return false; }
static inline bool usbMscSafeEject() { return false; }
static inline fs::FS* usbMscFileSystem() { return nullptr; }
static inline bool usbMscLock(uint32_t) { return false; }
static inline void usbMscUnlock() {}
static inline bool usbMscSpace(uint64_t&, uint64_t&) { return false; }

#endif
