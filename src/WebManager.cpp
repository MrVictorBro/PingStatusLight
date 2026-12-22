#include "WebManager.h"
#include "PslWebAssets.h"
#include "Diagnostics.h"
#include <ESP8266WiFi.h>
#include <ArduinoJson.h>
namespace { constexpr char REALM[]="PingStatusLight"; }
bool WebManager::auth(){
    if(server.authenticate(cfg.settings.adminUser.c_str(),cfg.settings.adminPassword.c_str()))return true;
    server.requestAuthentication(DIGEST_AUTH,REALM,"Authentication required");return false;
}
bool WebManager::authorizeWrite(){
    if(!auth())return false;
    if(server.header("X-PSL-Request")!="1"||!server.header("Content-Type").startsWith("application/json")){reply(403,"Invalid request");return false;}
    if(reboot){reply(409,"Restart pending");return false;}return true;
}
void WebManager::reply(int code,const String& message){ StaticJsonDocument<256> d;d["message"]=message;String out;serializeJson(d,out);server.send(code,"application/json",out); }
void WebManager::embedded(const uint8_t* data, size_t size, PGM_P mime){
    if(!auth())return;
    server.sendHeader("Cache-Control","no-store");
    server.send_P(200,mime,reinterpret_cast<PGM_P>(data),size);
}
void WebManager::getConfig(){
    if(!auth())return;
    DynamicJsonDocument doc(12288);cfg.encode(doc.to<JsonObject>(),false);if(doc.overflowed()){reply(500,"Insufficient memory");return;}
    String data;serializeJson(doc,data);server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",data);
}
void WebManager::saveConfig(){
    if(!authorizeWrite())return;
    const String& body=server.arg("plain");if(body.length()>16384){reply(413,"Request too large");return;}
    Settings candidate;
    { DynamicJsonDocument doc(12288);if(deserializeJson(doc,body)){reply(400,"Invalid JSON");return;}
    String error;if(!cfg.decode(doc.as<JsonObjectConst>(),candidate,error)){reply(400,error);return;} }
    bool restart=candidate.ssid!=cfg.settings.ssid||candidate.password!=cfg.settings.password||candidate.hostname!=cfg.settings.hostname||candidate.adminUser!=cfg.settings.adminUser||candidate.adminPassword!=cfg.settings.adminPassword;
    if(!cfg.save(candidate)){reply(500,"Could not save settings");return;}
    monitor.restart();reply(200,restart?"Saved. Device will restart.":"Saved");if(restart)scheduleReboot();
}
void WebManager::getStatus(){
    if(!auth())return;
    const uint32_t heap=ESP.getFreeHeap(), maxBlock=ESP.getMaxFreeBlockSize();
    const uint8_t fragmentation=ESP.getHeapFragmentation();
    const uint8_t count=cfg.settings.siteCount;
    size_t capacity=JSON_OBJECT_SIZE(22)+JSON_ARRAY_SIZE(count)+count*JSON_OBJECT_SIZE(12)+512;
    for(uint8_t i=0;i<count;++i)capacity+=cfg.settings.sites[i].name.length()+status.results[i].detail.length()+2;
    DynamicJsonDocument d(capacity);d["version"]=FIRMWARE_VERSION;d["wifi"]=net.connected();d["ap"]=net.apActive();d["ap_name"]=net.apName();d["ip"]=net.connected()?WiFi.localIP().toString():WiFi.softAPIP().toString();d["rssi"]=net.connected()?WiFi.RSSI():0;
    d["tls_ready"]=monitor.ready();d["certs_ready"]=monitor.certsReady();d["fs_ready"]=cfg.mounted;d["config_error"]=cfg.configError;d["heap"]=heap;
    d["uptime_sec"]=Diagnostics::uptimeSeconds();d["boot_count"]=Diagnostics::boots();d["rtc_ok"]=Diagnostics::rtcAvailable();
    d["reset_reason"]=ESP.getResetReason();d["reset_info"]=ESP.getResetInfo();d["min_heap"]=Diagnostics::minHeap();
    d["refresh_pending"]=monitor.refreshPending();
    d["max_free_block"]=maxBlock;d["heap_fragmentation"]=fragmentation;d["cpu_mhz"]=ESP.getCpuFreqMHz();
    auto list=d.createNestedArray("sites");for(uint8_t i=0;i<cfg.settings.siteCount;++i){const auto& t=cfg.settings.sites[i];const auto& r=status.results[i];auto o=list.createNestedObject();o["led"]=t.led;o["name"]=t.name;o["enabled"]=t.enabled;o["state"]=!t.enabled?"DISABLED":!net.connected()?"NO WIFI":StatusManager::label(r.state);o["checked"]=r.checked;o["code"]=r.code;o["ms"]=r.elapsed;o["total_ms"]=r.totalMs;o["protocol"]=t.protocol();o["detail"]=r.detail;o["failures"]=r.failures;if(r.checked)o["age_sec"]=(millis()-r.checkedAt)/1000;}
    if(d.overflowed()){reply(500,"Insufficient memory");return;}String out;serializeJson(d,out);server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",out);
}
void WebManager::refreshSites(){
    if(!authorizeWrite())return;
    if(!net.connected()){reply(503,"Wi-Fi not connected");return;}
    if(!monitor.requestRefresh()){reply(409,"No enabled resources");return;}
    reply(202,"Resource check queued");
}
void WebManager::startScan(){
    if(!authorizeWrite())return;
    if(WiFi.scanComplete()!=WIFI_SCAN_RUNNING){
        WiFi.scanDelete();
        if(WiFi.scanNetworks(true,false)==WIFI_SCAN_FAILED){scanRequested=false;reply(503,"Wi-Fi scan failed");return;}
    }
    scanRequested=true;scanAt=millis();reply(202,"Scanning");
}
void WebManager::getScan(){
    if(!auth())return;
    if(!scanRequested){reply(409,"Wi-Fi scan not started");return;}
    const int count=WiFi.scanComplete();
    server.sendHeader("Cache-Control","no-store");
    if(count==WIFI_SCAN_RUNNING){server.send(200,"application/json","{\"scanning\":true}");return;}
    if(count<0){scanRequested=false;WiFi.scanDelete();reply(503,"Wi-Fi scan failed");return;}
    // Bound the JSON allocation: return up to 32 strongest visible access points.
    uint8_t order[256];
    const int limit=count>256?256:count;
    for(int i=0;i<limit;++i)order[i]=i;
    for(int i=0;i<limit;++i)for(int j=i+1;j<limit;++j)if(WiFi.RSSI(order[j])>WiFi.RSSI(order[i])){uint8_t t=order[i];order[i]=order[j];order[j]=t;}
    DynamicJsonDocument d(6144);d["scanning"]=false;auto list=d.createNestedArray("networks");
    for(int i=0;i<limit&&list.size()<32;++i){
        const uint8_t index=order[i];const String ssid=WiFi.SSID(index);if(ssid.isEmpty())continue;
        const bool open=WiFi.encryptionType(index)==ENC_TYPE_NONE;
        bool duplicate=false;for(JsonObjectConst n:list){if(n["ssid"].as<String>()==ssid&&n["open"].as<bool>()==open){duplicate=true;break;}}
        if(duplicate)continue;
        auto n=list.createNestedObject();n["ssid"]=ssid;n["rssi"]=WiFi.RSSI(index);n["open"]=open;
    }
    scanRequested=false;WiFi.scanDelete();
    if(d.overflowed()){reply(500,"Insufficient memory");return;}
    String out;serializeJson(d,out);server.send(200,"application/json",out);
}
void WebManager::scheduleReboot(){reboot=true;rebootAt=millis();}
void WebManager::factoryReset(){if(!authorizeWrite())return;if(!cfg.reset()){reply(500,"Reset failed");return;}reply(200,"Factory settings restored. Restarting.");scheduleReboot();}
void WebManager::begin(){
    server.collectHeaders("X-PSL-Request", "Content-Type");
    server.on("/",HTTP_GET,[this]{embedded(WEB_INDEX,sizeof(WEB_INDEX),PSTR("text/html; charset=utf-8"));});
    server.on("/style.css",HTTP_GET,[this]{embedded(WEB_STYLE,sizeof(WEB_STYLE),PSTR("text/css; charset=utf-8"));});
    server.on("/app.js",HTTP_GET,[this]{embedded(WEB_APP,sizeof(WEB_APP),PSTR("application/javascript; charset=utf-8"));});
    server.on("/api/config",HTTP_GET,[this]{getConfig();});server.on("/api/config",HTTP_POST,[this]{saveConfig();});server.on("/api/status",HTTP_GET,[this]{getStatus();});server.on("/api/reset",HTTP_POST,[this]{factoryReset();});
    server.on("/api/refresh",HTTP_POST,[this]{refreshSites();});
    server.on("/api/wifi/scan",HTTP_POST,[this]{startScan();});
    server.on("/api/wifi/scan",HTTP_GET,[this]{getScan();});
    server.onNotFound([this]{if(net.apActive()&&server.method()==HTTP_GET&&!server.uri().startsWith("/api/")){server.sendHeader("Location","http://192.168.4.1/",true);server.send(302,"text/plain","");}else reply(404,"Not found");});server.begin();
}
void WebManager::tick(){server.handleClient();if(scanRequested&&millis()-scanAt>=30000&&WiFi.scanComplete()!=WIFI_SCAN_RUNNING){WiFi.scanDelete();scanRequested=false;}if(reboot&&millis()-rebootAt>=1500)ESP.restart();}
