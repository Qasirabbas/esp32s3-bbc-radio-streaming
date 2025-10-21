#pragma once

#include <esp_err.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/timers.h>

enum class FanMode {
    AUTO = 0,
    ALWAYS_ON = 1,
    ALWAYS_OFF = 2
};

class FanController {
public:
    static FanController& GetInstance();
    
    esp_err_t Init(int fan1_pin, int fan2_pin);
    esp_err_t SetMode(FanMode mode);
    esp_err_t SetAutoInterval(uint32_t interval_ms);
    FanMode GetMode() const;
    
private:
    FanController() = default;
    ~FanController() = default;
    
    static void AutoTask(void* pvParameters);
    
    gpio_num_t fan1_pin_;
    gpio_num_t fan2_pin_;
    FanMode mode_;
    uint32_t auto_interval_;
    TaskHandle_t auto_task_handle_;
    TimerHandle_t auto_timer_;
    bool fan1_state_;
    bool fan2_state_;
};