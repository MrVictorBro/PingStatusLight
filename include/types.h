#pragma once
#include "config.h"
enum class SiteState : uint8_t { Pending, Online, Warning, Offline };
struct Site {
    uint8_t led = 1;
    String name, url;
    bool enabled = true;
    bool isHttps() const { return url.startsWith("https://"); }
    bool isHttp() const { return url.startsWith("http://"); }
    bool isPing() const { return !isHttps() && !isHttp(); }
    const char* protocol() const { return isHttps() ? "HTTPS" : isHttp() ? "HTTP" : "ICMP"; }
};
struct SiteResult {
    SiteState state = SiteState::Pending;
    uint8_t failures = 0, successes = 0;
    int code = 0;
    uint32_t elapsed = 0, checkedAt = 0, totalMs = 0;
    String detail;
    bool checked = false;
};
struct Settings {
    String ssid, password, hostname = DEFAULT_HOST;
    String adminUser = DEFAULT_USER, adminPassword;
    uint8_t ledCount = 8, brightness = 30, siteCount = 0;
    uint16_t intervalSec = 30, timeoutMs = 5000, slowMs = 2000;
    uint8_t failureThreshold = 3, recoveryThreshold = 1;
    uint32_t onlineColor = 0x00FF00, warningColor = 0xFFFF00, offlineColor = 0xFF0000;
    Site sites[MAX_LEDS];
};
