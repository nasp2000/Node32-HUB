#pragma once
#include "../../feature_flags.h"
#if ENABLE_WEATHER_STATION==1
#include "../http_abstraction.h"

void handleWeatherNowGet(HttpRequest& req, HttpResponse& res);
void handleWeatherHistoryGet(HttpRequest& req, HttpResponse& res);
void handleWeatherOutdoorGet(HttpRequest& req, HttpResponse& res);
void handleWeatherGeocodePost(HttpRequest& req, HttpResponse& res);
#endif
