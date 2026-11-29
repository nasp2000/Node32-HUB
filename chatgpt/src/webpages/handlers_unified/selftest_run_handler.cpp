#include "selftest_run_handler.h"

#include "../../selftest.h"

void handleSelfTestRunGet(HttpRequest& req, HttpResponse& res) {
    (void)req;
    res.code = 200;
    res.contentType = "application/json";
    res.body = selftestRunJson();
}
