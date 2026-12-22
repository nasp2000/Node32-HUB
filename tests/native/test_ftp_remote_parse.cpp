#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include "ftp_client.h"
#include <string>

TEST_CASE("remote FTP LIST line parser: Unix and Windows formats") {
    char name[128]; uint32_t size = 0; bool isDir = false;
    CHECK(ftpParseRemoteListLine("drwxr-xr-x 2 root root 4096 Nov 08 19:40 CAM", name, sizeof(name), size, isDir));
    CHECK(std::string(name) == "CAM"); CHECK(isDir); CHECK(size == 4096);
    CHECK(ftpParseRemoteListLine("-rw-r--r-- 1 ftp ftp 12345 Nov 08 19:40 my logs.csv", name, sizeof(name), size, isDir));
    CHECK(std::string(name) == "my logs.csv"); CHECK(!isDir); CHECK(size == 12345);
    CHECK(ftpParseRemoteListLine("11-08-26  07:40PM       <DIR>          logs", name, sizeof(name), size, isDir));
    CHECK(std::string(name) == "logs"); CHECK(isDir);
    CHECK(ftpParseRemoteListLine("11-08-26  07:40PM             5432 day.csv", name, sizeof(name), size, isDir));
    CHECK(std::string(name) == "day.csv"); CHECK(!isDir); CHECK(size == 5432);
    CHECK(!ftpParseRemoteListLine("total 12", name, sizeof(name), size, isDir));
    CHECK(!ftpParseRemoteListLine("", name, sizeof(name), size, isDir));
}
