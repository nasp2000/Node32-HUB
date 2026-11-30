#pragma once
#include "../http_abstraction.h"

// /api/rs232-modules — shared UART2 owner (activate / release / show-hide).
void handleRs232ModulesGet(HttpRequest& req, HttpResponse& res);
void handleRs232ModulesPost(HttpRequest& req, HttpResponse& res);
