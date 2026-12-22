#include "LedController.h"
void LedController::begin(){ strip.begin();strip.clear();strip.show();started=millis(); }
void LedController::tick(const Settings& s,const StatusManager& status,bool connected,bool ap){
    uint32_t now=millis();if(now-last<100)return;last=now;
    strip.setBrightness((uint16_t(s.brightness)*255)/100);strip.clear();
    if(now-started<900){uint32_t c=now-started<300?0xFF0000:now-started<600?0xFFFF00:0x00FF00;for(uint8_t i=0;i<s.ledCount;++i)strip.setPixelColor(i,c);}
    else if(!connected){uint32_t c=ap?((now/500)%2?0x8000FF:0):0x8000FF;for(uint8_t i=0;i<s.ledCount;++i)strip.setPixelColor(i,c);}
    else for(uint8_t i=0;i<s.siteCount;++i){const auto& t=s.sites[i];if(!t.enabled)continue;uint32_t c=0x0000FF;switch(status.results[i].state){case SiteState::Online:c=s.onlineColor;break;case SiteState::Warning:c=s.warningColor;break;case SiteState::Offline:c=s.offlineColor;break;default:break;}strip.setPixelColor(t.led-1,c);}
    strip.show();
}
