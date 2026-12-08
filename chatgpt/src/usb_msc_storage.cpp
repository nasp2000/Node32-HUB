// usb_msc_storage.cpp — USB pen (TinyUSB MSC host + FATFS) as a day-file sink.
//
// Compiled only with ENABLE_USB_MSC_STORAGE==1 (default 0). It piggybacks on the
// existing TinyUSB host task (ENABLE_USB_HOST), so it adds no second host stack:
//   * `tuh_msc_mount_cb` / `tuh_msc_umount_cb` are called by TinyUSB on hot-plug;
//   * the pen is exposed through FATFS at `/usb` with a custom diskio driver;
//   * it adds no task of its own: zero extra stack, only the USB DMA stays internal.
//
// Sink order used by the writers: USB pen (mounted) → SD card → LittleFS.
//
// NOTE: this file is not compiled by any pack today (flag 0). The first build
// that enables it must be validated on the bench (mount/unmount, append, yank).

#include "usb_msc_storage.h"

#include "feature_flags.h"
#if ENABLE_USB_MSC_STORAGE==1

#if ENABLE_USB_HOST!=1
#error "ENABLE_USB_MSC_STORAGE requires ENABLE_USB_HOST=1 (it reuses the TinyUSB host task)"
#endif

#include "tusb.h"
#include "ff.h"
#include "diskio.h"
#include "esp_vfs_fat.h"
#include "diskio_impl.h"   // ff_diskio_register (FATFS private API used by IDF)

#if !defined(CFG_TUH_MSC) || CFG_TUH_MSC==0
#error "This TinyUSB build has no host MSC class (CFG_TUH_MSC=0)"
#endif

#include <sys/stat.h>
#include <cerrno>

#define USB_MSC_MOUNT      "/usb"
#define USB_MSC_MAX_FILES  2
#define USB_MSC_TIMEOUT_MS 2000

static volatile uint8_t s_devAddr = 0xFF;
static volatile bool    s_mounted = false;
static FATFS*           s_fs = nullptr;
static bool             s_diskio = false;

// ---- FATFS diskio over TinyUSB MSC -----------------------------------------
static DSTATUS _msc_status(BYTE /*pdrv*/) {
    return s_mounted ? 0 : (STA_NOINIT | STA_NODISK);
}

static DSTATUS _msc_init(BYTE /*pdrv*/) {
    return _msc_status(0);
}

static DRESULT _msc_read(BYTE /*pdrv*/, BYTE* buff, DWORD sector, UINT count) {
    if (!s_mounted || s_devAddr == 0xFF) return RES_NOTRDY;
    return tuh_msc_read10(s_devAddr, 0, buff, sector, (uint16_t)count, USB_MSC_TIMEOUT_MS)
               ? RES_OK : RES_ERROR;
}

static DRESULT _msc_write(BYTE /*pdrv*/, const BYTE* buff, DWORD sector, UINT count) {
    if (!s_mounted || s_devAddr == 0xFF) return RES_NOTRDY;
    return tuh_msc_write10(s_devAddr, 0, buff, sector, (uint16_t)count, USB_MSC_TIMEOUT_MS)
               ? RES_OK : RES_ERROR;
}

static DRESULT _msc_ioctl(BYTE /*pdrv*/, BYTE cmd, void* buff) {
    switch (cmd) {
        case CTRL_SYNC: return RES_OK;
        case GET_SECTOR_COUNT:
            if (!s_mounted) return RES_NOTRDY;
            *(DWORD*)buff = tuh_msc_get_block_count(s_devAddr, 0);
            return RES_OK;
        case GET_SECTOR_SIZE:
            if (!s_mounted) return RES_NOTRDY;
            *(WORD*)buff = (WORD)tuh_msc_get_block_size(s_devAddr, 0);
            return RES_OK;
        case GET_BLOCK_SIZE:
            *(DWORD*)buff = 1;
            return RES_OK;
        default: return RES_PARERR;
    }
}

static ff_diskio_impl_t s_impl = {
    .init = _msc_init, .status = _msc_status,
    .read = _msc_read, .write = _msc_write, .ioctl = _msc_ioctl,
};

static bool _mount() {
    if (!s_mounted) return false;
    if (!s_diskio) {
        // Physical drive 1: SD_MMC owns drive 0 in this firmware.
        ff_diskio_register(1, &s_impl);
        s_diskio = true;
    }
    if (!s_fs) {
        if (esp_vfs_fat_register(USB_MSC_MOUNT, "", USB_MSC_MAX_FILES, &s_fs) != ESP_OK || !s_fs) {
            s_fs = nullptr;
            return false;
        }
    }
    if (f_mount(s_fs, USB_MSC_MOUNT, 1) != FR_OK) return false;
    return true;
}

static void _unmount() {
    if (s_fs) f_mount(nullptr, USB_MSC_MOUNT, 0);   // flush + release
    sendVirtualMessage(F("USB pen removed"), INFO);
}

// ---- TinyUSB callbacks (called by the host task in usb_host_manager) -------
extern "C" void tuh_msc_mount_cb(uint8_t dev_addr) {
    s_devAddr = dev_addr;
    s_mounted = true;
    const bool ok = _mount();
    sendVirtualMessage(ok ? F("USB pen mounted at /usb") : F("USB pen detected but mount failed"), ok ? INFO : WARN);
}

extern "C" void tuh_msc_umount_cb(uint8_t dev_addr) {
    if (dev_addr != s_devAddr) return;
    _unmount();
    s_mounted = false;
    s_devAddr = 0xFF;
}

// ---- Public API ------------------------------------------------------------
bool usbMscBegin() {
    // The TinyUSB host task is started by usb_host_manager (ENABLE_USB_HOST).
    // Nothing to start here; mount happens on the next hot-plug callback.
    return true;
}

bool usbMscReady() { return s_mounted && s_fs != nullptr; }

const char* usbMscMountPoint() { return USB_MSC_MOUNT; }

bool usbMscAppendFile(const char* relPath, const String& data) {
    if (!usbMscReady() || !relPath || !relPath[0]) return false;
    char full[160];
    snprintf(full, sizeof(full), "%s/%s", USB_MSC_MOUNT, relPath[0] == '/' ? relPath + 1 : relPath);

    // Create parent folders (one level per call, same as the LittleFS writer).
    for (char* p = full + 1; *p; ++p) {
        if (*p != '/') continue;
        *p = '\0';
        mkdir(full, 0777);
        *p = '/';
    }
    FILE* f = fopen(full, "a");
    if (!f) return false;
    const size_t n = data.length();
    const bool ok = (n == 0) || (fwrite(data.c_str(), 1, n, f) == n);
    fflush(f);      // make the append durable before we close (safe to yank)
    fclose(f);      // closes the file, keeps the volume mounted
    return ok;
}

void usbMscPoll() {}   // the TinyUSB host task already pumps tuh_task()

#endif // ENABLE_USB_MSC_STORAGE==1
