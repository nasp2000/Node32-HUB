#pragma once
#include "../http_abstraction.h"

void handleNetSnifferStatusGet(HttpRequest& req, HttpResponse& res);
void handleNetSnifferValuesGet(HttpRequest& req, HttpResponse& res);
void handleNetSnifferEnablePost(HttpRequest& req, HttpResponse& res);
void handleNetSnifferConfigGet(HttpRequest& req, HttpResponse& res);
void handleNetSnifferConfigPost(HttpRequest& req, HttpResponse& res);
void handleNetSnifferHitsGet(HttpRequest& req, HttpResponse& res);
void handleNetSnifferFlowsGet(HttpRequest& req, HttpResponse& res);
void handleNetSnifferLearnGet(HttpRequest& req, HttpResponse& res);
void handleNetSnifferResetPost(HttpRequest& req, HttpResponse& res);
