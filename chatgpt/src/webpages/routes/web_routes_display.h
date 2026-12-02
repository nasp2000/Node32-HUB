#pragma once

#include <ESPAsyncWebServer.h>

#include "web_route_context.h"

// GET/POST /api/display — options + preview for the Display tab of /printer.
// Only registers anything when the build has a screen (ENABLE_LCD_SCREEN==1).
void registerDisplayRoutes(AsyncWebServer& server, const WebRouteContext& context);
