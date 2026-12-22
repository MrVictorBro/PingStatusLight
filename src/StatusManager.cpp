#include "StatusManager.h"
void StatusManager::reset() { for(auto& r:results)r=SiteResult{}; }
const char* StatusManager::label(SiteState s) {
    switch(s){case SiteState::Online:return "ONLINE";case SiteState::Warning:return "WARNING";case SiteState::Offline:return "OFFLINE";default:return "PENDING";}
}
void StatusManager::update(uint8_t i,const Settings& s,int code,uint32_t elapsed,const String& detail,uint32_t totalMs) {
    auto& r=results[i]; r.code=code;r.elapsed=elapsed;r.totalMs=totalMs;r.detail=detail;r.checkedAt=millis();r.checked=true;
    const auto& site = s.sites[i];
    // Authentication and access denial are explicit failures of the web resource.
    if (!site.isPing() && (code == 401 || code == 403)) {
        r.successes = 0;
        if (r.failures < 255) ++r.failures;
        r.state = SiteState::Offline;
        return;
    }
    const bool reachable = site.isPing() ? code == 1 : (code >= 200 && code < 400);
    if(reachable) {
        r.failures=0;if(r.successes<255)++r.successes;
        if(r.state==SiteState::Offline && r.successes<s.recoveryThreshold)return;
        r.state=elapsed>s.slowMs?SiteState::Warning:SiteState::Online;
    } else {
        r.successes=0;if(r.failures<255)++r.failures;
        r.state=r.state==SiteState::Offline||r.failures>=s.failureThreshold?SiteState::Offline:SiteState::Warning;
    }
}
