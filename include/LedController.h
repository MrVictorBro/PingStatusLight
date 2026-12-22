#pragma once
#include "StatusManager.h"
#include <Adafruit_NeoPixel.h>
class LedController {
public:
    LedController():strip(MAX_LEDS,LED_PIN,NEO_GRB+NEO_KHZ800){}
    void begin();
    void tick(const Settings& s,const StatusManager& status,bool connected,bool ap);
private:
    Adafruit_NeoPixel strip;
    uint32_t started=0,last=0;
};
