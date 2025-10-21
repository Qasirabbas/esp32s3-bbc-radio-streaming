#ifndef OPUS_DECODER_WRAPPER_H
#define OPUS_DECODER_WRAPPER_H

#include <vector>
#include <memory>

class OpusDecoderWrapper {
public:
    OpusDecoderWrapper(int sample_rate, int channels, int frame_duration_ms);
    ~OpusDecoderWrapper();

    bool Decode(std::vector<uint8_t>&& opus_data, std::vector<int16_t>& pcm_output);
    int sample_rate() const { return sample_rate_; }
    int channels() const { return channels_; }
    int frame_duration_ms() const { return frame_duration_ms_; }

private:
    int sample_rate_;
    int channels_;
    int frame_duration_ms_;
    void* decoder_;
    
    bool InitializeDecoder();
};

#endif // OPUS_DECODER_WRAPPER_H
