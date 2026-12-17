#pragma once
#include "../http_abstraction.h"

void handleNetSnifferStatusGet(HttpRequest& req, HttpResponse& res);
void handleNetSnifferValuesGet(HttpRequest& req, HttpResponse& res);
void handleNetSnifferEnablePost(HttpRequest& req, HttpResponse& res);
