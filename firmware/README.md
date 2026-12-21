# Firmware

[English](README.md) | [简体中文](README_ZH.md)

The factory images are merged binaries flashed at `0x0`. Choose the file matching your display size.

| File | Purpose |
| --- | --- |
| [ESP32-P4-WIFI6-DB-POE-ETH-10.1-DSI-TOUCH-A_Factory_20261216.bin](ESP32-P4-WIFI6-DB-POE-ETH-10.1-DSI-TOUCH-A_Factory_20261216.bin) | Factory demo firmware for [10.1-DSI-TOUCH-A](https://www.waveshare.com/10.1-DSI-TOUCH-A.htm) |
| [ESP32-P4-WIFI6-DB-POE-ETH-5-DSI-TOUCH-A_Factory_20261216.bin](ESP32-P4-WIFI6-DB-POE-ETH-5-DSI-TOUCH-A_Factory_20261216.bin) | Factory demo firmware for [5-DSI-TOUCH-A](https://www.waveshare.com/5-DSI-TOUCH-A.htm) |
| [ESP32-P4-WIFI6-DB-POE-ETH-7-DSI-TOUCH-A_Factory_20261216.bin](ESP32-P4-WIFI6-DB-POE-ETH-7-DSI-TOUCH-A_Factory_20261216.bin) | Factory demo firmware for [7-DSI-TOUCH-A](https://www.waveshare.com/7-DSI-TOUCH-A.htm) |
| [ESP32-P4-WIFI6-DB-POE-ETH-8-DSI-TOUCH-A_Factory_20261216.bin](ESP32-P4-WIFI6-DB-POE-ETH-8-DSI-TOUCH-A_Factory_20261216.bin) | Factory demo firmware for [8-DSI-TOUCH-A](https://www.waveshare.com/8-DSI-TOUCH-A.htm) |

Erasing the flash removes existing data. The example uses the 10.1-DSI-TOUCH-A image. Replace `PORT` with the board serial port and use the file listed for your display.

```bash
python -m pip install esptool
esptool --chip esp32p4 --port PORT erase-flash
esptool --chip esp32p4 --port PORT write-flash 0x0 ESP32-P4-WIFI6-DB-POE-ETH-10.1-DSI-TOUCH-A_Factory_20261216.bin
```

The [factory firmware source](../examples/factory/) is available in this repository.
