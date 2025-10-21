#include "simple_audio_decoder.h"
#include <esp_log.h>

#define TAG "SimpleAudioDecoder"

SimpleAudioDecoder::SimpleAudioDecoder(int sample_rate, int channels)
    : sample_rate_(sample_rate), channels_(channels) {
    ESP_LOGI(TAG, "Simple audio decoder initialized: %dHz, %d channels", 
             sample_rate_, channels_);
}

SimpleAudioDecoder::~SimpleAudioDecoder() {
}

bool SimpleAudioDecoder::Decode(const std::vector<uint8_t>& audio_data, std::vector<int16_t>& pcm_output) {
    if (audio_data.empty()) {
        return false;
    }
    
    // For now, assume the data is already PCM or can be treated as such
    // This is a simplified approach for testing
    size_t sample_count = audio_data.size() / sizeof(int16_t);
    pcm_output.resize(sample_count);
    
    // Convert bytes to int16_t samples
    const int16_t* samples = reinterpret_cast<const int16_t*>(audio_data.data());
    for (size_t i = 0; i < sample_count; i++) {
        pcm_output[i] = samples[i];
    }
    
    return true;
}

bool SimpleAudioDecoder::IsPCMData(const std::vector<uint8_t>& data) {
    // Simple heuristic: check if data size is divisible by 2 (16-bit samples)
    return data.size() % 2 == 0;
}
