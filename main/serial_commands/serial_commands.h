#pragma once

#include <esp_err.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

class SerialCommands {
public:
    static SerialCommands& GetInstance();
    
    esp_err_t Init();
    esp_err_t ProcessCommand(const char* command);
    
    // Command callbacks
    typedef esp_err_t (*CommandCallback)(const char* args);
    esp_err_t RegisterCommand(const char* cmd, CommandCallback callback);
    
private:
    SerialCommands() = default;
    ~SerialCommands() = default;
    
    static void CommandTask(void* pvParameters);
    
    struct CommandEntry {
        char command[32];
        CommandCallback callback;
    };
    
    static const int MAX_COMMANDS = 20;
    CommandEntry commands_[MAX_COMMANDS];
    int command_count_;
    TaskHandle_t command_task_handle_;
    QueueHandle_t command_queue_;
};