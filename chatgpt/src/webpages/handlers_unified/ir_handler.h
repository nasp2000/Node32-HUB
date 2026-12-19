#pragma once
#include "../http_abstraction.h"

void handleIrStatusGet(HttpRequest& req, HttpResponse& res);
void handleIrConfigGet(HttpRequest& req, HttpResponse& res);
void handleIrConfigPost(HttpRequest& req, HttpResponse& res);
void handleIrAcSendPost(HttpRequest& req, HttpResponse& res);
void handleIrOverridePost(HttpRequest& req, HttpResponse& res);
void handleIrLearnStartPost(HttpRequest& req, HttpResponse& res);
void handleIrLearnStopPost(HttpRequest& req, HttpResponse& res);
void handleIrLearnSavePost(HttpRequest& req, HttpResponse& res);
void handleIrLearnDeletePost(HttpRequest& req, HttpResponse& res);
void handleIrLearnSendPost(HttpRequest& req, HttpResponse& res);
void handleIrRemotesGet(HttpRequest& req, HttpResponse& res);
void handleIrRemotesPost(HttpRequest& req, HttpResponse& res);
void handleIrSmartIrGet(HttpRequest& req, HttpResponse& res);
void handleIrSmartIrImportPost(HttpRequest& req, HttpResponse& res);
void handleIrSmartIrDeletePost(HttpRequest& req, HttpResponse& res);
void handleIrSmartIrSendPost(HttpRequest& req, HttpResponse& res);
void handleIrSmartIrCatalogGet(HttpRequest& req, HttpResponse& res);
void handleIrScheduleNextGet(HttpRequest& req, HttpResponse& res);
void handleIrHolidaysGet(HttpRequest& req, HttpResponse& res);
