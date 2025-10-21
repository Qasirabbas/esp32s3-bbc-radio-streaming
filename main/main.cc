#include <esp_log.h>
#include <esp_err.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <driver/gpio.h>
#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <string.h>
#include <stdio.h>

#include "audio_streamer.h"
#include "wifi_manager.h"
#include "serial_commands.h"

#define TAG "main"

#define I2S_BCLK_PIN 15
#define I2S_LRCK_PIN 16
#define I2S_DOUT_PIN 17
#define PLAY_INTERVAL_MS 30000

const char* WIFI_SSID = "V9";
const char* WIFI_PASSWORD = "your_wifi_password";
const char* AUDIO_STREAM_URL = "http://stream.live.vc.bbcmedia.co.uk/bbc_world_service";

static void AutoPlayTask(void* pvParameters) {
    ESP_LOGI(TAG, "Auto play task started");
    
    TickType_t last_play_time = 0;
    const TickType_t play_interval = pdMS_TO_TICKS(PLAY_INTERVAL_MS);
    
    while (1) {
        TickType_t current_time = xTaskGetTickCount();
        
        if (current_time - last_play_time >= play_interval) {
            if (WiFiManager::GetInstance().IsConnected()) {
                if (!AudioStreamer::GetInstance().IsRunning()) {
                    ESP_LOGI(TAG, "Starting auto play...");
                    AudioStreamer::GetInstance().StartStreaming(AUDIO_STREAM_URL);
                    last_play_time = current_time;
                } else {
                    ESP_LOGI(TAG, "Audio already playing, skipping auto play");
                    last_play_time = current_time;
                }
            } else {
                ESP_LOGI(TAG, "WiFi not connected, attempting to reconnect...");
                esp_err_t ret = WiFiManager::GetInstance().Connect(WIFI_SSID, WIFI_PASSWORD);
                if (ret != ESP_OK) {
                    ESP_LOGW(TAG, "Failed to reconnect to WiFi: %s", esp_err_to_name(ret));
                }
                last_play_time = current_time;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void SerialInputTask(void* pvParameters) {
    ESP_LOGI(TAG, "Serial input task started");
    
    char input_buffer[128];
    int buffer_index = 0;
    
    while (1) {
        int c = getchar();
        if (c != EOF) {
            if (c == '\n' || c == '\r') {
                if (buffer_index > 0) {
                    input_buffer[buffer_index] = '\0';
                    SerialCommands::GetInstance().ProcessCommand(input_buffer);
                    buffer_index = 0;
                }
            } else if (c == '\b' || c == 127) {
                if (buffer_index > 0) {
                    buffer_index--;
                    printf("\b \b");
                }
            } else if (buffer_index < sizeof(input_buffer) - 1) {
                input_buffer[buffer_index++] = c;
                putchar(c);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "=== ESP32-S3 Audio Streaming System ===");
    ESP_LOGI(TAG, "Starting application...");
    
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "Erasing NVS flash to fix corruption");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "Initializing components...");
    
    ESP_ERROR_CHECK(WiFiManager::GetInstance().Init());
    ESP_LOGI(TAG, "Clearing old WiFi configuration...");
    WiFiManager::GetInstance().ClearWiFiConfig();
    
    ESP_ERROR_CHECK(AudioStreamer::GetInstance().Init());
    ESP_ERROR_CHECK(AudioStreamer::GetInstance().SetI2SPins(I2S_BCLK_PIN, I2S_LRCK_PIN, I2S_DOUT_PIN));
    AudioStreamer::GetInstance().SetVolume(70);
    
    ESP_ERROR_CHECK(SerialCommands::GetInstance().Init());
    
    ESP_LOGI(TAG, "All components initialized successfully");
    
    ESP_LOGI(TAG, "System Configuration:");
    ESP_LOGI(TAG, "  I2S Pins: BCLK=%d, LRCK=%d, DOUT=%d", I2S_BCLK_PIN, I2S_LRCK_PIN, I2S_DOUT_PIN);
    ESP_LOGI(TAG, "  Play Interval: %d seconds", PLAY_INTERVAL_MS / 1000);
    ESP_LOGI(TAG, "  WiFi SSID: %s", WIFI_SSID);
    
    ESP_LOGI(TAG, "Scanning WiFi networks...");
    WiFiManager::GetInstance().ScanNetworks();
    
    ESP_LOGI(TAG, "Connecting to WiFi...");
    WiFiManager::GetInstance().Connect(WIFI_SSID, WIFI_PASSWORD);
    
    xTaskCreate(AutoPlayTask, "auto_play", 4096, nullptr, 3, nullptr);
    xTaskCreate(SerialInputTask, "serial_input", 4096, nullptr, 2, nullptr);
    
    ESP_LOGI(TAG, "Application started successfully!");
    ESP_LOGI(TAG, "Type 'help' for available commands");
    
    if (WiFiManager::GetInstance().IsConnected()) {
        ESP_LOGI(TAG, "WiFi connected, starting first playback...");
        AudioStreamer::GetInstance().StartStreaming(AUDIO_STREAM_URL);
    }
}