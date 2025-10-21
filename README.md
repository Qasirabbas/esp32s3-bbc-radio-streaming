# ESP32-S3 BBC Radio Streaming Project

A complete ESP32-S3 based audio streaming system that connects to BBC World Service radio stream and plays audio through I2S interface. This project demonstrates real-time audio streaming, WiFi connectivity, and audio processing capabilities of the ESP32-S3 microcontroller.

## 🎯 Features

- **Real-time Audio Streaming**: Streams BBC World Service radio directly from the internet
- **I2S Audio Output**: High-quality audio output through I2S interface
- **WiFi Connectivity**: Automatic WiFi connection and management
- **MP3 Decoding**: Built-in MP3 decoder using Helix MP3 library
- **Serial Commands**: Interactive control through serial interface
- **Auto-reconnection**: Automatic reconnection to WiFi and audio stream
- **Volume Control**: Adjustable audio volume
- **Fan Control**: Optional fan control for thermal management

## 🔧 Hardware Requirements

### ESP32-S3 Development Board
- ESP32-S3 microcontroller
- WiFi capability
- I2S interface support

### Audio Output
- I2S compatible audio amplifier (e.g., MAX98357A)
- Speaker or headphones

### I2S Pin Configuration
```
I2S_BCLK_PIN = 15  (Bit Clock)
I2S_LRCK_PIN = 16  (Left/Right Clock)
I2S_DOUT_PIN = 17  (Data Output)
```

### Optional Components
- Fan for thermal management
- Status LEDs
- Push buttons for control

## 📋 Software Requirements

- **ESP-IDF**: Version 6.0.0 or later
- **Python**: 3.8 or later (for ESP-IDF tools)
- **Git**: For cloning the repository

## 🚀 Quick Start

### 1. Clone the Repository
```bash
git clone <repository-url>
cd esp32s3_radio_streaming
```

### 2. Set Up ESP-IDF
```bash
# Install ESP-IDF (if not already installed)
# Follow the official ESP-IDF installation guide:
# https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/

# Set up the environment
. $HOME/esp/esp-idf/export.sh
```

### 3. Configure WiFi
Edit the WiFi credentials in `main/main.cc`:
```cpp
const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
```

### 4. Build and Flash
```bash
# Configure the project
idf.py set-target esp32s3

# Build the project
idf.py build

# Flash to the device
idf.py flash

# Monitor the output
idf.py monitor
```

## 🎛️ Usage

### Serial Commands
Once the device is running, you can use the following commands through the serial monitor:

- `help` - Show available commands
- `play` - Start audio streaming
- `stop` - Stop audio streaming
- `volume <0-100>` - Set volume level
- `status` - Show system status
- `wifi` - Show WiFi connection status
- `scan` - Scan for available WiFi networks

### Auto-Play Feature
The system automatically starts playing BBC World Service after connecting to WiFi. If the connection is lost, it will attempt to reconnect and resume playback.

## 🏗️ Project Structure

```
esp32s3_radio_streaming/
├── main/
│   ├── main.cc                 # Main application entry point
│   ├── audio_streamer.cc/h     # Audio streaming management
│   ├── wifi_manager.cc/h       # WiFi connection management
│   ├── serial_commands.cc/h    # Serial command interface
│   ├── audio_codec/            # Audio codec implementations
│   ├── audio_decoder/          # Audio decoder implementations
│   ├── audio_processor/        # Audio processing modules
│   └── fan_controller/         # Fan control (optional)
├── components/
│   └── libhelix-mp3/          # MP3 decoder library
├── CMakeLists.txt             # Main CMake configuration
├── sdkconfig                  # ESP-IDF configuration
└── README.md                  # This file
```

## ⚙️ Configuration

### Audio Stream URL
The default stream URL is set to BBC World Service:
```cpp
const char* AUDIO_STREAM_URL = "http://stream.live.vc.bbcmedia.co.uk/bbc_world_service";
```

You can change this to any compatible audio stream URL.

### Play Interval
The system checks for audio playback every 30 seconds by default:
```cpp
#define PLAY_INTERVAL_MS 30000
```

### I2S Configuration
I2S pins can be configured in `main/main.cc`:
```cpp
#define I2S_BCLK_PIN 15
#define I2S_LRCK_PIN 16
#define I2S_DOUT_PIN 17
```

## 🔧 Troubleshooting

### Common Issues

1. **WiFi Connection Failed**
   - Check WiFi credentials
   - Ensure the network is 2.4GHz (ESP32-S3 doesn't support 5GHz)
   - Check signal strength

2. **No Audio Output**
   - Verify I2S pin connections
   - Check audio amplifier power
   - Ensure speaker/headphones are connected

3. **Audio Streaming Issues**
   - Check internet connection
   - Verify stream URL is accessible
   - Monitor serial output for error messages

4. **Build Errors**
   - Ensure ESP-IDF is properly installed
   - Check ESP-IDF version compatibility
   - Clean build: `idf.py fullclean`

### Debug Information
Enable debug logging by setting the log level in `sdkconfig`:
```
CONFIG_LOG_DEFAULT_LEVEL_DEBUG=y
```

## 📊 Performance

- **CPU Usage**: Optimized for dual-core ESP32-S3
- **Memory**: Efficient memory management with streaming buffers
- **Latency**: Low-latency audio streaming
- **Power**: Optimized for continuous operation

## 🤝 Contributing

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Test thoroughly
5. Submit a pull request

## 📄 License

This project is licensed under the MIT License - see the LICENSE file for details.

## 🙏 Acknowledgments

- **ESP-IDF**: Espressif's IoT Development Framework
- **Helix MP3**: MP3 decoding library
- **BBC**: For providing the radio stream
- **ESP32-S3 Community**: For support and documentation

## 📞 Support

For issues and questions:
1. Check the troubleshooting section
2. Search existing issues
3. Create a new issue with detailed information

## 🔄 Version History

- **v1.0.0**: Initial release with basic streaming functionality
- **v1.1.0**: Added serial commands and auto-reconnection
- **v1.2.0**: Improved audio processing and fan control

---

**Note**: This project is for educational and personal use. Please respect the terms of service of any audio streams you use.
