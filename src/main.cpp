#include <Arduino.h>
#include "ConfigManager.h"
#include "NetworkManager.h"
#include "SiteMonitor.h"
#include "StatusManager.h"
#include "LedController.h"
#include "WebManager.h"
#include "Diagnostics.h"
ConfigManager config;
NetworkManager network(config);
StatusManager status;
SiteMonitor monitor(config,status);
LedController leds;
WebManager web(config,network,monitor,status);
void setup(){ Diagnostics::begin();config.begin();leds.begin();monitor.begin();network.begin();web.begin(); }
void loop(){ Diagnostics::tick();static bool started=false; if(millis()>900)started=true; network.tick();web.tick();leds.tick(config.settings,status,network.connected(),network.apActive());if(!web.rebootPending() && !web.scanPending() && started)monitor.tick(network.connected());yield(); }
