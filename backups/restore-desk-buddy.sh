#!/bin/bash
# Puts Desk Buddy back on the board exactly as it was (11/29/2026 backup).
# Usage: plug the board in, then run:  bash ~/Developer/dad-plane-tracker/backups/restore-desk-buddy.sh
cd "$(dirname "$0")"
PORT=$(ls /dev/cu.usbserial-* 2>/dev/null | head -1)
[ -z "$PORT" ] && { echo "Board not found. Plug it in with the USB cable."; exit 1; }
~/.platformio/packages/tool-esptool/esptool --port "$PORT" --baud 115200 write-flash 0 desk-buddy-full-backup.bin
