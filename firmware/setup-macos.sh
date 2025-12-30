#!/bin/bash

# Setup script for first-time installation on macOS
echo "=== ESP32-S3 uaDASH Development Setup for macOS ==="
echo ""

# Check for Homebrew
if ! command -v brew &> /dev/null; then
    echo "Installing Homebrew..."
    /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
fi

# Install Arduino CLI if not present
if ! command -v arduino-cli &> /dev/null; then
    echo "Installing Arduino CLI..."
    brew install arduino-cli
fi

# Install Python and esptool if not present
if ! command -v python3 &> /dev/null; then
    echo "Installing Python3..."
    brew install python3
fi

if ! command -v esptool.py &> /dev/null && ! command -v esptool &> /dev/null; then
    echo "Installing esptool..."
    pip3 install esptool
fi

# Install PlatformIO Core if not present
if ! command -v pio &> /dev/null; then
    echo "Installing PlatformIO Core..."
    pip3 install platformio
fi

echo ""
echo "=== Running Arduino CLI setup ==="
./0-setup.sh

echo ""
echo "=== Setup complete! ==="
echo "Usage:"
echo "  1. ./1-compile.sh  - Compile the firmware"
echo "  2. ./2-upload.sh   - Upload to ESP32-S3"
echo ""
echo "Alternative PlatformIO usage:"
echo "  pio run                                    - Build all environments" 
echo "  pio run -e esp32s3dev_waveshare_lcd7     - Build for Waveshare 7\" LCD"
echo "  pio run -e esp32s3dev_waveshare_lcd5     - Build for Waveshare 5\" LCD"
echo "  pio run -t upload -e esp32s3dev_waveshare_lcd7  - Upload using PlatformIO"