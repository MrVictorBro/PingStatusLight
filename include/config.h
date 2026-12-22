#pragma once
#include <Arduino.h>
constexpr char FIRMWARE_VERSION[] = "1.0.12";
constexpr uint8_t LED_PIN = D2;
constexpr uint8_t MAX_LEDS = 32;
constexpr uint32_t WIFI_CONNECT_MS = 30000;
constexpr uint32_t WIFI_RETRY_MS = 30000;
constexpr char AP_SSID[] = "PingStatusLight";
constexpr char AP_PASSWORD[] = "12341234";
constexpr bool AP_APPEND_CHIP_ID = true;
constexpr char DEFAULT_HOST[] = "pingstatuslight";
constexpr char DEFAULT_USER[] = "admin";
constexpr char CONFIG_PATH[] = "/config.json";
