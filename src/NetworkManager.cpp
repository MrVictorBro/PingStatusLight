#include "NetworkManager.h"
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <time.h>
String NetworkManager::apName() const {
    if (!AP_APPEND_CHIP_ID) return String(AP_SSID);
    char suffix[7];
    snprintf(suffix,sizeof(suffix),"%06X",static_cast<unsigned>(ESP.getChipId()));
    return String(AP_SSID)+"-"+suffix;
}
bool NetworkManager::connected() const { return WiFi.status()==WL_CONNECTED; }
void NetworkManager::startAp() {
    if(ap)return;
    WiFi.mode(WIFI_AP_STA);
    IPAddress ip(192,168,4,1); WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0));
    ap=WiFi.softAP(apName().c_str(),AP_PASSWORD);
    if(ap) dns.start(53,"*",ip);
}
void NetworkManager::stopAp() { if(!ap)return; dns.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); ap=false; }
void NetworkManager::connect() { attempted=millis(); trying=true; WiFi.begin(cfg.settings.ssid.c_str(),cfg.settings.password.c_str()); }
void NetworkManager::begin() {
    WiFi.persistent(false); WiFi.setAutoReconnect(false); WiFi.mode(WIFI_STA);
    WiFi.hostname(cfg.settings.hostname); disconnectedAt=millis();
    if(cfg.settings.ssid.isEmpty()) startAp(); else connect();
}
void NetworkManager::tick() {
    uint32_t now=millis(); bool online=connected();
    if(online && !wasConnected) {
        trying=false; stopAp(); configTime(0,0,"pool.ntp.org","time.nist.gov","time.google.com");
        mdns=MDNS.begin(cfg.settings.hostname.c_str()); if(mdns)MDNS.addService("http","tcp",80);
    } else if(!online) {
        if(wasConnected) { if(mdns)MDNS.close(); mdns=false; disconnectedAt=now; trying=false; if(WiFi.scanComplete()!=WIFI_SCAN_RUNNING) connect(); else attempted=now-WIFI_RETRY_MS; }
        if(cfg.settings.ssid.isEmpty()) startAp();
        else if(now-disconnectedAt>=WIFI_CONNECT_MS) {
            startAp();
            if(now-attempted>=WIFI_RETRY_MS && WiFi.scanComplete()!=WIFI_SCAN_RUNNING) connect();
        }
    }
    wasConnected=online;
    if(ap)dns.processNextRequest();
    if(mdns)MDNS.update();
}
