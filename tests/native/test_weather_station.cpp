#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include "weather_station.h"

using namespace WeatherStation;

TEST_CASE("weather: valid/clamp ranges") {
    CHECK(validTempCx10(250));
    CHECK(validHumPctx10(500));
    CHECK(validPressHpaX10(10132));
    CHECK_FALSE(validTempCx10(-500));
    CHECK_FALSE(validHumPctx10(1100));
    CHECK_FALSE(validPressHpaX10(2000));
    CHECK(clampTempCx10(900) == 850);
    CHECK(clampHumPctx10(-10) == 0);
    CHECK(clampPressHpaX10(2000) == 3000);
    Reading r{900, 1200, 2000, true, 1};
    r = clampReading(r);
    CHECK(r.tempCx10 == 850);
    CHECK(r.humPctx10 == 1000);
    CHECK(r.pressHpaX10 == 3000);
}

TEST_CASE("weather: dew point magnus typical") {
    // 25C 50% -> ~13.9C
    int16_t dp = dewPointCx10(250, 500);
    CHECK(dp >= 135);
    CHECK(dp <= 145);
    // 20C 100% -> 20C
    dp = dewPointCx10(200, 1000);
    CHECK(dp >= 198);
    CHECK(dp <= 202);
}

TEST_CASE("weather: dew point low humidity") {
    int16_t dp = dewPointCx10(300, 200); // 30C 20%
    CHECK(dp >= 40);
    CHECK(dp <= 80);
}

TEST_CASE("weather: heat index below 27C returns temp") {
    CHECK(heatIndexCx10(250, 800) == 250);
    CHECK(heatIndexCx10(269, 900) == 269);
}

TEST_CASE("weather: heat index above 27C higher than temp") {
    int16_t hi = heatIndexCx10(350, 700); // 35C 70%
    CHECK(hi > 350);
    CHECK(hi > 450); // should be very hot
}

TEST_CASE("weather: heat index moderate hot") {
    int16_t hi = heatIndexCx10(300, 500); // 30C 50%
    CHECK(hi >= 290);
    CHECK(hi <= 330);
}

TEST_CASE("weather: trend rising/falling/steady") {
    CHECK(trendFromDelta(6, 5) == kTrendRising);
    CHECK(trendFromDelta(5, 5) == kTrendRising);
    CHECK(trendFromDelta(-6, 5) == kTrendFalling);
    CHECK(trendFromDelta(-5, 5) == kTrendFalling);
    CHECK(trendFromDelta(4, 5) == kTrendSteady);
    CHECK(trendFromDelta(-4, 5) == kTrendSteady);
    CHECK(trendFromDelta(0, 5) == kTrendSteady);
}

TEST_CASE("weather: trend labels stable") {
    CHECK(std::string(trendLabel(kTrendSteady)) == "steady");
    CHECK(std::string(trendLabel(kTrendRising)) == "rising");
    CHECK(std::string(trendLabel(kTrendFalling)) == "falling");
}

TEST_CASE("weather: stats min/max/avg") {
    const int16_t v[] = {200, 220, 210, 230};
    const bool ok[] = {true,true,true,true};
    Stats s = computeStats(v, ok, 4);
    CHECK(s.valid);
    CHECK(s.count == 4);
    CHECK(s.minX10 == 200);
    CHECK(s.maxX10 == 230);
    CHECK(s.avgX10 == 215);
}

TEST_CASE("weather: stats ignores invalid samples") {
    const int16_t v[] = {200, 999, 220, -50};
    const bool ok[] = {true,false,true,false};
    Stats s = computeStats(v, ok, 4);
    CHECK(s.valid);
    CHECK(s.count == 2);
    CHECK(s.minX10 == 200);
    CHECK(s.maxX10 == 220);
    CHECK(s.avgX10 == 210);
}

TEST_CASE("weather: stats empty/none valid") {
    const int16_t v[] = {1,2};
    const bool ok[] = {false,false};
    Stats s = computeStats(v, ok, 2);
    CHECK_FALSE(s.valid);
    CHECK(s.count == 0);
    Stats s2 = computeStats(nullptr, nullptr, 0);
    CHECK_FALSE(s2.valid);
}

TEST_CASE("weather: stats single sample") {
    const int16_t v[] = {10132};
    const bool ok[] = {true};
    Stats s = computeStats(v, ok, 1);
    CHECK(s.valid);
    CHECK(s.minX10 == 10132);
    CHECK(s.maxX10 == 10132);
    CHECK(s.avgX10 == 10132);
}
