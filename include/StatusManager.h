#pragma once
#include "types.h"
class StatusManager {
public:
    SiteResult results[MAX_LEDS];
    void reset();
    void update(uint8_t index, const Settings& s, int code, uint32_t elapsed, const String& detail, uint32_t totalMs);
    static const char* label(SiteState state);
};
