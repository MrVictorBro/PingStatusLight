#pragma once
#include <Arduino.h>
namespace Diagnostics {
void begin();
void tick();
uint32_t uptimeSeconds();
uint32_t boots();
uint32_t minHeap();
bool rtcAvailable();
}
