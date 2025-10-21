#ifndef BASIC_AUDIO_PROCESSOR_H
#define BASIC_AUDIO_PROCESSOR_H

#include "audio_processor.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/event_groups.h>

#include <vector>
#include <functional>

class BasicAudioProcessor : public AudioProcessor {
public:
    BasicAudioProcessor();
    ~BasicAudioProcessor();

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
    
    // Simple VAD implementation
    bool DetectVoice(const std::vector<int16_t>& data);
    float CalculateRMS(const std::vector<int16_t>& data);
    
    float rms_threshold_ = 500.0f; // Voice detection threshold
    int silence_frames_ = 0;
    int speech_frames_ = 0;
    bool is_speaking_ = false;
};

#endif // BASIC_AUDIO_PROCESSOR_H
