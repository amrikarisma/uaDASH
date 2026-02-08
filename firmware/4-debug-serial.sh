#!/bin/bash

# ESP32 Serial Debugging Troubleshooting Guide
# For fixing "w�w�w�..." output issues

echo "=================================="
echo "ESP32 Serial Debug Troubleshooting"
echo "=================================="
echo ""

# Function to check USB port
check_usb_port() {
    echo "1. Checking USB Connection..."
    USB_PORTS=$(ls /dev/tty.usbserial-* 2>/dev/null)
    
    if [ -z "$USB_PORTS" ]; then
        echo "❌ No USB serial ports found!"
        echo ""
        echo "Solutions:"
        echo "- Install CP2102/CH340 drivers"
        echo "- Try different USB cable"
        echo "- Check USB-C/USB-A connection"
        echo "- Restart with EN button pressed"
        return 1
    fi
    
    echo "✅ Found USB ports:"
    echo "$USB_PORTS"
    echo ""
    return 0
}

# Function to test different baud rates
test_baud_rates() {
    local port=$1
    echo "2. Testing different baud rates on $port..."
    
    baudes=(9600 57600 74880 115200 230400 460800 921600)
    
    for baud in "${baudes[@]}"; do
        echo "Testing $baud baud..."
        timeout 3 screen $port $baud -L -Logfile "/tmp/esp32_test_$baud.log" 2>/dev/null &
        sleep 3
        pkill -f "screen.*$port.*$baud" 2>/dev/null
        
        if [ -f "/tmp/esp32_test_$baud.log" ]; then
            content=$(cat "/tmp/esp32_test_$baud.log" 2>/dev/null)
            if [[ $content =~ [A-Za-z] ]] && [[ ! $content =~ ^w.*w.*w ]]; then
                echo "✅ $baud baud looks good!"
                echo "Sample output: $content"
                rm -f "/tmp/esp32_test_$baud.log"
                return 0
            fi
            rm -f "/tmp/esp32_test_$baud.log"
        fi
    done
    
    echo "❌ No readable output found at any baud rate"
    return 1
}

# Function to check for boot loops
check_boot_loop() {
    echo ""
    echo "3. Boot Loop Detection..."
    echo "If you see continuous 'w�w�w�...', it usually means:"
    echo ""
    echo "🔄 Boot Loop Causes:"
    echo "- Heap/Stack corruption"
    echo "- Watchdog timer reset"
    echo "- Hardware shorts/conflicts"
    echo "- Power supply issues"
    echo ""
    echo "🛠  Solutions:"
    echo "- Hold EN button while connecting USB"
    echo "- Check 3.3V/5V power supply"
    echo "- Disconnect all external wires"
    echo "- Flash with --before default-reset --after hard-reset"
    echo ""
}

# Function to check memory issues
check_memory() {
    echo "4. Memory/Stack Issues..."
    echo ""
    echo "Common fixes for ESP32 crashes:"
    echo "- Increase task stack sizes in xTaskCreate"
    echo "- Add heap_caps_check_integrity() calls"
    echo "- Use MALLOC_CAP_INTERNAL for critical allocations"
    echo "- Check for buffer overflows in CAN/Serial data"
    echo ""
}

# Function to reset ESP32
reset_esp32() {
    local port=$1
    echo "5. Resetting ESP32..."
    
    if command -v python3 &> /dev/null; then
        echo "Using esptool reset..."
        python3 -m esptool --chip esp32s3 --port $port --baud 115200 --before default-reset --after hard-reset chip_id
    else
        echo "Manual reset required:"
        echo "1. Hold EN button"
        echo "2. While holding EN, press and release BOOT button"
        echo "3. Release EN button"
        echo "4. ESP32 should enter download mode"
    fi
}

# Main troubleshooting sequence
main() {
    if check_usb_port; then
        USB_PORT=$(ls /dev/tty.usbserial-* 2>/dev/null | head -1)
        echo "Using port: $USB_PORT"
        echo ""
        
        # Try normal monitor first
        echo "Press 'q' to skip normal monitor test..."
        read -t 5 -n 1 key
        
        if [ "$key" != "q" ]; then
            echo "Testing normal monitor (5 seconds)..."
            timeout 5 screen $USB_PORT 115200 2>/dev/null ||  echo "Monitor stopped"
        fi
        
        echo ""
        
        # Test different baud rates if normal didn't work
        read -p "Test different baud rates? (y/n): " -n 1 test_bauds
        echo ""
        
        if [ "$test_bauds" = "y" ]; then
            test_baud_rates $USB_PORT
        fi
        
        echo ""
        read -p "Perform ESP32 reset? (y/n): " -n 1 do_reset
        echo ""
        
        if [ "$do_reset" = "y" ]; then
            reset_esp32 $USB_PORT
        fi
    fi
    
    check_boot_loop
    check_memory
    
    echo ""
    echo "=================================="
    echo "Additional Debugging Commands:"  
    echo "=================================="
    echo "Monitor normal: ./3-monitor.sh"
    echo "Monitor arduino: arduino-cli monitor -p /dev/tty.usbserial-* -c baudrate=115200"
    echo "Check flash: esptool --port /dev/tty.usbserial-* flash_id"
    echo "Chip info: esptool --port /dev/tty.usbserial-* chip_id"
}

# Run main function
main