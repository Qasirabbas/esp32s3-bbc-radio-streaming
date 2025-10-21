#include "i2s_audio_codec.h"
#include <esp_log.h>

#define TAG "I2SAudioCodec"

I2SAudioCodec::I2SAudioCodec(int input_sample_rate, int output_sample_rate,
                             gpio_num_t bclk, gpio_num_t lrck, gpio_num_t dout, gpio_num_t din) {
    duplex_ = (din != GPIO_NUM_NC); // Full duplex if din is provided
    input_reference_ = false;
    input_channels_ = 1;
    output_channels_ = 1;
    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = output_sample_rate;
    
    CreateI2SChannels(bclk, lrck, dout, din);
    ESP_LOGI(TAG, "I2SAudioCodec initialized");
}

I2SAudioCodec::~I2SAudioCodec() {
    if (tx_handle_) {
        i2s_channel_disable(tx_handle_);
        i2s_del_channel(tx_handle_);
    }
    if (rx_handle_) {
        i2s_channel_disable(rx_handle_);
        i2s_del_channel(rx_handle_);
    }
}

void I2SAudioCodec::CreateI2SChannels(gpio_num_t bclk, gpio_num_t lrck, gpio_num_t dout, gpio_num_t din) {
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG((uint32_t)output_sample_rate_),
        .slot_cfg = I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = bclk,
            .ws = lrck,
            .dout = dout,
            .din = din,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    
    esp_err_t ret = i2s_new_channel(&chan_cfg, &tx_handle_, din != GPIO_NUM_NC ? &rx_handle_ : nullptr);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create I2S channel: %s", esp_err_to_name(ret));
        return;
    }
    
    ret = i2s_channel_init_std_mode(tx_handle_, &std_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize I2S TX: %s", esp_err_to_name(ret));
        i2s_del_channel(tx_handle_);
        return;
    }
    
    if (rx_handle_) {
        ret = i2s_channel_init_std_mode(rx_handle_, &std_cfg);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to initialize I2S RX: %s", esp_err_to_name(ret));
            i2s_del_channel(tx_handle_);
            i2s_del_channel(rx_handle_);
            return;
        }
    }
    
    ESP_LOGI(TAG, "I2S channels created successfully");
}

void I2SAudioCodec::SetOutputVolume(int volume) {
    // I2S-only codec doesn't have hardware volume control
    AudioCodec::SetOutputVolume(volume);
    ESP_LOGI(TAG, "Volume set to %d (software only)", volume);
}

void I2SAudioCodec::EnableInput(bool enable) {
    AudioCodec::EnableInput(enable);
}

void I2SAudioCodec::EnableOutput(bool enable) {
    AudioCodec::EnableOutput(enable);
}

int I2SAudioCodec::Read(int16_t* dest, int samples) {
    if (!input_enabled_ || !rx_handle_) {
        return 0;
    }
    
    size_t bytes_read = 0;
    esp_err_t ret = i2s_channel_read(rx_handle_, dest, samples * sizeof(int16_t), &bytes_read, pdMS_TO_TICKS(100));
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "I2S read failed: %s", esp_err_to_name(ret));
        return 0;
    }
    
    return bytes_read / sizeof(int16_t);
}

int I2SAudioCodec::Write(const int16_t* data, int samples) {
    if (!output_enabled_ || !tx_handle_) {
        return 0;
    }
    
    size_t bytes_written = 0;
    esp_err_t ret = i2s_channel_write(tx_handle_, data, samples * sizeof(int16_t), &bytes_written, pdMS_TO_TICKS(100));
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "I2S write failed: %s", esp_err_to_name(ret));
        return 0;
    }
    
    return bytes_written / sizeof(int16_t);
}
