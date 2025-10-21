#pragma once

#include <esp_err.h>
#include <esp_wifi.h>
#include <esp_event.h>

class WiFiManager {
public:
    static WiFiManager& GetInstance();
    
    esp_err_t Init();
    esp_err_t Connect(const char* ssid, const char* password);
    esp_err_t Disconnect();
    bool IsConnected();
    esp_err_t ScanNetworks();
    esp_err_t SetAutoReconnect(bool enable);
    esp_err_t ClearWiFiConfig();
    
    // Event callbacks
    static void WiFiEventHandler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data);
    
private:
    WiFiManager() = default;
    ~WiFiManager() = default;
    
    bool auto_reconnect_;
    bool is_connected_;
    char* current_ssid_;
    char* current_password_;
};