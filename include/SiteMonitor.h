#pragma once
#include "ConfigManager.h"
#include "StatusManager.h"
#include <CertStoreBearSSL.h>
#include "IcmpPing.h"
class SiteMonitor {
public:
    SiteMonitor(ConfigManager& c,StatusManager& s):cfg(c),status(s){}
    void begin();
    void tick(bool connected);
    void restart();
    bool requestRefresh();
    bool refreshPending() const { return forcedMask != 0 || forcedPing; }
    bool ready() const;
    bool certsReady() const {return certs;}
private:
    ConfigManager& cfg;StatusManager& status;BearSSL::CertStore store;
    bool certs=false, previousConnection=false;
    uint32_t next[MAX_LEDS]={};
    uint8_t cursor=0, pingIndex=0;
    uint32_t forcedMask=0;
    bool forcedPing=false;
    IcmpPing ping;
    void check(uint8_t i);
};
