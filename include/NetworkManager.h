#pragma once
#include "ConfigManager.h"
#include <DNSServer.h>
class NetworkManager {
public:
    explicit NetworkManager(ConfigManager& c):cfg(c){}
    void begin();
    void tick();
    bool connected() const;
    bool apActive() const { return ap; }
    String apName() const;
private:
    ConfigManager& cfg;
    DNSServer dns;
    bool ap=false, wasConnected=false, mdns=false, trying=false;
    uint32_t attempted=0, disconnectedAt=0;
    void startAp();
    void stopAp();
    void connect();
};
