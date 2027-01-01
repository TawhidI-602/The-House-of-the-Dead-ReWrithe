// HOTD_ENV("NAME"): std::getenv("NAME"), read once per call site (perf, 2026-12-17). std::getenv scans the whole process
// environment on every call (~1-2 us on Windows), so a developer switch asked about every frame / every model drawn
// cost more than the model's own drawing. The environment is set by the shell before the program starts, so one read per
// site is the same answer; use it for the switches of per-frame code only (a name that changes while the program runs
// must go through std::getenv).
#pragma once

#include <cstdlib>

#define HOTD_ENV(name) ([]() -> const char* { static const char* v = std::getenv(name); return v; }())
