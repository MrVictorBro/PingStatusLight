#pragma once
#include "NetworkManager.h"
#include "SiteMonitor.h"
#include <ESP8266WebServer.h>
class WebManager {
public:
    WebManager(ConfigManager& c, NetworkManager& n, SiteMonitor& m, StatusManager& s):cfg(c),net(n),monitor(m),status(s){}
    void begin();
    void tick();
    bool rebootPending() const {return reboot;}
    bool scanPending() const {return scanRequested;}
private:
    ConfigManager& cfg; NetworkManager& net; SiteMonitor& monitor; StatusManager& status;
    ESP8266WebServer server{80};
    bool reboot=false; uint32_t rebootAt=0;
    bool scanRequested=false; uint32_t scanAt=0;
    bool auth(); bool authorizeWrite();
    void embedded(const uint8_t* data, size_t size, PGM_P mime);
    void getConfig(); void saveConfig(); void getStatus(); void factoryReset();
    void startScan(); void getScan();
    void refreshSites();
    void reply(int code,const String& message); void scheduleReboot();
};
