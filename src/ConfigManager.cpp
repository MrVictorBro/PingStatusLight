#include "ConfigManager.h"
#include <LittleFS.h>
#include <flash_hal.h>
#include <ESP8266WiFi.h>
#include <ctype.h>
#include <utility>
namespace {
// Format only a fully erased filesystem partition on first boot.
// A nonempty or unreadable partition is never erased automatically.
bool filesystemIsBlank() {
    const uint32_t start = FS_PHYS_ADDR;
    const uint32_t size = FS_PHYS_SIZE;
    uint32_t buffer[128];
    if (!size || size % sizeof(buffer) || start > ESP.getFlashChipRealSize() ||
        size > ESP.getFlashChipRealSize() - start) return false;
    for (uint32_t offset = 0; offset < size; offset += sizeof(buffer)) {
        if (!ESP.flashRead(start + offset, buffer, sizeof(buffer))) return false;
        for (uint32_t word : buffer) if (word != 0xFFFFFFFFUL) return false;
        if ((offset & 4095U) == 0) yield();
    }
    return true;
}
bool bounded(JsonVariantConst v, unsigned low, unsigned high) {
    return v.is<unsigned>() && v.as<unsigned>() >= low && v.as<unsigned>() <= high;
}
bool textOk(const String& s, size_t max, bool empty = true) {
    if ((!empty && !s.length()) || s.length() > max) return false;
    for (size_t i=0;i<s.length();++i) if (static_cast<uint8_t>(s[i]) < 32 || s[i] == 127) return false;
    return true;
}
bool hostOk(const String& s) {
    if (!textOk(s, 32, false) || s[0]=='-' || s[s.length()-1]=='-') return false;
    for (char c : s) if (!isalnum(static_cast<unsigned char>(c)) && c!='-') return false;
    return true;
}
void writeSettings(JsonObject r, const Settings& s, bool secrets) {
    r["schema_version"] = 1;
    auto n = r.createNestedObject("network"); n["ssid"]=s.ssid; n["hostname"]=s.hostname;
    if (secrets) n["password"]=s.password;
    auto a = r.createNestedObject("admin"); a["username"]=s.adminUser;
    if (secrets) a["password"]=s.adminPassword;
    auto l = r.createNestedObject("led"); l["count"]=s.ledCount; l["brightness"]=s.brightness;
    l["online_color"]=s.onlineColor; l["warning_color"]=s.warningColor; l["offline_color"]=s.offlineColor;
    auto m = r.createNestedObject("monitoring"); m["interval_sec"]=s.intervalSec; m["timeout_ms"]=s.timeoutMs;
    m["slow_response_ms"]=s.slowMs; m["failure_threshold"]=s.failureThreshold; m["recovery_threshold"]=s.recoveryThreshold;
    auto sites = r.createNestedArray("sites");
    for (uint8_t i=0;i<s.siteCount;++i) {
        auto o=sites.createNestedObject(); const auto& t=s.sites[i];
        o["name"]=t.name; o["url"]=t.url; o["led"]=t.led; o["enabled"]=t.enabled;
    }
}
}
String ConfigManager::defaultPassword() const {
    return String(AP_PASSWORD);
}
void ConfigManager::defaults() { settings=Settings{}; settings.adminPassword=defaultPassword(); }
bool ConfigManager::begin() {
    defaults(); LittleFSConfig fsConfig; fsConfig.setAutoFormat(false); LittleFS.setConfig(fsConfig);
    mounted=LittleFS.begin();
    if (!mounted && filesystemIsBlank()) {
        if (LittleFS.format()) mounted=LittleFS.begin();
    }
    if (!mounted) return false;
    if (!LittleFS.exists(CONFIG_PATH) && LittleFS.exists("/config.bak")) LittleFS.rename("/config.bak",CONFIG_PATH);
    if (!LittleFS.exists(CONFIG_PATH)) return true;
    {
        File f=LittleFS.open(CONFIG_PATH,"r"); DynamicJsonDocument doc(12288); String error;
        if (!f || f.size()>16384 || deserializeJson(doc,f) || !decode(doc.as<JsonObjectConst>(),settings,error)) {
            defaults(); configError=true; return false;
        }
    }
    // Migrate only the previous factory password; preserve custom credentials.
    char legacyPassword[20];
    snprintf(legacyPassword,sizeof(legacyPassword),"PSL-%06X",static_cast<unsigned>(ESP.getChipId()));
    if (settings.adminPassword == legacyPassword && settings.adminPassword != AP_PASSWORD) {
        settings.adminPassword = defaultPassword();
        if (!save(settings)) { configError=true; return false; }
    }
    return true;
}
void ConfigManager::encode(JsonObject root, bool secrets) const { writeSettings(root,settings,secrets); }
bool ConfigManager::decode(JsonObjectConst r, Settings& out, String& e) const {
    if (r["schema_version"].as<int>() != 1) { e="Unsupported schema"; return false; }
    auto n=r["network"].as<JsonObjectConst>(); auto a=r["admin"].as<JsonObjectConst>();
    auto l=r["led"].as<JsonObjectConst>(); auto m=r["monitoring"].as<JsonObjectConst>();
    auto arr=r["sites"].as<JsonArrayConst>();
    if(n.isNull()||a.isNull()||l.isNull()||m.isNull()||arr.isNull()||arr.size()>MAX_LEDS) { e="Invalid configuration"; return false; }
    Settings s; s.ssid=n["ssid"]|""; s.hostname=n["hostname"]|""; s.adminUser=a["username"]|"";
    s.password=n.containsKey("password") ? n["password"].as<String>() : settings.password;
    s.adminPassword=a.containsKey("password") ? a["password"].as<String>() : settings.adminPassword;
    if (!textOk(s.ssid,32)||!textOk(s.password,63)||(s.password.length() && s.password.length()<8)||!hostOk(s.hostname)||
        !textOk(s.adminUser,32,false)||s.adminUser.indexOf(':')>=0||!textOk(s.adminPassword,64,false)||s.adminPassword.length()<8) { e="Invalid network or admin settings"; return false; }
    if (!bounded(l["count"],1,MAX_LEDS)||!bounded(l["brightness"],1,100)||!bounded(l["online_color"],0,0xFFFFFF)||
        !bounded(l["warning_color"],0,0xFFFFFF)||!bounded(l["offline_color"],0,0xFFFFFF)||
        !bounded(m["interval_sec"],5,3600)||!bounded(m["timeout_ms"],1000,15000)||!bounded(m["slow_response_ms"],100,15000)||
        !bounded(m["failure_threshold"],1,10)||!bounded(m["recovery_threshold"],1,10)) { e="Invalid LED or monitoring values"; return false; }
    // Keep legacy color fields compatible, but use the fixed defaults in Settings.
    s.ledCount=l["count"]; s.brightness=l["brightness"];
    s.intervalSec=m["interval_sec"]; s.timeoutMs=m["timeout_ms"]; s.slowMs=m["slow_response_ms"]; s.failureThreshold=m["failure_threshold"]; s.recoveryThreshold=m["recovery_threshold"];
    if(s.slowMs>s.timeoutMs) {e="Slow threshold exceeds timeout";return false;}
    bool used[MAX_LEDS]={};
    for (JsonObjectConst o:arr) {
        if(!bounded(o["led"],1,s.ledCount)||!o["enabled"].is<bool>()) { e="Invalid site LED"; return false; }
        auto& t=s.sites[s.siteCount++]; t.led=o["led"]; t.name=o["name"]|""; t.url=o["url"]|""; t.enabled=o["enabled"];
        if(used[t.led-1]||!textOk(t.name,48,false)||!textOk(t.url,256,false)||t.url.indexOf(' ')>=0) {e="Invalid target, site name or duplicate LED";return false;}
        if (t.isPing()) {
            IPAddress ip;
            if (t.url.indexOf(':')>=0 || !ip.fromString(t.url.c_str()) || ip.toString()!=t.url || ip[0]==0 || ip[0]>=224) {
                e="Invalid IPv4 address";return false;
            }
        } else {
            String authority=t.url.substring(t.isHttps()?8:7);
            int end=authority.indexOf('/'); int query=authority.indexOf('?');
            if(query>=0 && (end<0 || query<end))end=query;
            if(end>=0)authority.remove(end);
            if (!authority.length()||authority[0]==':'||authority.indexOf('@')>=0) {e="Invalid HTTP host";return false;}
        }
        used[t.led-1]=true;
    }
    out=std::move(s); return true;
}
bool ConfigManager::save(const Settings& candidate) {
    if (!mounted) return false;
    DynamicJsonDocument doc(12288); writeSettings(doc.to<JsonObject>(),candidate,true); if(doc.overflowed()) return false;
    File f=LittleFS.open("/config.tmp","w"); if(!f) return false;
    size_t expected=measureJson(doc), actual=serializeJson(doc,f); f.close();
    if(actual!=expected) {LittleFS.remove("/config.tmp");return false;}
    LittleFS.remove("/config.bak");
    if(LittleFS.exists(CONFIG_PATH)&&!LittleFS.rename(CONFIG_PATH,"/config.bak")) return false;
    if(!LittleFS.rename("/config.tmp",CONFIG_PATH)) {LittleFS.rename("/config.bak",CONFIG_PATH);return false;}
    LittleFS.remove("/config.bak"); settings=candidate; configError=false; return true;
}
bool ConfigManager::reset() { if(!mounted)return false; Settings s; s.adminPassword=defaultPassword(); return save(s); }
