#!/bin/bash

# Change to the firmware directory where this script is located
cd "$(dirname "$0")"

esptool --chip esp32s3 --baud 115200 --before default-reset --after hard-reset write-flash -z --flash-mode keep --flash-freq keep --flash-size keep 0x0 "./artifacts/firmware.ino.bootloader.bin" 0x8000 "./artifacts/firmware.ino.partitions.bin" 0xe000 "../release/boot_app0.bin" 0x10000 "./artifacts/firmware.ino.bin"

read -p "Press any key to continue..."

# arduino-cli upload -b esp32:esp32:esp32s3:UploadSpeed=115200,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi firmware.ino -v -p /dev/tty.usbserial-*

# arduino-cli upload -b esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,EventsCore=0 --build-path ./artifacts -p /dev/tty.usbserial-* -v