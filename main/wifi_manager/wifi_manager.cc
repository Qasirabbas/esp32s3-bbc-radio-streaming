#include "wifi_manager.h"
#include <esp_log.h>
#include <esp_wifi.h>
#include <esp_event.h>
#include <nvs.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char* TAG = "WiFiManager";

WiFiManager& WiFiManager::GetInstance() {
    static WiFiManager instance;
    return instance;
}

esp_err_t WiFiManager::Init() {
    ESP_LOGI(TAG, "Initializing WiFi Manager");
    
    auto_reconnect_ = true;
    is_connected_ = false;
    current_ssid_ = nullptr;
    current_password_ = nullptr;
    
    // Initialize TCP/IP adapter
    ESP_ERROR_CHECK(esp_netif_init());
    // Note: Event loop is already created in main.cc, so we don't create it again
    
    // Initialize WiFi
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    // Register event handlers
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &WiFiEventHandler, this));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &WiFiEventHandler, this));
    
    // Set WiFi mode to station
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    ESP_LOGI(TAG, "WiFi Manager initialized");
    return ESP_OK;
}

esp_err_t WiFiManager::Connect(const char* ssid, const char* password) {
    if (!ssid) {
        ESP_LOGE(TAG, "SSID cannot be null");
        return ESP_ERR_INVALID_ARG;
    }
    
    ESP_LOGI(TAG, "Connecting to WiFi: %s", ssid);
    ESP_LOGI(TAG, "Password provided: %s", password ? "Yes" : "No");
    
    // Store credentials
    if (current_ssid_) free(current_ssid_);
    if (current_password_) free(current_password_);
    
    current_ssid_ = strdup(ssid);
    current_password_ = password ? strdup(password) : nullptr;
    
    // Check if WiFi is already connecting or connected
    wifi_ap_record_t ap_info;
    esp_err_t ret = esp_wifi_sta_get_ap_info(&ap_info);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "WiFi already connected to: %s", ap_info.ssid);
        // Check if we're connected to the desired network
        if (strcmp((char*)ap_info.ssid, ssid) == 0) {
            ESP_LOGI(TAG, "Already connected to desired network: %s", ssid);
            is_connected_ = true;
            return ESP_OK;
        } else {
            ESP_LOGI(TAG, "Connected to different network, disconnecting...");
            esp_wifi_disconnect();
            vTaskDelay(pdMS_TO_TICKS(500));
        }
    }
    
    // Disconnect first if needed
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(100)); // Wait for disconnect to complete
    
    // Configure WiFi
    wifi_config_t wifi_config = {};
    strncpy((char*)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1);
    if (password) {
        strncpy((char*)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1);
    }
    
    ret = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set WiFi config: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ret = esp_wifi_connect();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to connect to WiFi: %s", esp_err_to_name(ret));
        return ret;
    }
    
    return ESP_OK;
}

esp_err_t WiFiManager::Disconnect() {
    ESP_LOGI(TAG, "Disconnecting from WiFi");
    esp_err_t ret = esp_wifi_disconnect();
    is_connected_ = false;
    return ret;
}

bool WiFiManager::IsConnected() {
    return is_connected_;
}

esp_err_t WiFiManager::ScanNetworks() {
    ESP_LOGI(TAG, "Starting WiFi scan...");
    
    wifi_scan_config_t scan_config = {};
    scan_config.ssid = nullptr;
    scan_config.bssid = nullptr;
    scan_config.channel = 0;
    scan_config.show_hidden = true;
    scan_config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    scan_config.scan_time.active.min = 100;
    scan_config.scan_time.active.max = 300;
    
    esp_err_t ret = esp_wifi_scan_start(&scan_config, false);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start scan: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // Wait for scan to complete
    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    
    if (ap_count == 0) {
        ESP_LOGI(TAG, "No networks found");
        return ESP_OK;
    }
    
    wifi_ap_record_t* ap_records = (wifi_ap_record_t*)malloc(sizeof(wifi_ap_record_t) * ap_count);
    if (!ap_records) {
        ESP_LOGE(TAG, "Failed to allocate memory for scan results");
        return ESP_ERR_NO_MEM;
    }
    
    ret = esp_wifi_scan_get_ap_records(&ap_count, ap_records);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get scan results: %s", esp_err_to_name(ret));
        free(ap_records);
        return ret;
    }
    
    ESP_LOGI(TAG, "Found %d networks:", ap_count);
    ESP_LOGI(TAG, "No. | SSID                     | RSSI | Auth");
    ESP_LOGI(TAG, "----|--------------------------|------|-----");
    
    for (int i = 0; i < ap_count; i++) {
        const char* auth = (ap_records[i].authmode == WIFI_AUTH_OPEN) ? "Open" : "Secured";
        ESP_LOGI(TAG, "%2d  | %-24s | %4d | %s", 
                 i + 1, ap_records[i].ssid, ap_records[i].rssi, auth);
    }
    
    free(ap_records);
    return ESP_OK;
}

esp_err_t WiFiManager::SetAutoReconnect(bool enable) {
    auto_reconnect_ = enable;
    ESP_LOGI(TAG, "Auto-reconnect %s", enable ? "enabled" : "disabled");
    return ESP_OK;
}

esp_err_t WiFiManager::ClearWiFiConfig() {
    ESP_LOGI(TAG, "Clearing WiFi configuration from NVS");
    
    // Disconnect first
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(100));
    
    // Clear WiFi configuration
    wifi_config_t wifi_config = {};
    esp_err_t ret = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to clear WiFi config: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // Clear NVS WiFi data
    nvs_handle_t nvs_handle;
    ret = nvs_open("nvs.net80211", NVS_READWRITE, &nvs_handle);
    if (ret == ESP_OK) {
        nvs_erase_all(nvs_handle);
        nvs_commit(nvs_handle);
        nvs_close(nvs_handle);
        ESP_LOGI(TAG, "Cleared NVS WiFi data");
    }
    
    ret = nvs_open("nvs.wifi", NVS_READWRITE, &nvs_handle);
    if (ret == ESP_OK) {
        nvs_erase_all(nvs_handle);
        nvs_commit(nvs_handle);
        nvs_close(nvs_handle);
        ESP_LOGI(TAG, "Cleared NVS WiFi config");
    }
    
    is_connected_ = false;
    ESP_LOGI(TAG, "WiFi configuration cleared");
    return ESP_OK;
}

void WiFiManager::WiFiEventHandler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    WiFiManager* manager = static_cast<WiFiManager*>(arg);
    
    if (event_base == WIFI_EVENT) {
        switch (event_id) {
            case WIFI_EVENT_STA_START:
                ESP_LOGI(TAG, "WiFi station started");
                break;
                
            case WIFI_EVENT_STA_CONNECTED: {
                wifi_event_sta_connected_t* event = (wifi_event_sta_connected_t*)event_data;
                ESP_LOGI(TAG, "Connected to AP: %s", event->ssid);
                break;
            }
            
            case WIFI_EVENT_STA_DISCONNECTED: {
                wifi_event_sta_disconnected_t* event = (wifi_event_sta_disconnected_t*)event_data;
                ESP_LOGI(TAG, "Disconnected from AP: %s, reason: %d", event->ssid, event->reason);
                manager->is_connected_ = false;
                
                if (manager->auto_reconnect_ && manager->current_ssid_) {
                    ESP_LOGI(TAG, "Attempting to reconnect...");
                    esp_wifi_connect();
                }
                break;
            }
            
            case WIFI_EVENT_SCAN_DONE:
                ESP_LOGI(TAG, "WiFi scan completed");
                break;
                
            default:
                break;
        }
    } else if (event_base == IP_EVENT) {
        switch (event_id) {
            case IP_EVENT_STA_GOT_IP: {
                ip_event_got_ip_t* event = (ip_event_got_ip_t*)event_data;
                ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
                ESP_LOGI(TAG, "Netmask: " IPSTR, IP2STR(&event->ip_info.netmask));
                ESP_LOGI(TAG, "Gateway: " IPSTR, IP2STR(&event->ip_info.gw));
                manager->is_connected_ = true;
                break;
            }
            
            default:
                break;
        }
    }
}