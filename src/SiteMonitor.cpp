#include "SiteMonitor.h"
#include "Diagnostics.h"
#include <LittleFS.h>
#include "PslCertAssets.h"
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <time.h>
#include <algorithm>
#include <cstring>
namespace {
constexpr char CA_PATH[] = "/certs.ar";
constexpr char CA_TEMP[] = "/certs.tmp";
constexpr char CA_INDEX[] = "/certs.idx";

// Compare in small chunks, without allocating the whole archive in RAM.
bool archiveMatches(const char* path) {
    File f = LittleFS.open(path, "r");
    if (!f || f.size() != sizeof(CA_ARCHIVE)) return false;
    uint8_t actual[256], expected[256];
    for (size_t offset = 0; offset < sizeof(CA_ARCHIVE); offset += sizeof(actual)) {
        const size_t count = std::min(sizeof(actual), sizeof(CA_ARCHIVE) - offset);
        memcpy_P(expected, CA_ARCHIVE + offset, count);
        if (f.read(actual, count) != count || memcmp(actual, expected, count) != 0) return false;
        yield();
    }
    return true;
}

bool installArchive() {
    if (archiveMatches(CA_PATH)) {
        LittleFS.remove(CA_TEMP);
        return true;
    }
    LittleFS.remove(CA_TEMP);
    File f = LittleFS.open(CA_TEMP, "w");
    if (!f) return false;
    uint8_t buffer[256];
    bool ok = true;
    for (size_t offset = 0; offset < sizeof(CA_ARCHIVE); offset += sizeof(buffer)) {
        const size_t count = std::min(sizeof(buffer), sizeof(CA_ARCHIVE) - offset);
        memcpy_P(buffer, CA_ARCHIVE + offset, count);
        if (f.write(buffer, count) != count) { ok = false; break; }
        yield();
    }
    f.close();
    if (!ok || !archiveMatches(CA_TEMP)) {
        LittleFS.remove(CA_TEMP);
        return false;
    }
    // Both files are generated assets. Never remove the user configuration.
    if (LittleFS.exists(CA_PATH) && !LittleFS.remove(CA_PATH)) return false;
    if (!LittleFS.rename(CA_TEMP, CA_PATH)) return false;
    return true;
}
}

void SiteMonitor::begin(){
    if (cfg.mounted && installArchive()) {
        certs = store.initCertStore(LittleFS, CA_INDEX, CA_PATH) == CA_COUNT;
    }
    restart();
}
void SiteMonitor::restart(){ping.cancel();forcedMask=0;forcedPing=false;status.reset();cursor=0;for(auto& t:next)t=millis();}
bool SiteMonitor::requestRefresh(){
    // Coalesce requests; do not reset existing results or failure counters.
    const auto& s=cfg.settings;
    for(uint8_t i=0;i<s.siteCount;++i){
        if(s.sites[i].enabled && !(forcedPing && i==pingIndex)) forcedMask |= uint32_t(1)<<i;
    }
    return refreshPending();
}
bool SiteMonitor::ready() const {return certs && time(nullptr)>1700000000;}
void SiteMonitor::tick(bool connected){
    if(!connected){if(previousConnection)restart();previousConnection=false;return;}
    if(!previousConnection){const uint32_t queued=forcedMask;restart();forcedMask=queued;previousConnection=true;}
    const auto& s=cfg.settings;
    if(ping.active()) {
        bool ok; uint32_t elapsed;
        if(ping.poll(ok,elapsed)) {
            status.update(pingIndex,s,ok?1:0,elapsed,ok?"ICMP Echo Reply":"ICMP timeout",elapsed);
            next[pingIndex]=millis()+uint32_t(s.intervalSec)*1000;
            forcedPing=false;
        }
        return;
    }
    if(!s.siteCount)return;
    const uint32_t now=millis();
    // Prioritize one manual sweep, then normal scheduled checks. An HTTPS
    // resource waiting for TLS readiness must not block HTTP or ICMP.
    for(uint8_t pass=0;pass<2;++pass){
        if(pass==0 && !forcedMask)continue;
        for(uint8_t n=0;n<s.siteCount;++n){
            const uint8_t i=(cursor+n)%s.siteCount;
            const auto& site=s.sites[i];
            const uint32_t bit=uint32_t(1)<<i;
            const bool forced=(forcedMask&bit)!=0;
            if(!site.enabled || (site.isHttps()&&!ready()))continue;
            if(pass==0 ? !forced : (forced || static_cast<int32_t>(now-next[i])<0))continue;
            forcedMask &= ~bit;
            cursor=(i+1)%s.siteCount;
            if(site.isPing()) {
                IPAddress ip;
                pingIndex=i;
                if(ip.fromString(site.url.c_str())&&ping.start(ip,s.timeoutMs)){
                    forcedPing=forced;
                    return;
                }
                status.update(i,s,-1,0,"ICMP start failed",0);
            } else {
                check(i);
            }
            next[i]=millis()+uint32_t(s.intervalSec)*1000;
            return;
        }
    }
}
void SiteMonitor::check(uint8_t i){
    const auto& s=cfg.settings;
    const auto& site=s.sites[i];
    const uint32_t start=millis();
    int code=-1; String detail; uint32_t elapsed=0;
    // Use the ordinary TCP client for HTTP, without allocating a TLS client.
    auto request=[&](WiFiClient& client, bool secure){
        client.setTimeout(s.timeoutMs);
        HTTPClient http;
        if(http.begin(client,site.url)){
            http.setTimeout(s.timeoutMs);http.setReuse(false);
            http.setFollowRedirects(secure?HTTPC_STRICT_FOLLOW_REDIRECTS:HTTPC_DISABLE_FOLLOW_REDIRECTS);
            http.setRedirectLimit(3);
            http.setUserAgent(String("PingStatusLight/")+FIRMWARE_VERSION);
            code=http.GET();
            elapsed=millis()-start;
            Diagnostics::tick();
            if(code<0)detail=HTTPClient::errorToString(code);
            else if(!secure&&code>=300&&code<400)detail="HTTP redirect (not followed)";
            else if(code>=300)detail="HTTP "+String(code);
            http.end();
        } else {
            elapsed=millis()-start;
            detail="Invalid URL or connection initialization";
        }
    };
    if(site.isHttps()){
        BearSSL::WiFiClientSecure client;
        client.setCertStore(&store);
        request(client,true);
    } else {
        WiFiClient client;
        request(client,false);
    }
    status.update(i,s,code,elapsed,detail,millis()-start);
}
