#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

// Real production seam (T52/UID368): one relative path, SD at "/", LittleFS
// under /data. tests/native/test_storage_paths.cpp
#include "Arduino.h"
#include "storage_paths.h"

TEST_CASE("SD relative path is mirrored verbatim under /data") {
    CHECK(storageOnLittleFs(String("/HomeE32/RS232_01-12-2026.csv")) ==
          String("/data/HomeE32/RS232_01-12-2026.csv"));
    CHECK(storageOnLittleFs(String("/logs/log_01-12-2026/01-12-2026.txt")) ==
          String("/data/logs/log_01-12-2026/01-12-2026.txt"));
    CHECK(storageOnLittleFs(String("/sensor_history/2026-12-01/2026-12-01.csv")) ==
          String("/data/sensor_history/2026-12-01/2026-12-01.csv"));
    CHECK(storageOnLittleFs(String("/GRBL_JOBS/20261201_101010_job.log")) ==
          String("/data/GRBL_JOBS/20261201_101010_job.log"));
}

TEST_CASE("the mapping is idempotent and tolerates odd inputs") {
    const String once = storageOnLittleFs(String("/HomeE32/TDK_01-12-2026.csv"));
    CHECK(storageOnLittleFs(once) == once);                 // already under /data
    CHECK(storageOnLittleFs(String("/data")) == String("/data"));
    CHECK(storageOnLittleFs(String("")) == String("/data"));
    CHECK(storageOnLittleFs(String("HomeE32/x.csv")) == String("/data/HomeE32/x.csv"));
}

TEST_CASE("reverse mapping strips only the data root") {
    CHECK(storageRelPath(String("/data/HomeE32/TDK_01-12-2026.csv")) ==
          String("/HomeE32/TDK_01-12-2026.csv"));
    CHECK(storageRelPath(String("/data")) == String("/"));
    CHECK(storageRelPath(String("/dataX/file.csv")) == String("/dataX/file.csv")); // not the root
    CHECK(storageRelPath(String("/config/sdcard.json")) == String("/config/sdcard.json"));
}

TEST_CASE("root detection splits /data from /dataX") {
    CHECK(storagePathHasDataRoot(String("/data")) == true);
    CHECK(storagePathHasDataRoot(String("/data/HomeE32")) == true);
    CHECK(storagePathHasDataRoot(String("/dataX")) == false);
    CHECK(storagePathHasDataRoot(String("/HomeE32")) == false);
}
