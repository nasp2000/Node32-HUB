#pragma once

#include "../http_abstraction.h"

// Display tab of /printer (only compiled when ENABLE_LCD_SCREEN==1).
// GET  /api/display  -> options + capability flags + last status render (text)
// POST /api/display  -> save brightness/rotation/lines/cards and apply at once
void handleDisplayConfigGet(HttpRequest& req, HttpResponse& res);
void handleDisplayConfigPost(HttpRequest& req, HttpResponse& res);
