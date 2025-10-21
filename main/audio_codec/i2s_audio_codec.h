#ifndef I2S_AUDIO_CODEC_H
#define I2S_AUDIO_CODEC_H

#include "audio_codec.h"
#include <driver/gpio.h>

class I2SAudioCodec : public AudioCodec {
public:
    I2SAudioCodec(int input_sample_rate, int output_sample_rate,
                  gpio_num_t bclk, gpio_num_t lrck, gpio_num_t dout, gpio_num_t din = GPIO_NUM_NC);
    ~I2SAudioCodec();

    void SetOutputVolume(int volume) override;
    void EnableInput(bool enable) override;
    void EnableOutput(bool enable) override;

private:
    void CreateI2SChannels(gpio_num_t bclk, gpio_num_t lrck, gpio_num_t dout, gpio_num_t din);

    int Read(int16_t* dest, int samples) override;
    int Write(const int16_t* data, int samples) override;
};

#endif // I2S_AUDIO_CODEC_H
