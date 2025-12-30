# uaDASH - PlatformIO Version

This project has been converted to use PlatformIO for better dependency management and cross-platform development.

## Prerequisites

1. Install PlatformIO Core or PlatformIO IDE
2. Install Python (if not already installed)

### Installing PlatformIO Core
```bash
# Using pip
pip install platformio

# Or using homebrew on macOS
brew install platformio
```

## Building the Project

The project supports 4 different display environments:

- `jc8048w550c`: JC8048W550C 5inch C-touch
- `waveshare_s3_lcd7`: Waveshare ESP32-S3-Touch-LCD-7  
- `waveshare_s3_lcd5`: Waveshare ESP32-S3-Touch-LCD-5 800x480
- `sunton_s3_lcd7`: Sunton S3 LCD7

```bash
# Build for specific environment (default: jc8048w550c)
pio run -e jc8048w550c
pio run -e waveshare_s3_lcd7
pio run -e waveshare_s3_lcd5
pio run -e sunton_s3_lcd7

# Build all environments
pio run
```

## Uploading to ESP32

```bash
# Upload for specific environment
pio run -e jc8048w550c --target upload
pio run -e waveshare_s3_lcd7 --target upload
pio run -e waveshare_s3_lcd5 --target upload  
pio run -e sunton_s3_lcd7 --target upload

# Upload with specific port
pio run -e jc8048w550c --target upload --upload-port /dev/tty.usbserial-*
```

## Project Structure

```
├── platformio.ini          # PlatformIO configuration
├── src/                    # Source files (.cpp, .c, .h)
│   ├── main.cpp           # Main firmware file (was firmware.ino)
│   └── ...                # Other source and header files
├── lib/                    # Custom libraries
├── lv_conf.h              # LVGL configuration
└── partitions.csv         # Custom partition table
```

## Configuration

### Display Configuration
Edit `include/config.h` to select your display:
- `JC8048W550C` - JC8048W550C 5inch C-touch
- `WAVESHARE_S3_LCD7` - Waveshare ESP32-S3-Touch-LCD-7
- `WAVESHARE_S3_LCD5` - Waveshare ESP32-S3-Touch-LCD-5 800x480
- `Sunton_S3_LCD7` - Sunton S3 LCD7

### PlatformIO Configuration
Edit `platformio.ini` to modify:
- Board settings
- Build flags
- Libraries
- Upload settings

## Monitoring Serial Output

```bash
pio device monitor --baud 115200
```

## Clean Build

```bash
pio run --target clean
```

## Original Arduino IDE Files

The original Arduino IDE files are preserved in the `firmware/` directory for reference.