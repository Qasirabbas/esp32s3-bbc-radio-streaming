#include "basic_audio_processor.h"
#include <esp_log.h>
#include <cmath>

#define TAG "BasicAudioProcessor"

BasicAudioProcessor::BasicAudioProcessor() {
    event_group_ = xEventGroupCreate();
}

BasicAudioProcessor::~BasicAudioProcessor() {
    vEventGroupDelete(event_group_);
}

esp_err_t BasicAudioProcessor::Initialize(AudioCodec* codec) {
    codec_ = codec;
    ESP_LOGI(TAG, "Basic Audio Processor initialized");
    return ESP_OK;
}

void BasicAudioProcessor::Feed(const std::vector<int16_t>& data) {
    if (!is_running_ || !output_callback_) {
        return;
    }
    
    // Simple voice activity detection
    bool voice_detected = DetectVoice(data);
    
    // Update speaking state
    if (voice_detected) {
        speech_frames_++;
        silence_frames_ = 0;
        if (!is_speaking_ && speech_frames_ > 3) {
            is_speaking_ = true;
            if (vad_state_change_callback_) {
                vad_state_change_callback_(true);
            }
        }
    } else {
        silence_frames_++;
        speech_frames_ = 0;
        if (is_speaking_ && silence_frames_ > 10) {
            is_speaking_ = false;
            if (vad_state_change_callback_) {
                vad_state_change_callback_(false);
            }
        }
    }
    
    // Forward the data with basic noise reduction
    std::vector<int16_t> processed_data = data;
    
    // Simple noise gate
    if (!voice_detected) {
        for (auto& sample : processed_data) {
            sample = sample / 4; // Reduce noise by 75%
        }
    }
    
    output_callback_(std::move(processed_data));
}

void BasicAudioProcessor::Start() {
    is_running_ = true;
    ESP_LOGI(TAG, "Basic audio processor started");
}

void BasicAudioProcessor::Stop() {
    is_running_ = false;
    ESP_LOGI(TAG, "Basic audio processor stopped");
}

bool BasicAudioProcessor::IsRunning() {
    return is_running_;
}

void BasicAudioProcessor::OnOutput(std::function<void(std::vector<int16_t>&& data)> callback) {
    output_callback_ = callback;
}

void BasicAudioProcessor::OnVadStateChange(std::function<void(bool speaking)> callback) {
    vad_state_change_callback_ = callback;
}

size_t BasicAudioProcessor::GetFeedSize() {
    return BUFFER_SIZE;
}

void BasicAudioProcessor::EnableDeviceAec(bool enable) {
    ESP_LOGI(TAG, "Device AEC %s (not supported in basic processor)", enable ? "enabled" : "disabled");
}

bool BasicAudioProcessor::DetectVoice(const std::vector<int16_t>& data) {
    float rms = CalculateRMS(data);
    return rms > rms_threshold_;
}

float BasicAudioProcessor::CalculateRMS(const std::vector<int16_t>& data) {
    if (data.empty()) {
        return 0.0f;
    }
    
    float sum_squares = 0.0f;
    for (const auto& sample : data) {
        sum_squares += sample * sample;
    }
    
    return std::sqrt(sum_squares / data.size());
}
