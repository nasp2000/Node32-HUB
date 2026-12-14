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
// compiled in (found on Modbus-TCP with ENABLE_RS232 0 + ENABLE_SCHEDULER 1).
//
// SOC_RESERVE_MEMORY_REGION is static data consumed by heap_caps_init() before
// the scheduler starts — the only pre-scheduler hook an app has (constructors
// run later, inside the main task that is already broken). Reserving the top of
// the TCM region leaves at most 2 KB of TCM heap, less than any task stack, so
// the fallback is the 32 KB RTC RAM heap, which the flash assert does accept
// (CONFIG_ESP_SYSTEM_ALLOW_RTC_FAST_MEM_AS_HEAP is on in this build).
//
// The start address is fixed on purpose: _tcm_data_end only exists when the
// .tcm.data output section is non-empty, and some P4 envs (esp32p4cam) do not
// define it at all. TCM code/data must therefore stay below 0x30100800; a build
// that grows past it trips the heap layout overlap assert at boot (loud, not
// silent). Static TCM usage today is 0x88 bytes.

#include "feature_flags.h"

#if defined(TARGET_BOARD_P4) && TARGET_BOARD_P4 == 1

#include <stdint.h>
#include "heap_memory_layout.h" // SOC_RESERVE_MEMORY_REGION

// TCM is 0x30100000 + 0x2000 on ESP32-P4 (soc_memory_regions[]). The range must
// not overlap IDF's own tcm_code_data reservation or heap_caps_init aborts.
SOC_RESERVE_MEMORY_REGION(0x30100800, 0x30102000, p4_tcm_heap);

#endif // TARGET_BOARD_P4
