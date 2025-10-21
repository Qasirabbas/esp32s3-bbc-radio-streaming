// ========================================
// FILE: audio_streamer.cc (CORRECTED)
// ========================================

#include "audio_streamer.h"
#include <esp_log.h>
#include <string.h>
#include <esp_http_client.h>
#include <esp_tls.h>
#include <driver/i2s_std.h>
#ifdef CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
#include "esp_crt_bundle.h"
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <math.h>

// Correct include for arduino-libhelix
extern "C" {
#include "mp3dec.h"
}

static const char* TAG = "AudioStreamer";

#define HTTP_BUFFER_SIZE (8 * 1024)
#define PCM_BUFFER_SIZE (4608)

AudioStreamer& AudioStreamer::GetInstance() {
    static AudioStreamer instance;
    return instance;
}

esp_err_t AudioStreamer::Init() {
    ESP_LOGI(TAG, "Initializing Audio Streamer");

    is_running_ = false;
    is_paused_ = false;
    volume_ = 70;
    stream_url_ = nullptr;
    stream_task_handle_ = nullptr;
    tx_handle_ = nullptr;
    mp3_decoder_ = nullptr;
    
    stream_semaphore_ = xSemaphoreCreateBinary();
    if (!stream_semaphore_) {
        ESP_LOGE(TAG, "Failed to create semaphore");
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

esp_err_t AudioStreamer::SetI2SPins(int bclk_pin, int lrck_pin, int dout_pin) {
    bclk_pin_ = bclk_pin;
    lrck_pin_ = lrck_pin;
    dout_pin_ = dout_pin;

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 6;
    chan_cfg.dma_frame_num = 240;
    chan_cfg.auto_clear = true;
    
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_handle_, nullptr));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(44100),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
            I2S_DATA_BIT_WIDTH_16BIT, 
            I2S_SLOT_MODE_STEREO
        ),
        .gpio_cfg = {
            .mclk = GPIO_NUM_NC,
            .bclk = (gpio_num_t)bclk_pin_,
            .ws = (gpio_num_t)lrck_pin_,
            .dout = (gpio_num_t)dout_pin_,
            .din = GPIO_NUM_NC,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
    std_cfg.slot_cfg.ws_width = 16;
    std_cfg.slot_cfg.ws_pol = false;
    
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle_, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(tx_handle_));

    ESP_LOGI(TAG, "I2S initialized: BCLK=%d, LRCK=%d, DOUT=%d", 
             bclk_pin_, lrck_pin_, dout_pin_);
    return ESP_OK;
}

esp_err_t AudioStreamer::StartStreaming(const char* url) {
    if (is_running_) {
        ESP_LOGW(TAG, "Already streaming");
        return ESP_OK;
    }

    stream_url_ = strdup(url);
    if (!stream_url_) {
        return ESP_ERR_NO_MEM;
    }

    mp3_decoder_ = MP3InitDecoder();
    if (!mp3_decoder_) {
        ESP_LOGE(TAG, "Failed to init MP3 decoder");
        free(stream_url_);
        stream_url_ = nullptr;
        return ESP_FAIL;
    }

    is_running_ = true;
    is_paused_ = false;

    BaseType_t ret = xTaskCreatePinnedToCore(
        StreamTask,
        "MP3Stream",
        16384,
        this,
        5,
        &stream_task_handle_,
        1
    );

    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create stream task");
        MP3FreeDecoder(mp3_decoder_);
        mp3_decoder_ = nullptr;
        free(stream_url_);
        stream_url_ = nullptr;
        is_running_ = false;
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Streaming started: %s", url);
    return ESP_OK;
}

void AudioStreamer::StreamTask(void* pvParameters) {
    AudioStreamer* streamer = static_cast<AudioStreamer*>(pvParameters);
    
    // Initialize variables at the beginning
    esp_http_client_handle_t client = nullptr;
    uint8_t* http_buffer = nullptr;
    int16_t* pcm_buffer = nullptr;
    int bytes_left = 0;
    int bytes_in_buffer = 0;
    
    esp_http_client_config_t config = {};
    config.url = streamer->stream_url_;
    config.buffer_size = HTTP_BUFFER_SIZE;
    config.timeout_ms = 10000;
#ifdef CONFIG_MBEDTLS_CERTIFICATE_BUNDLE
    config.crt_bundle_attach = esp_crt_bundle_attach;
#endif
    
    client = esp_http_client_init(&config);
    if (!client) {
        ESP_LOGE(TAG, "HTTP client init failed");
        goto cleanup;
    }

    if (esp_http_client_open(client, 0) != ESP_OK) {
        ESP_LOGE(TAG, "HTTP open failed");
        goto cleanup;
    }

    esp_http_client_fetch_headers(client);
    ESP_LOGI(TAG, "Connected to stream");

    http_buffer = (uint8_t*)malloc(HTTP_BUFFER_SIZE);
    pcm_buffer = (int16_t*)malloc(PCM_BUFFER_SIZE);
    
    if (!http_buffer || !pcm_buffer) {
        ESP_LOGE(TAG, "Buffer allocation failed");
        goto cleanup;
    }
    
    while (streamer->is_running_) {
        if (streamer->is_paused_) {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        if (bytes_in_buffer < HTTP_BUFFER_SIZE / 2) {
            int read_len = esp_http_client_read(
                client, 
                (char*)(http_buffer + bytes_in_buffer),
                HTTP_BUFFER_SIZE - bytes_in_buffer
            );
            
            if (read_len > 0) {
                bytes_in_buffer += read_len;
            } else if (read_len == 0) {
                ESP_LOGI(TAG, "Stream ended");
                break;
            } else {
                ESP_LOGE(TAG, "Read error: %d", read_len);
                vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }
        }

        uint8_t* read_ptr = http_buffer;
        bytes_left = bytes_in_buffer;
        
        int err = MP3Decode(
            (HMP3Decoder)streamer->mp3_decoder_,
            &read_ptr,
            &bytes_left,
            pcm_buffer,
            0
        );

        if (err == ERR_MP3_NONE) {
            MP3FrameInfo frame_info;
            MP3GetLastFrameInfo((HMP3Decoder)streamer->mp3_decoder_, &frame_info);
            
            static int last_sample_rate = 0;
            if (frame_info.samprate != last_sample_rate && frame_info.samprate > 0) {
                ESP_LOGI(TAG, "Sample rate: %d Hz, Bitrate: %d kbps, Channels: %d",
                         frame_info.samprate, frame_info.bitrate / 1000, frame_info.nChans);
                
                i2s_channel_disable(streamer->tx_handle_);
                
                i2s_std_config_t std_cfg = {
                    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG((uint32_t)frame_info.samprate),
                    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
                        I2S_DATA_BIT_WIDTH_16BIT,
                        (frame_info.nChans == 2) ? I2S_SLOT_MODE_STEREO : I2S_SLOT_MODE_MONO
                    ),
                    .gpio_cfg = {
                        .mclk = GPIO_NUM_NC,
                        .bclk = (gpio_num_t)streamer->bclk_pin_,
                        .ws = (gpio_num_t)streamer->lrck_pin_,
                        .dout = (gpio_num_t)streamer->dout_pin_,
                        .din = GPIO_NUM_NC,
                        .invert_flags = {
                            .mclk_inv = false,
                            .bclk_inv = false,
                            .ws_inv = false,
                        },
                    },
                };
                
                std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
                std_cfg.slot_cfg.ws_width = 16;
                std_cfg.slot_cfg.ws_pol = false;
                
                i2s_channel_reconfig_std_slot(streamer->tx_handle_, &std_cfg.slot_cfg);
                i2s_channel_reconfig_std_clock(streamer->tx_handle_, &std_cfg.clk_cfg);
                i2s_channel_enable(streamer->tx_handle_);
                
                last_sample_rate = frame_info.samprate;
            }
            
            int sample_count = frame_info.outputSamps;
            float volume_factor = streamer->volume_ / 100.0f;
            
            for (int i = 0; i < sample_count; i++) {
                int32_t sample = pcm_buffer[i] * volume_factor;
                if (sample > 32767) sample = 32767;
                if (sample < -32768) sample = -32768;
                pcm_buffer[i] = (int16_t)sample;
            }
            
            if (frame_info.nChans == 1) {
                for (int i = sample_count - 1; i >= 0; i--) {
                    pcm_buffer[i * 2] = pcm_buffer[i];
                    pcm_buffer[i * 2 + 1] = pcm_buffer[i];
                }
                sample_count *= 2;
            }
            
            size_t bytes_written = 0;
            esp_err_t write_err = i2s_channel_write(
                streamer->tx_handle_,
                pcm_buffer,
                sample_count * sizeof(int16_t),
                &bytes_written,
                portMAX_DELAY
            );
            
            if (write_err != ESP_OK) {
                ESP_LOGW(TAG, "I2S write error: %s", esp_err_to_name(write_err));
            }
            
            int bytes_consumed = bytes_in_buffer - bytes_left;
            if (bytes_left > 0) {
                memmove(http_buffer, http_buffer + bytes_consumed, bytes_left);
            }
            bytes_in_buffer = bytes_left;
            
        } else if (err == ERR_MP3_INDATA_UNDERFLOW) {
            vTaskDelay(pdMS_TO_TICKS(10));
            
        } else if (err == ERR_MP3_MAINDATA_UNDERFLOW) {
            if (bytes_in_buffer > 0) {
                memmove(http_buffer, http_buffer + 1, bytes_in_buffer - 1);
                bytes_in_buffer--;
            }
            
        } else {
            ESP_LOGW(TAG, "MP3 decode error: %d", err);
            
            bool found_sync = false;
            for (int i = 1; i < bytes_in_buffer - 1; i++) {
                if (http_buffer[i] == 0xFF && (http_buffer[i + 1] & 0xE0) == 0xE0) {
                    memmove(http_buffer, http_buffer + i, bytes_in_buffer - i);
                    bytes_in_buffer -= i;
                    found_sync = true;
                    break;
                }
            }
            
            if (!found_sync) {
                bytes_in_buffer = 0;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(1));
    }

cleanup:
    if (http_buffer) {
        free(http_buffer);
    }
    if (pcm_buffer) {
        free(pcm_buffer);
    }
    if (client) {
        esp_http_client_cleanup(client);
    }
    
    ESP_LOGI(TAG, "Stream task ended");
    streamer->is_running_ = false;
    vTaskDelete(NULL);
}

esp_err_t AudioStreamer::StopStreaming() {
    if (!is_running_) {
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Stopping stream...");
    is_running_ = false;
    
    vTaskDelay(pdMS_TO_TICKS(500));
    
    if (mp3_decoder_) {
        MP3FreeDecoder((HMP3Decoder)mp3_decoder_);
        mp3_decoder_ = nullptr;
    }

    if (stream_url_) {
        free(stream_url_);
        stream_url_ = nullptr;
    }

    ESP_LOGI(TAG, "Stream stopped");
    return ESP_OK;
}

esp_err_t AudioStreamer::PauseResume() {
    if (!is_running_) {
        return ESP_FAIL;
    }
    is_paused_ = !is_paused_;
    ESP_LOGI(TAG, "Stream %s", is_paused_ ? "paused" : "resumed");
    return ESP_OK;
}

esp_err_t AudioStreamer::SetVolume(uint8_t volume) {
    if (volume > 100) {
        volume = 100;
    }
    volume_ = volume;
    ESP_LOGI(TAG, "Volume: %d%%", volume_);
    return ESP_OK;
}

bool AudioStreamer::IsRunning() const {
    return is_running_;
}