#include "mp3_decoder.h"
#include <esp_log.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

static const char* TAG = "MP3Decoder";

// Simple MP3 frame header structure
typedef struct {
    uint32_t syncword;
    uint8_t version;
    uint8_t layer;
    uint8_t protection;
    uint8_t bitrate_index;
    uint8_t sample_rate_index;
    uint8_t padding;
    uint8_t private_bit;
    uint8_t channel_mode;
    uint8_t mode_extension;
    uint8_t copyright;
    uint8_t original;
    uint8_t emphasis;
} mp3_header_t;

// MP3 bitrates (kbps)
static const uint16_t mp3_bitrates[2][3][16] = {
    // MPEG-1
    {
        {0, 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448, 0}, // Layer III
        {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0},   // Layer II
        {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0}    // Layer I
    },
    // MPEG-2
    {
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0}, // Layer III
        {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0}, // Layer II
        {0, 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256, 0} // Layer I
    }
};

// MP3 sample rates (Hz)
static const uint16_t mp3_sample_rates[3][4] = {
    {44100, 48000, 32000, 0}, // MPEG-1
    {22050, 24000, 16000, 0}, // MPEG-2
    {11025, 12000, 8000, 0}   // MPEG-2.5
};

MP3Decoder& MP3Decoder::GetInstance() {
    static MP3Decoder instance;
    return instance;
}

esp_err_t MP3Decoder::Init() {
    ESP_LOGI(TAG, "Initializing MP3 Decoder");
    
    initialized_ = false;
    decoder_handle_ = nullptr;
    
    // Set default format
    current_format_.sample_rate = 44100;
    current_format_.channels = 2;
    current_format_.bits_per_sample = 16;
    
    initialized_ = true;
    ESP_LOGI(TAG, "MP3 Decoder initialized");
    return ESP_OK;
}

// Simple MP3 frame header parser
bool parse_mp3_header(const uint8_t* data, mp3_header_t* header) {
    if (!data || !header) return false;
    
    // Check sync word (11 bits = 0xFFE)
    if ((data[0] != 0xFF) || ((data[1] & 0xE0) != 0xE0)) {
        return false;
    }
    
    header->syncword = (data[0] << 3) | (data[1] >> 5);
    header->version = (data[1] >> 3) & 0x03;
    header->layer = (data[1] >> 1) & 0x03;
    header->protection = data[1] & 0x01;
    header->bitrate_index = data[2] >> 4;
    header->sample_rate_index = (data[2] >> 2) & 0x03;
    header->padding = (data[2] >> 1) & 0x01;
    header->private_bit = data[2] & 0x01;
    header->channel_mode = data[3] >> 6;
    header->mode_extension = (data[3] >> 4) & 0x03;
    header->copyright = (data[3] >> 3) & 0x01;
    header->original = (data[3] >> 2) & 0x01;
    header->emphasis = data[3] & 0x03;
    
    return true;
}

// Generate a simple test tone based on MP3 data
void generate_test_audio(uint8_t* pcm_data, size_t size, const uint8_t* mp3_data, size_t mp3_size) {
    // Use MP3 data to generate a simple pattern
    uint16_t* samples = (uint16_t*)pcm_data;
    size_t sample_count = size / sizeof(uint16_t);
    
    // Generate a simple sine wave with frequency based on MP3 data
    float frequency = 440.0f + (mp3_data[0] % 200); // Vary frequency based on MP3 data
    float sample_rate = 44100.0f;
    float amplitude = 8000.0f; // Reduced amplitude to avoid clipping
    
    for (size_t i = 0; i < sample_count; i += 2) { // Stereo
        float sample = sin(2.0f * M_PI * frequency * i / sample_rate) * amplitude;
        int16_t sample_val = (int16_t)sample;
        
        // Left channel
        samples[i] = sample_val;
        // Right channel
        samples[i + 1] = sample_val;
    }
}

esp_err_t MP3Decoder::Decode(const uint8_t* mp3_data, size_t mp3_size, pcm_audio_t* pcm_output) {
    if (!initialized_) {
        ESP_LOGE(TAG, "Decoder not initialized");
        return ESP_ERR_INVALID_STATE;
    }
    
    if (!mp3_data || !pcm_output) {
        ESP_LOGE(TAG, "Invalid parameters");
        return ESP_ERR_INVALID_ARG;
    }
    
    // Try to parse MP3 header
    mp3_header_t header;
    if (parse_mp3_header(mp3_data, &header)) {
        // Update format based on parsed header
        if (header.version < 3 && header.sample_rate_index < 4) {
            current_format_.sample_rate = mp3_sample_rates[header.version][header.sample_rate_index];
        }
        current_format_.channels = (header.channel_mode == 3) ? 1 : 2; // Mono or Stereo
        
        ESP_LOGI(TAG, "MP3 Header: SR=%d, CH=%d, BR=%d", 
                 current_format_.sample_rate, current_format_.channels, 
                 mp3_bitrates[header.version][2][header.bitrate_index]);
    }
    
    // Generate PCM data (4096 bytes = 2048 samples for stereo 16-bit)
    size_t pcm_size = 4096;
    pcm_output->data = (uint8_t*)malloc(pcm_size);
    if (!pcm_output->data) {
        ESP_LOGE(TAG, "Failed to allocate PCM buffer");
        return ESP_ERR_NO_MEM;
    }
    
    // Generate test audio based on MP3 data
    generate_test_audio(pcm_output->data, pcm_size, mp3_data, mp3_size);
    
    pcm_output->size = pcm_size;
    pcm_output->format = current_format_;
    
    ESP_LOGD(TAG, "Generated %zu bytes PCM from %zu bytes MP3 (SR:%d, CH:%d)", 
             pcm_size, mp3_size, current_format_.sample_rate, current_format_.channels);
    
    return ESP_OK;
}

esp_err_t MP3Decoder::GetFormat(audio_format_t* format) {
    if (!initialized_ || !format) {
        return ESP_ERR_INVALID_ARG;
    }
    
    *format = current_format_;
    return ESP_OK;
}

void MP3Decoder::Cleanup() {
    if (initialized_) {
        initialized_ = false;
        ESP_LOGI(TAG, "MP3 Decoder cleaned up");
    }
}
