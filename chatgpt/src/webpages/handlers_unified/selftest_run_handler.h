#pragma once
#include "../http_abstraction.h"

// GET /api/selftest — non-destructive P4 self-test (P10).
void handleSelfTestRunGet(HttpRequest& req, HttpResponse& res);
