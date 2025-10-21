#pragma once

#include <esp_err.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <driver/i2s_std.h>

class AudioStreamer {
public:
    static AudioStreamer& GetInstance();

    esp_err_t Init();
    esp_err_t StartStreaming(const char* url);
    esp_err_t StopStreaming();
    esp_err_t PauseResume();
    esp_err_t SetVolume(uint8_t volume);
    bool IsRunning() const;
    esp_err_t SetI2SPins(int bclk_pin, int lrck_pin, int dout_pin);

private:
    AudioStreamer() = default;
    ~AudioStreamer() = default;

    static void StreamTask(void* pvParameters);

    TaskHandle_t stream_task_handle_;
    SemaphoreHandle_t stream_semaphore_;
    i2s_chan_handle_t tx_handle_;
    void* mp3_decoder_;

    bool is_running_;
    bool is_paused_;
    uint8_t volume_;
    char* stream_url_;

    int bclk_pin_;
    int lrck_pin_;
    int dout_pin_;
};