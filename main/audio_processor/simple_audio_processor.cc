#include "simple_audio_processor.h"
#include <esp_log.h>

#define TAG "SimpleAudioProcessor"

SimpleAudioProcessor::SimpleAudioProcessor() {
    event_group_ = xEventGroupCreate();
}

SimpleAudioProcessor::~SimpleAudioProcessor() {
    vEventGroupDelete(event_group_);
}

esp_err_t SimpleAudioProcessor::Initialize(AudioCodec* codec) {
    codec_ = codec;
    ESP_LOGI(TAG, "Simple Audio Processor initialized");
    return ESP_OK;
}

void SimpleAudioProcessor::Feed(const std::vector<int16_t>& data) {
    if (!is_running_ || !output_callback_) {
        return;
    }
    
    // Simple passthrough - just forward the data
    output_callback_(std::vector<int16_t>(data));
}

void SimpleAudioProcessor::Start() {
    is_running_ = true;
    ESP_LOGI(TAG, "Simple audio processor started");
}

void SimpleAudioProcessor::Stop() {
    is_running_ = false;
    ESP_LOGI(TAG, "Simple audio processor stopped");
}

bool SimpleAudioProcessor::IsRunning() {
    return is_running_;
}

void SimpleAudioProcessor::OnOutput(std::function<void(std::vector<int16_t>&& data)> callback) {
    output_callback_ = callback;
}

void SimpleAudioProcessor::OnVadStateChange(std::function<void(bool speaking)> callback) {
    vad_state_change_callback_ = callback;
}

size_t SimpleAudioProcessor::GetFeedSize() {
    return BUFFER_SIZE;
}

void SimpleAudioProcessor::EnableDeviceAec(bool enable) {
    ESP_LOGI(TAG, "Device AEC %s (not supported in simple processor)", enable ? "enabled" : "disabled");
}
