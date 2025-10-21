#pragma once

#include <esp_err.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int sample_rate;
    int channels;
    int bits_per_sample;
} audio_format_t;

typedef struct {
    uint8_t* data;
    size_t size;
    audio_format_t format;
} pcm_audio_t;

class MP3Decoder {
public:
    static MP3Decoder& GetInstance();
    
    esp_err_t Init();
    esp_err_t Decode(const uint8_t* mp3_data, size_t mp3_size, pcm_audio_t* pcm_output);
    esp_err_t GetFormat(audio_format_t* format);
    void Cleanup();

private:
    MP3Decoder() = default;
    ~MP3Decoder() = default;
    
    bool initialized_;
    audio_format_t current_format_;
    void* decoder_handle_;
};
