#ifndef SIMPLE_AUDIO_PROCESSOR_H
#define SIMPLE_AUDIO_PROCESSOR_H

#include "audio_processor.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/event_groups.h>

#include <vector>
#include <functional>

class SimpleAudioProcessor : public AudioProcessor {
public:
    SimpleAudioProcessor();
    ~SimpleAudioProcessor();

    esp_err_t Initialize(AudioCodec* codec) override;
    void Feed(const std::vector<int16_t>& data) override;
    void Start() override;
    void Stop() override;
    bool IsRunning() override;
    void OnOutput(std::function<void(std::vector<int16_t>&& data)> callback) override;
    void OnVadStateChange(std::function<void(bool speaking)> callback) override;
    size_t GetFeedSize() override;
    void EnableDeviceAec(bool enable) override;

private:
    EventGroupHandle_t event_group_ = nullptr;
    std::function<void(std::vector<int16_t>&& data)> output_callback_;
    std::function<void(bool speaking)> vad_state_change_callback_;
    AudioCodec* codec_ = nullptr;
    bool is_running_ = false;
    
    static const size_t BUFFER_SIZE = 1024;
};

#endif // SIMPLE_AUDIO_PROCESSOR_H
