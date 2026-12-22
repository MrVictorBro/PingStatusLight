#pragma once
#include "types.h"
#include <ArduinoJson.h>
class ConfigManager {
public:
    Settings settings;
    bool begin();
    bool save(const Settings& candidate);
    bool decode(JsonObjectConst root, Settings& out, String& error) const;
    void encode(JsonObject root, bool secrets) const;
    bool reset();
    bool mounted = false, configError = false;
    String defaultPassword() const;
private:
    void defaults();
};
