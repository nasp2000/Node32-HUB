#pragma once
// camera_rtsp.h — minimal RTSP/RTP-JPEG server for the camera module.
#include "feature_flags.h"
#include "camera_rtsp_proto.h"

#if ENABLE_CAMERA==1 && ENABLE_CAMERA_RTSP==1
void cameraRtspLoop();
void cameraRtspStopAll();
bool cameraRtspIsRunning();
#else
static inline void cameraRtspLoop() {}
static inline void cameraRtspStopAll() {}
static inline bool cameraRtspIsRunning() { return false; }
#endif
