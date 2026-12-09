// p4_heap_layout.cpp — keep task stacks out of the ESP32-P4 TCM heap.
//
// The 8 KB TCM region at 0x30100000 is registered as a generic INTERNAL|8BIT
// heap. `esp_startup_start_app()` creates the main task BEFORE `main_task` calls
// `heap_caps_enable_nonos_stack_heaps()` — the call that finally registers the
// 404 KB L2MEM region. Before that point the allocator only has the ~96 KB
// RETENT_RAM heap, this 8 KB TCM heap and the 32 KB RTC RAM heap, and the
// RETENT_RAM heap is already fragmented by the CORE-stage init functions. When
// it cannot serve the 4608-byte main stack in one block the allocator falls
// through to TCM, and boot dies before `setup()`:
//
//   assert failed: spi_flash_disable_interrupts_caches_and_other_cpu
//   (esp_task_stack_is_sane_cache_disabled())  cache_utils.c:127
//
// because that check accepts DRAM and RTC DRAM only, never TCM. It is layout
// dependent: the same P4 image boots or panics depending on which modules are
// compiled in (found on Modbus-P4 with ENABLE_RS232 0 + ENABLE_SCHEDULER 1).
//
// SOC_RESERVE_MEMORY_REGION is static data consumed by heap_caps_init() before
// the scheduler starts — the only pre-scheduler hook an app has (constructors
// run later, inside the main task that is already broken). Removing the TCM
// heap lets the fallback be the 32 KB RTC RAM heap, which the flash assert does
// accept (CONFIG_ESP_SYSTEM_ALLOW_RTC_FAST_MEM_AS_HEAP is on in this build).
// TCM code/data (.tcm.text/.tcm.data) is untouched: the reservation starts
// exactly where that static TCM data ends.

#include "feature_flags.h"

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1

#include <stdint.h>
#include "heap_memory_layout.h" // SOC_RESERVE_MEMORY_REGION, soc_reserved_region_t

extern int _tcm_data_end; // linker: end of .tcm.text/.tcm.data = TCM heap start

// _tcm_data_end only exists while the .tcm.data output section is non-empty
// (the linker drops empty sections, e.g. on Cam-P4, leaving the symbol
// undefined at link time). This anchor keeps it defined in every P4 build;
// `retain` emits SHF_GNU_RETAIN so --gc-sections cannot drop the section.
__attribute__((section(".tcm.data"), used, retain)) static volatile uint32_t p4_tcm_anchor = 0xA5A5A5A5;

// TCM is 0x30100000 + 0x2000 on ESP32-P4 (soc_memory_regions[] in the SoC
// memory layout). The range must not overlap the tcm_code_data reservation or
// s_prepare_reserved_regions() aborts.
SOC_RESERVE_MEMORY_REGION((intptr_t)&_tcm_data_end, 0x30102000, p4_tcm_heap);

#endif // TARGET_BOARD_P4
