#pragma once
#include "feature_flags.h"

// "Is the audio player producing sound right now?"
//
// The decode pump runs inside the Arduino loop task (loop_blocks.h →
// radioAudioRuntimeLoop) and the I2S DMA only cushions ~90 ms, so periodic
// maintenance that blocks the loop is heard as a hole in the sound: the
// deferred SD count enumerates one directory to completion (the root has ~117
// entries ≈ 3.5 s) and the LittleFS usage refresh walks the filesystem
// (~250-500 ms). Both run every 10 minutes and both produce nothing urgent, so
// they must yield to playback instead of cutting it.
//
// One owner for the guard, used by sd_status_impl.h and littlefs_manager.cpp.
#if defined(SELECTED_PACK) && (SELECTED_PACK == PACK_RADIO) && ENABLE_UDA1334A == 1
bool radioAudioIsActive(); // radio_audio_runtime.cpp
static inline bool audioBlocksMaintenance() { return radioAudioIsActive(); }
#else
static inline bool audioBlocksMaintenance() { return false; }
#endif
