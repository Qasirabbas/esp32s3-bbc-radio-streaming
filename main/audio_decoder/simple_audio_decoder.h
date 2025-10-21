#ifndef SIMPLE_AUDIO_DECODER_H
#define SIMPLE_AUDIO_DECODER_H

#include <vector>
#include <memory>

class SimpleAudioDecoder {
public:
    SimpleAudioDecoder(int sample_rate, int channels);
    ~SimpleAudioDecoder();

    bool Decode(const std::vector<uint8_t>& audio_data, std::vector<int16_t>& pcm_output);
    int sample_rate() const { return sample_rate_; }
    int channels() const { return channels_; }

private:
    int sample_rate_;
    int channels_;
    
    // Simple passthrough for now - assumes input is already PCM
    bool IsPCMData(const std::vector<uint8_t>& data);
};

#endif // SIMPLE_AUDIO_DECODER_H
