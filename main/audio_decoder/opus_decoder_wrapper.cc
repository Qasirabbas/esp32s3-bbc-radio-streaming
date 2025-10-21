#include "opus_decoder_wrapper.h"
#include <esp_log.h>
#include <opus/opus.h>

#define TAG "OpusDecoderWrapper"

OpusDecoderWrapper::OpusDecoderWrapper(int sample_rate, int channels, int frame_duration_ms)
    : sample_rate_(sample_rate), channels_(channels), frame_duration_ms_(frame_duration_ms), decoder_(nullptr) {
    InitializeDecoder();
}

OpusDecoderWrapper::~OpusDecoderWrapper() {
    if (decoder_) {
        opus_decoder_destroy((OpusDecoder*)decoder_);
    }
}

bool OpusDecoderWrapper::InitializeDecoder() {
    int error = 0;
    decoder_ = opus_decoder_create(sample_rate_, channels_, &error);
    
    if (error != OPUS_OK) {
        ESP_LOGE(TAG, "Failed to create Opus decoder: %s", opus_strerror(error));
        return false;
    }
    
    ESP_LOGI(TAG, "Opus decoder initialized: %dHz, %d channels, %dms frame", 
             sample_rate_, channels_, frame_duration_ms_);
    return true;
}

bool OpusDecoderWrapper::Decode(std::vector<uint8_t>&& opus_data, std::vector<int16_t>& pcm_output) {
    if (!decoder_ || opus_data.empty()) {
        return false;
    }
    
    // Calculate expected output size
    int frame_size = (sample_rate_ * frame_duration_ms_) / 1000;
    pcm_output.resize(frame_size * channels_);
    
    int decoded_samples = opus_decode((OpusDecoder*)decoder_, 
                                     opus_data.data(), 
                                     opus_data.size(),
                                     pcm_output.data(), 
                                     frame_size, 
                                     0);
    
    if (decoded_samples < 0) {
        ESP_LOGE(TAG, "Opus decode error: %s", opus_strerror(decoded_samples));
        return false;
    }
    
    // Resize output to actual decoded samples
    pcm_output.resize(decoded_samples * channels_);
    return true;
}
