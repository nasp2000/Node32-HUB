#pragma once

class AsyncWebServerRequest;

// /api/rs232-modules — shared UART2 owner (activate / release / show-hide).
void handleRs232ModulesGet(AsyncWebServerRequest* request);
void handleRs232ModulesPost(AsyncWebServerRequest* request);
