#!/bin/sh
# Kedili Saat'i derler ve firmware/ klasörüne koyar (Claude bu betikle günceller).
# Gerekenler: arduino-cli, esp32 çekirdeği 3.0.7, kütüphaneler: TFT_eSPI, U8g2_for_TFT_eSPI,
# XPT2046_Touchscreen, WiFiManager, ArduinoJson. TFT_eSPI/User_Setup.h yerine bu klasördeki User_Setup.h konmalı.
# Yeni sürümde KediSaat.ino içindeki SURUM sayısını bir artır.
set -e
cd "$(dirname "$0")"
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs --build-property "tools.ctags.path=/tmp/fakectags" --output-dir /tmp/kedibuild KediSaat
cp /tmp/kedibuild/KediSaat.ino.bin firmware/KediSaat.bin
cp /tmp/kedibuild/KediSaat.ino.bootloader.bin firmware/bootloader.bin
cp /tmp/kedibuild/KediSaat.ino.partitions.bin firmware/partitions.bin
