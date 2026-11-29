#pragma once
// selftest.h — non-destructive P4 self-test (P10).
//
// Runs the checks the Olimex board demo does (PSRAM, SD, camera, USB, network)
// without changing configuration or leaving files behind. Returns the JSON the
// mobile System screen renders: {"success","supported","overall","checks":[...]}.
// Outside the P4 it answers supported:false (the route exists everywhere).
#include <Arduino.h>

String selftestRunJson();
