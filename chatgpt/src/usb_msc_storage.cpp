// usb_msc_storage.cpp — USB pen (Mass Storage) as a day-file sink.
//
// Compiled only when ENABLE_USB_MSC_STORAGE==1 (default 0), so when no pack
// enables it the firmware carries zero code and zero RAM for it.
//
// Two host backends:
//  * Native IDF usb_host (ESP32-P4, USB_HOST_NATIVE_AVAILABLE==1): the pen shares the
//    host stack usb_host_manager already runs (CH334 hub, HS). usb_host_manager calls
//    usbMscNativeAttach()/usbMscNativeDetach() on connect/disconnect; this file owns
//    the BOT/SCSI transport (CBW/CSW, INQUIRY, READ CAPACITY, READ/WRITE(10),
//    SYNCHRONIZE CACHE) and registers the FATFS diskio on drive 1.
//  * TinyUSB host (S3 etc.): tuh_msc_* callbacks, as before.
//
// Heap: FATFS work area + file buffers live in PSRAM (CONFIG_FATFS_ALLOC_PREFER_EXTRAM,
// LFN heap); only two 512-byte DMA bounce transfers stay in internal RAM (~1.2 KB).
//
// Sink order for data files: USB pen (mounted) → SD card → LittleFS mirror.
// One sink at a time, same rule as the rest of the firmware.

#include "usb_msc_storage.h"

#include "feature_flags.h"
#if ENABLE_USB_MSC_STORAGE==1

#include <FS.h>
#if __has_include(<vfs_api.h>)
#include <vfs_api.h>
#endif

#if ENABLE_USB_HOST!=1
#error "ENABLE_USB_MSC_STORAGE requires ENABLE_USB_HOST=1"
#endif

#include "usb_host_manager.h"
#include "commands.h"
#include "ConfigManager.h"
#include "ff.h"
#include "diskio.h"
#include "esp_vfs_fat.h"
#include "diskio_impl.h"   // ff_diskio_register (FATFS private API used by IDF)

#include <sys/stat.h>
#include <cerrno>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#define USB_MSC_MOUNT      "/usb"
#define USB_MSC_MAX_FILES  2
#define USB_MSC_TIMEOUT_MS 2000
#define USB_MSC_SECTOR     512

static volatile bool    s_mounted = false;
static volatile bool    s_firstWriteLogged = false;
static SemaphoreHandle_t s_fsMutex = nullptr;
static FATFS*           s_fs = nullptr;
static bool             s_diskio = false;
static bool mscReadSector(uint32_t lba, uint8_t* dst);

// Forward declarations of the diskio callbacks (each backend implements them).
static DSTATUS _msc_status(BYTE pdrv);
static DSTATUS _msc_init(BYTE pdrv);
static DRESULT _msc_read(BYTE pdrv, BYTE* buff, DWORD sector, UINT count);
static DRESULT _msc_write(BYTE pdrv, const BYTE* buff, DWORD sector, UINT count);
static DRESULT _msc_ioctl(BYTE pdrv, BYTE cmd, void* buff);

static ff_diskio_impl_t s_impl = {
    .init = _msc_init, .status = _msc_status,
    .read = _msc_read, .write = _msc_write, .ioctl = _msc_ioctl,
};

static void mscLogHeap(const char* what);

static bool _mount() {
    if (!s_mounted) return false;
    if (!s_fsMutex) s_fsMutex = xSemaphoreCreateMutex();
    if (!s_diskio) {
        // Physical drive 1: SD_MMC owns drive 0 in this firmware.
        ff_diskio_register(1, &s_impl);
        s_diskio = true;
    }
    if (!s_fs) {
        esp_vfs_fat_conf_t conf = {};
        conf.base_path = USB_MSC_MOUNT;
        conf.fat_drive = "1:";   // logical drive 1 = physical pdrv 1 (SD_MMC owns 0)
        conf.max_files = USB_MSC_MAX_FILES;
        esp_err_t regErr = esp_vfs_fat_register_cfg(&conf, &s_fs);
        if (regErr != ESP_OK || !s_fs) {
            sendVirtualMessage(String(F("USB pen: VFS register failed: ")) + esp_err_to_name(regErr), WARN);
            s_fs = nullptr;
            return false;
        }
    }
    FRESULT fr = f_mount(s_fs, "1:", 1);
    if (fr != FR_OK) {
        const bool rawOk = mscReadSector(0, s_fs->win);
        uint8_t* w = s_fs->win;
        char hx[220];
        int pos = 0;
        for (int i = 0; i < 96 && pos < (int)sizeof(hx) - 4; i++) pos += snprintf(hx + pos, sizeof(hx) - pos, "%02X", w[i]);
        hx[pos] = 0;
        sendVirtualMessage(String(F("USB pen: f_mount failed FR=")) + String((int)fr) +
                           F(" raw=") + String(rawOk ? 1 : 0) + F(" sec0=") + String(hx), WARN);
        pos = 0;
        for (int i = 0x1BE; i < 0x1FE && pos < (int)sizeof(hx) - 4; i++) pos += snprintf(hx + pos, sizeof(hx) - pos, "%02X", w[i]);
        hx[pos] = 0;
        sendVirtualMessage(String(F("USB pen: sector0 pt=")) + String(hx), WARN);
        return false;
    }
    return true;
}

static void _unmount() {
    // Wait for an in-flight append/stat from another task before releasing the volume.
    const bool locked = s_fsMutex && (xSemaphoreTake(s_fsMutex, pdMS_TO_TICKS(2000)) == pdTRUE);
    if (s_fs) f_mount(nullptr, "1:", 0);   // flush + release
    if (locked) xSemaphoreGive(s_fsMutex);
}

#if USB_HOST_NATIVE_AVAILABLE == 1

// ---- Native IDF usb_host backend: BOT + SCSI over the bulk pair ----------------
// IMPORTANT: the manager reports NEW_DEV from inside usb_host_client_handle_events()
// (the "usb_client" task). Device-transfer callbacks are delivered by that same call,
// so blocking for a transfer inside the event callback deadlocks. The hook therefore
// only queues the job; a small worker task (PSRAM stack) claims the interface, runs
// the SCSI handshake and mounts FATFS, while the client task keeps pumping events.
#include <usb/usb_host.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_heap_caps.h>

static usb_device_handle_t s_dev = nullptr;
static usb_host_client_handle_t s_client = nullptr;
static uint8_t  s_iface = 0;
static uint8_t  s_ep_in = 0;
static uint8_t  s_ep_out = 0;
static bool     s_claimed = false;
static uint32_t s_blocks = 0;
static uint32_t s_part_lba = 0;
static uint32_t s_part_sectors = 0;
static uint32_t s_tag = 1;
static usb_transfer_t*   s_xin = nullptr;
static usb_transfer_t*   s_xout = nullptr;
static SemaphoreHandle_t s_xsem = nullptr;
static volatile usb_transfer_status_t s_xstatus = USB_TRANSFER_STATUS_COMPLETED;

struct NativeAttachReq {
    void*   dev_hdl;
    void*   client_hdl;
    uint8_t dev_addr, iface_num, iface_alt, in_ep, out_ep;
};
static NativeAttachReq s_req;
static volatile bool s_req_pending = false;
static volatile bool s_req_detach = false;
static void* s_detach_hdl = nullptr;
static volatile bool s_req_eject = false;
static volatile bool s_ejectOk = false;
static SemaphoreHandle_t s_ejectDone = nullptr;
static SemaphoreHandle_t s_evt = nullptr;
static SemaphoreHandle_t s_busy = nullptr;
static TaskHandle_t s_worker = nullptr;
static StaticTask_t s_worker_tcb;
static volatile bool s_enabled = true;
static volatile bool s_readWarned = false;

struct __attribute__((packed)) BotCbw {
    uint32_t sig;      // 0x43425355
    uint32_t tag;
    uint32_t len;      // expected data-transfer length
    uint8_t  flags;    // 0x80 = device -> host
    uint8_t  lun;
    uint8_t  cdb_len;
    uint8_t  cdb[16];
};
struct __attribute__((packed)) BotCsw {
    uint32_t sig;      // 0x53425355
    uint32_t tag;
    uint32_t residue;
    uint8_t  status;   // 0 = passed
};

static void mscXferCb(usb_transfer_t* t) {
    if (!t) return;
    s_xstatus = t->status;
    if (s_xsem) xSemaphoreGive(s_xsem);
}

// One bulk transfer on the direction implied by ep. tx copies into the DMA bounce
// buffer before submit; rx copies out after completion. Buffers <= USB_MSC_SECTOR.
static bool mscBulk(uint8_t ep, const void* tx, void* rx, uint32_t len) {
    if (!s_dev || !s_xsem || len == 0 || len > USB_MSC_SECTOR) return false;
    usb_transfer_t* x = (ep & 0x80u) ? s_xin : s_xout;
    if (!x || !x->data_buffer) return false;
    if (tx) memcpy(x->data_buffer, tx, len);
    (void)xSemaphoreTake(s_xsem, 0);
    x->device_handle = s_dev;
    x->bEndpointAddress = ep;
    // The IDF DWC2 host rejects IN transfers whose num_bytes is not a multiple of the
    // endpoint MPS. Round IN lengths up to the 512-byte buffer (a multiple of 512/64/32
    // packet sizes); the short packet ends the transfer and actual_num_bytes is exact.
    x->num_bytes = (ep & 0x80u) ? (int)USB_MSC_SECTOR : (int)len;
    x->timeout_ms = USB_MSC_TIMEOUT_MS;
    x->callback = mscXferCb;
    x->context = nullptr;
    if (usb_host_transfer_submit(x) != ESP_OK) return false;
    if (xSemaphoreTake(s_xsem, pdMS_TO_TICKS(USB_MSC_TIMEOUT_MS + 500)) != pdTRUE) return false;
    if (s_xstatus != USB_TRANSFER_STATUS_COMPLETED) return false;
    if (rx) {
        const int got = x->actual_num_bytes;
        if (got < (int)len) return false;   // short read = failed block
        memcpy(rx, x->data_buffer, len);
    }
    return true;
}

// Bulk-Only Transport command: CBW -> optional data -> CSW.
static bool mscBot(const uint8_t* cdb, uint8_t cdb_len, bool in, void* data, uint32_t len) {
    BotCbw cbw;
    memset(&cbw, 0, sizeof(cbw));
    cbw.sig = 0x43425355u;
    cbw.tag = s_tag++;
    cbw.len = len;
    cbw.flags = in ? 0x80u : 0x00u;
    cbw.lun = 0;
    cbw.cdb_len = cdb_len;
    memcpy(cbw.cdb, cdb, cdb_len);
    if (!mscBulk(s_ep_out, &cbw, nullptr, (uint32_t)sizeof(cbw))) return false;
    if (len > 0) {
        if (in) { if (!mscBulk(s_ep_in, nullptr, data, len)) return false; }
        else    { if (!mscBulk(s_ep_out, data, nullptr, len)) return false; }
    }
    BotCsw csw;
    memset(&csw, 0, sizeof(csw));
    if (!mscBulk(s_ep_in, nullptr, &csw, (uint32_t)sizeof(csw))) return false;
    return csw.sig == 0x53425355u && csw.tag == cbw.tag && csw.status == 0;
}

static bool mscTur() {
    const uint8_t cdb[6] = { 0x00, 0, 0, 0, 0, 0 };
    return mscBot(cdb, 6, false, nullptr, 0);
}

static bool mscInquiry(char* vendor, size_t vcap, char* product, size_t pcap) {
    uint8_t buf[36] = {0};
    const uint8_t cdb[6] = { 0x12, 0, 0, 0, (uint8_t)sizeof(buf), 0 };
    if (!mscBot(cdb, 6, true, buf, (uint32_t)sizeof(buf))) return false;
    if (vendor && vcap) {
        size_t n = 8; while (n > 0 && buf[8 + n - 1] == ' ') n--;
        size_t m = n < vcap - 1 ? n : vcap - 1;
        memcpy(vendor, buf + 8, m); vendor[m] = 0;
    }
    if (product && pcap) {
        size_t n = 16; while (n > 0 && buf[16 + n - 1] == ' ') n--;
        size_t m = n < pcap - 1 ? n : pcap - 1;
        memcpy(product, buf + 16, m); product[m] = 0;
    }
    return true;
}

static bool mscReadCapacity(uint32_t* blocks, uint16_t* bytes_per_block) {
    uint8_t buf[8] = {0};
    const uint8_t cdb[10] = { 0x25, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    if (!mscBot(cdb, 10, true, buf, (uint32_t)sizeof(buf))) return false;
    *blocks = ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16) | ((uint32_t)buf[2] << 8) | buf[3];
    if (*blocks != 0xFFFFFFFFu) (*blocks)++;
    // Block length is the full big-endian u32 at bytes 4..7 (512 = 00 00 02 00).
    const uint32_t bl = ((uint32_t)buf[4] << 24) | ((uint32_t)buf[5] << 16) | ((uint32_t)buf[6] << 8) | buf[7];
    *bytes_per_block = (uint16_t)(bl > 0xFFFFu ? 0 : bl);
    return true;
}

static bool mscReadSector(uint32_t lba, uint8_t* dst) {
    const uint8_t cdb[10] = {
        0x28, 0,
        (uint8_t)(lba >> 24), (uint8_t)(lba >> 16), (uint8_t)(lba >> 8), (uint8_t)lba,
        0, 0, 1, 0 };
    return mscBot(cdb, 10, true, dst, USB_MSC_SECTOR);
}

static bool mscWriteSector(uint32_t lba, const uint8_t* src) {
    const uint8_t cdb[10] = {
        0x2A, 0,
        (uint8_t)(lba >> 24), (uint8_t)(lba >> 16), (uint8_t)(lba >> 8), (uint8_t)lba,
        0, 0, 1, 0 };
    return mscBot(cdb, 10, false, (void*)src, USB_MSC_SECTOR);
}

static bool mscSyncCache() {
    const uint8_t cdb[10] = { 0x35, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    return mscBot(cdb, 10, false, nullptr, 0);
}

static void mscNativeRelease(bool closeDevice) {
    if (s_xin)  { (void)usb_host_transfer_free(s_xin);  s_xin = nullptr; }
    if (s_xout) { (void)usb_host_transfer_free(s_xout); s_xout = nullptr; }
    if (s_client && s_dev && s_claimed) (void)usb_host_interface_release(s_client, s_dev, s_iface);
    if (closeDevice && s_client && s_dev) (void)usb_host_device_close(s_client, s_dev);
    s_dev = nullptr;
    s_client = nullptr;
    s_claimed = false;
    s_iface = 0; s_ep_in = 0; s_ep_out = 0; s_blocks = 0; s_part_lba = 0; s_part_sectors = 0;
}

static void mscDoAttach() {
    if (!s_req.dev_hdl || !s_req.client_hdl) return;
    if (s_dev) { mscNativeRelease(true); }
    s_dev = (usb_device_handle_t)s_req.dev_hdl;
    s_client = (usb_host_client_handle_t)s_req.client_hdl;
    s_iface = s_req.iface_num; s_ep_in = s_req.in_ep; s_ep_out = s_req.out_ep;
    s_claimed = false; s_blocks = 0; s_tag = 1;

    if (usb_host_interface_claim(s_client, s_dev, s_iface, s_req.iface_alt) != ESP_OK) {
        sendVirtualMessage(F("USB pen: interface claim failed"), WARN);
        mscNativeRelease(true);
        return;
    }
    s_claimed = true;
    if (!s_xsem) s_xsem = xSemaphoreCreateBinary();
    if (!s_xsem ||
        usb_host_transfer_alloc(USB_MSC_SECTOR, 0, &s_xin) != ESP_OK || !s_xin ||
        usb_host_transfer_alloc(USB_MSC_SECTOR, 0, &s_xout) != ESP_OK || !s_xout) {
        sendVirtualMessage(F("USB pen: transfer alloc failed"), WARN);
        mscNativeRelease(true);
        return;
    }

    // A pen needs a moment after enumeration before it answers SCSI.
    bool ready = false;
    for (int i = 0; i < 15 && !ready; ++i) {
        ready = mscTur();
        if (!ready) vTaskDelay(pdMS_TO_TICKS(100));
    }
    if (!ready) {
        sendVirtualMessage(F("USB pen: no SCSI answer (not ready)"), WARN);
        mscNativeRelease(true);
        return;
    }
    char vendor[12] = {0}, product[20] = {0};
    mscInquiry(vendor, sizeof(vendor), product, sizeof(product));
    uint16_t bsize = 0;
    if (!mscReadCapacity(&s_blocks, &bsize) || bsize != USB_MSC_SECTOR) {
        sendVirtualMessage(String(F("USB pen: unsupported block size ")) + String((unsigned)bsize) +
                           F(" (FAT32 512 only)"), WARN);
        mscNativeRelease(true);
        return;
    }

    // Picks the first data partition when the pen uses GPT/MBR; FatFs in this
    // build has FF_LBA64=0 so it cannot follow a GPT protective MBR itself.
    s_part_lba = 0;
    s_part_sectors = s_blocks;
    {
        auto le32 = [](const uint8_t* p) -> uint32_t {
            return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
        };
        auto le64 = [&](const uint8_t* p) -> uint64_t {
            return (uint64_t)le32(p) | ((uint64_t)le32(p + 4) << 32);
        };
        auto isFatVbr = [](const uint8_t* b) -> bool { return b[0] == 0xEB || b[0] == 0xE9 || b[0] == 0xE8; };
        uint8_t sec[USB_MSC_SECTOR];
        if (mscReadSector(0, sec)) {
            if (!isFatVbr(sec) && sec[510] == 0x55 && sec[511] == 0xAA) {
                bool found = false;
                if (sec[446 + 4] == 0xEE) {   // GPT protective MBR
                    uint8_t hdr[USB_MSC_SECTOR];
                    if (mscReadSector(1, hdr) && memcmp(hdr, "EFI PART", 8) == 0) {
                        const uint64_t entLba = le64(hdr + 72);
                        const uint32_t numEnt = le32(hdr + 80);
                        const uint32_t entSz  = le32(hdr + 84);
                        if (entSz >= 128 && entSz <= 512 && numEnt > 0 && numEnt <= 128) {
                            static const uint8_t msBasic[16] = {
                                0xA2,0xA0,0xD0,0xEB,0xE5,0xB9,0x33,0x44,
                                0x87,0xC0,0x68,0xB6,0xB7,0x26,0x99,0xC7
                            };
                            uint32_t fbLba = 0, fbEnd = 0;
                            const uint32_t lim = numEnt > 32 ? 32 : numEnt;
                            for (uint32_t i = 0; i < lim && !found; ++i) {
                                const uint64_t off = (uint64_t)i * entSz;
                                const uint64_t secNo = entLba + off / USB_MSC_SECTOR;
                                const uint32_t inSec = (uint32_t)(off % USB_MSC_SECTOR);
                                if (secNo > 0xFFFFFFFFULL || inSec + 128 > USB_MSC_SECTOR) continue;
                                if (!mscReadSector((uint32_t)secNo, hdr)) continue;
                                uint8_t* e = hdr + inSec;
                                bool zero = true;
                                for (int k = 0; k < 16; ++k) if (e[k]) { zero = false; break; }
                                if (zero) continue;
                                const uint64_t first = le64(e + 32);
                                uint64_t last  = le64(e + 40);
                                if (first == 0 || last < first || first >= s_blocks) continue;
                                if (last >= s_blocks) last = s_blocks - 1; // clamp to capacity
                                if (!fbLba) { fbLba = (uint32_t)first; fbEnd = (uint32_t)last; }
                                if (memcmp(e, msBasic, 16) == 0) {
                                    s_part_lba = (uint32_t)first;
                                    s_part_sectors = (uint32_t)(last - first + 1);
                                    found = true;
                                }
                            }
                            if (!found && fbLba) {
                                s_part_lba = fbLba;
                                s_part_sectors = fbEnd - fbLba + 1;
                                found = true;
                            }
                        }
                    }
                }
                if (!found) {
                    for (int p = 0; p < 4; ++p) {
                        uint8_t* e = sec + 446 + p * 16;
                        const uint8_t type = e[4];
                        const uint32_t first = le32(e + 8);
                        const uint32_t count = le32(e + 12);
                        if (type != 0 && type != 0xEE && first > 0 && count > 0 && first < s_blocks) {
                            s_part_lba = first;
                            s_part_sectors = count;
                            if ((uint64_t)first + count > s_blocks) s_part_sectors = s_blocks - first;
                            break;
                        }
                    }
                }
            }
        }
        if (s_part_lba) {
            sendVirtualMessage(String(F("USB pen: partition start=")) + String((unsigned long)s_part_lba) +
                               F(" sectors=") + String((unsigned long)s_part_sectors), INFO);
        }
    }

    s_mounted = true;
    s_firstWriteLogged = false;
    s_readWarned = false;
    const bool ok = _mount();
    if (!ok) s_mounted = false;
    char msg[120];
    if (ok) {
        snprintf(msg, sizeof(msg), "USB pen mounted at %s (%s %s, %u MB)",
                 USB_MSC_MOUNT, vendor, product,
                 (unsigned)((uint64_t)s_blocks * USB_MSC_SECTOR / (1024u * 1024u)));
    } else {
        snprintf(msg, sizeof(msg), "USB pen detected (%s %s) but FAT32 mount failed", vendor, product);
    }
    sendVirtualMessage(String(msg), ok ? INFO : WARN);
    if (ok) mscLogHeap("USB pen ready (heap after mount)");
}

static void mscDoDetach(void* hdl) {
    if (s_dev && (void*)s_dev == hdl) {
        if (s_mounted) {
            _unmount();
            s_mounted = false;
        }
        // DEV_GONE: release the interface and close the handle, then report.
        mscNativeRelease(true);
        sendVirtualMessage(F("USB pen removed"), INFO);
    }
}

static void mscWorkerTask(void* /*arg*/) {
    for (;;) {
        xSemaphoreTake(s_evt, portMAX_DELAY);
        if (s_busy) xSemaphoreTake(s_busy, portMAX_DELAY);
        if (s_req_eject) {
            s_req_eject = false;
            bool ok = false;
            if (s_dev) {
                if (s_mounted) { _unmount(); s_mounted = false; }
                mscNativeRelease(true);
                s_req.dev_hdl = nullptr;
                s_req.client_hdl = nullptr;
                s_req_pending = false;
                ok = true;
                sendVirtualMessage(F("USB pen safely ejected — unplug it now"), INFO);
            }
            s_ejectOk = ok;
            if (s_ejectDone) xSemaphoreGive(s_ejectDone);
        }
        if (s_req_detach) {
            void* h = s_detach_hdl;
            s_detach_hdl = nullptr;
            s_req_detach = false;
            if (s_req_pending && s_req.dev_hdl == h) s_req_pending = false;  // gone before attach
            if (h) mscDoDetach(h);
        }
        if (s_req_pending) {
            s_req_pending = false;
            mscDoAttach();
        }
        if (s_busy) xSemaphoreGive(s_busy);
    }
}

static void mscEnsureWorker() {
    if (s_worker) return;
    if (!s_evt) s_evt = xSemaphoreCreateBinary();
    if (!s_busy) s_busy = xSemaphoreCreateMutex();
    if (!s_evt || !s_busy) return;
    StackType_t* stk = (StackType_t*)heap_caps_malloc(4096, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (stk) {
        s_worker = xTaskCreateStaticPinnedToCore(mscWorkerTask, "usb_msc", 4096 / sizeof(StackType_t),
                                                 nullptr, 5, stk, &s_worker_tcb, 0);
    }
    if (!s_worker) xTaskCreatePinnedToCore(mscWorkerTask, "usb_msc", 4096, nullptr, 5, &s_worker, 0);
}

// ---- Backend hooks called by usb_host_manager (event context: must not block) ----
bool usbMscNativeAttach(void* dev_hdl, uint8_t dev_addr, uint8_t iface_num, uint8_t iface_alt,
                        uint8_t in_ep, uint8_t out_ep, void* client_hdl) {
    if (!s_enabled || !dev_hdl || !client_hdl) return false;
    if (s_dev || s_req_pending) return false;     // one pen at a time
    s_req.dev_hdl = dev_hdl; s_req.client_hdl = client_hdl;
    s_req.dev_addr = dev_addr; s_req.iface_num = iface_num; s_req.iface_alt = iface_alt;
    s_req.in_ep = in_ep; s_req.out_ep = out_ep;
    s_req_pending = true;
    mscEnsureWorker();
    if (s_evt) xSemaphoreGive(s_evt);
    return true;                                  // the worker owns the device from here
}

void usbMscNativeDetach(void* dev_hdl) {
    if (!dev_hdl) return;
    s_detach_hdl = dev_hdl;
    s_req_detach = true;
    if (s_evt) xSemaphoreGive(s_evt);
}

// ---- FATFS diskio (native backend) -----------------------------------------
static DSTATUS _msc_status(BYTE /*pdrv*/) {
    return (s_mounted && s_dev) ? 0 : (STA_NOINIT | STA_NODISK);
}
static DSTATUS _msc_init(BYTE /*pdrv*/) { return _msc_status(0); }

static DRESULT _msc_read(BYTE /*pdrv*/, BYTE* buff, DWORD sector, UINT count) {
    if (!s_mounted || !s_dev) return RES_NOTRDY;
    for (UINT i = 0; i < count; ++i) {
        if (!mscReadSector(sector + i + s_part_lba, buff + (size_t)i * USB_MSC_SECTOR)) {
            if (!s_readWarned) {
                s_readWarned = true;
                sendVirtualMessage(String(F("USB pen: read failed at lba ")) + String((unsigned long)(sector + i)), WARN);
            }
            return RES_ERROR;
        }
    }
    return RES_OK;
}
static DRESULT _msc_write(BYTE /*pdrv*/, const BYTE* buff, DWORD sector, UINT count) {
    if (!s_mounted || !s_dev) return RES_NOTRDY;
    for (UINT i = 0; i < count; ++i) {
        if (!mscWriteSector(sector + i + s_part_lba, buff + (size_t)i * USB_MSC_SECTOR)) return RES_ERROR;
    }
    return RES_OK;
}
static DRESULT _msc_ioctl(BYTE /*pdrv*/, BYTE cmd, void* buff) {
    switch (cmd) {
        case CTRL_SYNC:
            if (!s_mounted || !s_dev) return RES_NOTRDY;
            // SYNCHRONIZE CACHE is advisory; some pens reject 0x35 after a
            // completed write. A failed flush must not fail delete/mkdir.
            (void)mscSyncCache();
            return RES_OK;
        case GET_SECTOR_COUNT:
            if (!s_mounted) return RES_NOTRDY;
            *(DWORD*)buff = (DWORD)(s_part_sectors ? s_part_sectors : s_blocks);
            return RES_OK;
        case GET_SECTOR_SIZE:
            if (!s_mounted) return RES_NOTRDY;
            *(WORD*)buff = USB_MSC_SECTOR;
            return RES_OK;
        case GET_BLOCK_SIZE:
            *(DWORD*)buff = 1;
            return RES_OK;
        default: return RES_PARERR;
    }
}

#else // TinyUSB host backend (S3 and boards without the IDF host library)

#include "tusb.h"

#if !defined(CFG_TUH_MSC) || CFG_TUH_MSC==0
#error "This TinyUSB build has no host MSC class (CFG_TUH_MSC=0)"
#endif

static volatile uint8_t s_devAddr = 0xFF;

static DSTATUS _msc_status(BYTE /*pdrv*/) {
    return s_mounted ? 0 : (STA_NOINIT | STA_NODISK);
}
static DSTATUS _msc_init(BYTE /*pdrv*/) { return _msc_status(0); }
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

extern "C" void tuh_msc_mount_cb(uint8_t dev_addr) {
    s_devAddr = dev_addr;
    s_mounted = true;
    s_firstWriteLogged = false;
    const bool ok = _mount();
    sendVirtualMessage(ok ? F("USB pen mounted at /usb") : F("USB pen detected but mount failed"), ok ? INFO : WARN);
}

extern "C" void tuh_msc_umount_cb(uint8_t dev_addr) {
    if (dev_addr != s_devAddr) return;
    _unmount();
    s_mounted = false;
    s_devAddr = 0xFF;
    sendVirtualMessage(F("USB pen removed"), INFO);
}

#endif // USB_HOST_NATIVE_AVAILABLE

// ---- Public API ------------------------------------------------------------
bool usbMscBegin() {
#if USB_HOST_NATIVE_AVAILABLE == 1
    mscEnsureWorker();   // worker exists before the first hot-plug
#endif
    return true;
}

bool usbMscReady() { return s_enabled && s_mounted && s_fs != nullptr; }

bool usbMscLock(uint32_t timeoutMs) {
    if (!s_fsMutex) return false;
    return xSemaphoreTake(s_fsMutex, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

void usbMscUnlock() {
    if (s_fsMutex) xSemaphoreGive(s_fsMutex);
}

const char* usbMscMountPoint() { return USB_MSC_MOUNT; }

bool usbMscIsEnabled() { return s_enabled; }

fs::FS* usbMscFileSystem() {
    if (!usbMscReady()) return nullptr;
    static fs::FS* s_usbFs = nullptr;
    if (!s_usbFs) {
        fs::FSImplPtr impl(new VFSImpl());
        impl->mountpoint(USB_MSC_MOUNT);
        s_usbFs = new fs::FS(impl);
    }
    return s_usbFs;
}

bool usbMscSpace(uint64_t& totalBytes, uint64_t& freeBytes) {
    if (!usbMscReady() || !s_fs) return false;
    if (!s_fsMutex || xSemaphoreTake(s_fsMutex, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
    DWORD nclst = 0;
    FATFS* fs = nullptr;
    const bool ok = (f_getfree("1:", &nclst, &fs) == FR_OK) && fs;
    const uint64_t cluster = ok ? (uint64_t)fs->csize * USB_MSC_SECTOR : 0;
    if (ok) {
        totalBytes = (uint64_t)(fs->n_fatent > 2 ? fs->n_fatent - 2 : 0) * cluster;
        freeBytes  = (uint64_t)nclst * cluster;
    }
    xSemaphoreGive(s_fsMutex);
    return ok;
}

static void mscLogHeap(const char* what) {
    char buf[160];
    snprintf(buf, sizeof(buf), "%s | heap free=%u min=%u | PSRAM free=%u/%u",
             what, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(),
             (unsigned)ESP.getFreePsram(), (unsigned)ESP.getPsramSize());
    sendVirtualMessage(String(buf), INFO);
}

void usbMscSetEnabled(bool enabled) {
#if USB_HOST_NATIVE_AVAILABLE == 1
    if (enabled) {
        s_enabled = true;
        mscEnsureWorker();
        if (usbHostIsRunning()) {
            mscLogHeap("USB pen support enabled (host already running)");
        } else if (!usbHostBeginInProgress()) {
            usbHostClearBeginCancelled();
            usbHostBeginAsync();
            mscLogHeap("USB pen support enabled (starting USB host)");
        }
        return;
    }
    if (!s_enabled && !usbHostIsRunning() && !s_dev && !s_mounted) return;
    s_enabled = false;
    if (s_busy) xSemaphoreTake(s_busy, portMAX_DELAY);
    s_req_pending = false;
    s_req_detach = false;
    s_detach_hdl = nullptr;
    if (s_mounted) { _unmount(); s_mounted = false; }
    mscNativeRelease(true);
    s_req.dev_hdl = nullptr;
    s_req.client_hdl = nullptr;
    if (s_busy) xSemaphoreGive(s_busy);
    if (s_evt) xSemaphoreTake(s_evt, 0);
    usbHostCancelPendingBegin();
    if (usbHostIsRunning()) usbHostStop();
    mscLogHeap("USB pen support disabled (USB host stopped)");
#else
    s_enabled = enabled;
    mscLogHeap(enabled ? "USB pen support enabled" : "USB pen support disabled");
#endif
}

bool usbMscSafeEject() {
#if USB_HOST_NATIVE_AVAILABLE == 1
    if (!s_enabled || !s_dev || !s_worker || !s_evt) return false;
    if (!s_ejectDone) s_ejectDone = xSemaphoreCreateBinary();
    if (!s_ejectDone) return false;
    (void)xSemaphoreTake(s_ejectDone, 0);
    s_ejectOk = false;
    s_req_eject = true;
    xSemaphoreGive(s_evt);
    if (xSemaphoreTake(s_ejectDone, pdMS_TO_TICKS(4000)) != pdTRUE) {
        s_req_eject = false;
        return false;
    }
    return s_ejectOk;
#else
    return false;
#endif
}

uint32_t usbMscFileSize(const char* relPath) {
    if (!usbMscReady() || !relPath || !relPath[0] || !s_fsMutex) return 0;
    if (xSemaphoreTake(s_fsMutex, pdMS_TO_TICKS(2000)) != pdTRUE) return 0;
    char full[160];
    snprintf(full, sizeof(full), "%s/%s", USB_MSC_MOUNT, relPath[0] == '/' ? relPath + 1 : relPath);
    FILE* f = fopen(full, "rb");
    uint32_t out = 0;
    if (f) {
        fseek(f, 0, SEEK_END);
        const long sz = ftell(f);
        fclose(f);
        if (sz > 0) out = (uint32_t)sz;
    }
    xSemaphoreGive(s_fsMutex);
    return out;
}

bool usbMscAppendFile(const char* relPath, const char* data, size_t len) {
    if (!usbMscReady() || !relPath || !relPath[0] || (!data && len > 0u) || !s_fsMutex) return false;
    if (xSemaphoreTake(s_fsMutex, pdMS_TO_TICKS(2000)) != pdTRUE) return false;
    char full[160];
    snprintf(full, sizeof(full), "%s/%s", USB_MSC_MOUNT, relPath[0] == '/' ? relPath + 1 : relPath);

    // Open first; only create missing parent folders on failure. Calling mkdir
    // on every append raced between concurrent CSV writers and produced
    // duplicate directory entries in the FAT root.
    FILE* f = fopen(full, "a");
    if (!f) {
        for (char* p = full + 1; *p; ++p) {
            if (*p != '/') continue;
            *p = '\0';
            struct stat st;
            if (stat(full, &st) != 0) (void)mkdir(full, 0777);
            *p = '/';
        }
        f = fopen(full, "a");
    }
    if (!f) {
        xSemaphoreGive(s_fsMutex);
        return false;
    }
    const size_t n = len;
    const bool ok = (n == 0u) || (fwrite(data, 1, n, f) == n);
    fflush(f);      // make the append durable before we close (safe to yank)
    fclose(f);      // closes the file, keeps the volume mounted
    if (ok) storNoteUsbWrite(n);
    if (ok && !s_firstWriteLogged) {
        s_firstWriteLogged = true;
        sendVirtualMessage(String(F("USB pen: first file write OK -> ")) + full, INFO);
        char probe[128] = {0};
        size_t got = 0;
        FILE* rf = fopen(full, "r");
        if (rf) {
            got = fread(probe, 1, sizeof(probe) - 1u, rf);
            fclose(rf);
        }
        if (got > 0u) {
            for (size_t i = 0; i < got; i++) {
                if (probe[i] == '\r' || probe[i] == '\n') { probe[i] = 0; break; }
            }
            sendVirtualMessage(String(F("USB pen: CSV read-back OK -> ")) + probe, INFO);
        } else {
            sendVirtualMessage(F("USB pen: CSV read-back FAILED"), WARN);
        }
    }
    xSemaphoreGive(s_fsMutex);
    return ok;
}

void usbMscPoll() {}   // the host task already pumps the events

#endif // ENABLE_USB_MSC_STORAGE==1
