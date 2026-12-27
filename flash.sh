#!/bin/sh
# Flash walle. Saved Wi-Fi and account settings on the board are not touched.
# Usage: ./flash.sh /dev/cu.usbmodemXXXX
set -e
[ -n "$1" ] || { echo "usage: $0 <port>"; ls /dev/cu.*; exit 1; }
cd "$(dirname "$0")"
.venv/bin/python -m esptool --chip esp32s3 -p "$1" -b 460800 write-flash \
  --flash-mode dio --flash-size 16MB --flash-freq 80m \
  0x0 firmware/bootloader.bin \
  0x8000 firmware/partition-table.bin \
  0xd000 firmware/ota_data_initial.bin \
  0x20000 firmware/xiaozhi.bin \
  0x800000 firmware/generated_assets.bin
