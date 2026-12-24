// The name tags' unit test: front_end_profiles.cpp's log lines go nowhere.
#pragma once
#include <cstdio>
#define RT_LOGF(tag, ...) static_cast<void>(0)
