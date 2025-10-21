#include "fan_controller.h"
#include <esp_log.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/timers.h>

static const char* TAG = "FanController";

FanController& FanController::GetInstance() {
    static FanController instance;
    return instance;
}

esp_err_t FanController::Init(int fan1_pin, int fan2_pin) {
    ESP_LOGI(TAG, "Initializing Fan Controller");
    ESP_LOGI(TAG, "Fan1 pin: GPIO%d, Fan2 pin: GPIO%d", fan1_pin, fan2_pin);
    
    fan1_pin_ = (gpio_num_t)fan1_pin;
    fan2_pin_ = (gpio_num_t)fan2_pin;
    mode_ = FanMode::AUTO;
    auto_interval_ = 2000; // 2 seconds default
    fan1_state_ = false;
    fan2_state_ = false;
    auto_task_handle_ = nullptr;
    auto_timer_ = nullptr;
    
    // Configure GPIO pins
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << fan1_pin_) | (1ULL << fan2_pin_);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure GPIO pins: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // Set initial state
    gpio_set_level(fan1_pin_, fan1_state_);
    gpio_set_level(fan2_pin_, fan2_state_);
    
    ESP_LOGI(TAG, "Fan Controller initialized successfully");
    return ESP_OK;
}

esp_err_t FanController::SetMode(FanMode mode) {
    ESP_LOGI(TAG, "Setting fan mode to: %d", (int)mode);
    
    mode_ = mode;
    
    // Stop auto task if running
    if (auto_task_handle_) {
        vTaskDelete(auto_task_handle_);
        auto_task_handle_ = nullptr;
    }
    
    switch (mode) {
        case FanMode::AUTO: {
            // Start auto task
            BaseType_t ret = xTaskCreate(AutoTask, "fan_auto_task", 2048, this, 3, &auto_task_handle_);
            if (ret != pdPASS) {
                ESP_LOGE(TAG, "Failed to create auto task");
                return ESP_ERR_NO_MEM;
            }
            ESP_LOGI(TAG, "Auto mode enabled (interval: %d ms)", auto_interval_);
            break;
        }
            
        case FanMode::ALWAYS_ON:
            fan1_state_ = true;
            fan2_state_ = false; // Alternate pattern
            gpio_set_level(fan1_pin_, fan1_state_);
            gpio_set_level(fan2_pin_, fan2_state_);
            ESP_LOGI(TAG, "Fans set to always on mode");
            break;
            
        case FanMode::ALWAYS_OFF:
            fan1_state_ = false;
            fan2_state_ = false;
            gpio_set_level(fan1_pin_, fan1_state_);
            gpio_set_level(fan2_pin_, fan2_state_);
            ESP_LOGI(TAG, "Fans set to always off mode");
            break;
    }
    
    return ESP_OK;
}

esp_err_t FanController::SetAutoInterval(uint32_t interval_ms) {
    if (interval_ms < 100) {
        ESP_LOGW(TAG, "Interval too small, setting to 100ms");
        interval_ms = 100;
    }
    
    auto_interval_ = interval_ms;
    ESP_LOGI(TAG, "Auto interval set to: %d ms", interval_ms);
    return ESP_OK;
}

FanMode FanController::GetMode() const {
    return mode_;
}

void FanController::AutoTask(void* pvParameters) {
    FanController* controller = static_cast<FanController*>(pvParameters);
    
    ESP_LOGI(TAG, "Auto task started");
    
    while (controller->mode_ == FanMode::AUTO) {
        // Toggle fan states
        controller->fan1_state_ = !controller->fan1_state_;
        controller->fan2_state_ = !controller->fan1_state_; // Opposite state
        
        // Update GPIO
        gpio_set_level(controller->fan1_pin_, controller->fan1_state_);
        gpio_set_level(controller->fan2_pin_, controller->fan2_state_);
        
        ESP_LOGI(TAG, "Fan state: Fan1=%s, Fan2=%s", 
                 controller->fan1_state_ ? "ON" : "OFF",
                 controller->fan2_state_ ? "ON" : "OFF");
        
        vTaskDelay(pdMS_TO_TICKS(controller->auto_interval_));
    }
    
    ESP_LOGI(TAG, "Auto task ended");
    vTaskDelete(nullptr);
}