#include "serial_commands.h"
#include <esp_log.h>
#include <string.h>
#include <stdio.h>
#include "audio_streamer.h"
#include "wifi_manager.h"
#include "fan_controller.h"

static const char* TAG = "SerialCommands";

SerialCommands& SerialCommands::GetInstance() {
    static SerialCommands instance;
    return instance;
}

esp_err_t SerialCommands::Init() {
    ESP_LOGI(TAG, "Initializing Serial Commands");
    
    command_count_ = 0;
    memset(commands_, 0, sizeof(commands_));
    
    // Create command queue
    command_queue_ = xQueueCreate(10, sizeof(char[64]));
    if (!command_queue_) {
        ESP_LOGE(TAG, "Failed to create command queue");
        return ESP_ERR_NO_MEM;
    }
    
    // Create command processing task
    BaseType_t ret = xTaskCreate(CommandTask, "serial_commands", 4096, this, 4, &command_task_handle_);
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create command task");
        vQueueDelete(command_queue_);
        return ESP_ERR_NO_MEM;
    }
    
    // Register built-in commands
    RegisterCommand("pause", [](const char* args) -> esp_err_t {
        AudioStreamer::GetInstance().PauseResume();
        printf("Audio paused/resumed\n");
        return ESP_OK;
    });
    
    RegisterCommand("stop", [](const char* args) -> esp_err_t {
        AudioStreamer::GetInstance().StopStreaming();
        printf("Audio stopped\n");
        return ESP_OK;
    });
    
    RegisterCommand("vol", [](const char* args) -> esp_err_t {
        if (args && strlen(args) > 0) {
            int vol = atoi(args);
            if (vol >= 0 && vol <= 21) {
                AudioStreamer::GetInstance().SetVolume(vol);
                printf("Volume set to: %d\n", vol);
            } else {
                printf("Volume range: 0-21\n");
            }
        } else {
            printf("Usage: vol <0-21>\n");
        }
        return ESP_OK;
    });
    
    RegisterCommand("radio", [](const char* args) -> esp_err_t {
        if (WiFiManager::GetInstance().IsConnected()) {
            const char* url = "http://stream.antennethueringen.de/live/aac-64/stream.antennethueringen.de/";
            AudioStreamer::GetInstance().StartStreaming(url);
            printf("Started streaming radio\n");
        } else {
            printf("WiFi not connected\n");
        }
        return ESP_OK;
    });
    
    RegisterCommand("wifi", [](const char* args) -> esp_err_t {
        // You can modify this to accept SSID and password as arguments
        const char* ssid = "vivox100";
        const char* password = "13828735339";
        WiFiManager::GetInstance().Connect(ssid, password);
        printf("Connecting to WiFi...\n");
        return ESP_OK;
    });
    
    RegisterCommand("scan", [](const char* args) -> esp_err_t {
        WiFiManager::GetInstance().ScanNetworks();
        return ESP_OK;
    });
    
    RegisterCommand("fan", [](const char* args) -> esp_err_t {
        if (!args || strlen(args) == 0) {
            printf("Usage: fan <on|off|auto>\n");
            return ESP_OK;
        }
        
        if (strcmp(args, "on") == 0) {
            FanController::GetInstance().SetMode(FanMode::ALWAYS_ON);
            printf("Fans set to always on\n");
        } else if (strcmp(args, "off") == 0) {
            FanController::GetInstance().SetMode(FanMode::ALWAYS_OFF);
            printf("Fans set to always off\n");
        } else if (strcmp(args, "auto") == 0) {
            FanController::GetInstance().SetMode(FanMode::AUTO);
            printf("Fans set to auto mode\n");
        } else {
            printf("Invalid fan mode. Use: on, off, or auto\n");
        }
        return ESP_OK;
    });
    
    RegisterCommand("help", [](const char* args) -> esp_err_t {
        printf("Available commands:\n");
        printf("  pause - pause/resume audio\n");
        printf("  stop - stop audio\n");
        printf("  vol <0-21> - set volume\n");
        printf("  radio - start radio streaming\n");
        printf("  wifi - connect to WiFi\n");
        printf("  scan - scan WiFi networks\n");
        printf("  fan <on|off|auto> - control fans\n");
        printf("  help - show this help\n");
        return ESP_OK;
    });
    
    ESP_LOGI(TAG, "Serial Commands initialized with %d commands", command_count_);
    return ESP_OK;
}

esp_err_t SerialCommands::RegisterCommand(const char* cmd, CommandCallback callback) {
    if (command_count_ >= MAX_COMMANDS) {
        ESP_LOGE(TAG, "Too many commands registered");
        return ESP_ERR_NO_MEM;
    }
    
    if (!cmd || !callback) {
        ESP_LOGE(TAG, "Invalid command or callback");
        return ESP_ERR_INVALID_ARG;
    }
    
    strncpy(commands_[command_count_].command, cmd, sizeof(commands_[command_count_].command) - 1);
    commands_[command_count_].callback = callback;
    command_count_++;
    
    ESP_LOGI(TAG, "Registered command: %s", cmd);
    return ESP_OK;
}

esp_err_t SerialCommands::ProcessCommand(const char* command) {
    if (!command) {
        return ESP_ERR_INVALID_ARG;
    }
    
    // Send command to queue for processing
    char cmd_buffer[64];
    strncpy(cmd_buffer, command, sizeof(cmd_buffer) - 1);
    cmd_buffer[sizeof(cmd_buffer) - 1] = '\0';
    
    BaseType_t ret = xQueueSend(command_queue_, cmd_buffer, pdMS_TO_TICKS(100));
    if (ret != pdPASS) {
        ESP_LOGW(TAG, "Command queue full, dropping command");
        return ESP_ERR_TIMEOUT;
    }
    
    return ESP_OK;
}

void SerialCommands::CommandTask(void* pvParameters) {
    SerialCommands* processor = static_cast<SerialCommands*>(pvParameters);
    char command[64];
    
    ESP_LOGI(TAG, "Command task started");
    
    while (1) {
        if (xQueueReceive(processor->command_queue_, command, portMAX_DELAY) == pdTRUE) {
            ESP_LOGI(TAG, "Processing command: %s", command);
            
            // Parse command and arguments
            char* space = strchr(command, ' ');
            char* args = nullptr;
            if (space) {
                *space = '\0';
                args = space + 1;
            }
            
            // Find and execute command
            bool found = false;
            for (int i = 0; i < processor->command_count_; i++) {
                if (strcmp(command, processor->commands_[i].command) == 0) {
                    processor->commands_[i].callback(args);
                    found = true;
                    break;
                }
            }
            
            if (!found) {
                printf("Unknown command: %s. Type 'help' for available commands.\n", command);
            }
        }
    }
}