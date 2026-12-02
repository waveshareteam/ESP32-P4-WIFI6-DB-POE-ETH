# mipi_dsi

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Cycles color bars on the MIPI-DSI panel and tests the I2C backlight controller.

## Hardware Required

- ESP32-P4-WIFI6-DB-POE-ETH development board
- Supported MIPI-DSI panel (5, 7, 8 or 10.1 inch)

## How to Run

1. Install `esp32` (Arduino-ESP32) in the Boards Manager; the version is listed in the repository README.
2. Set the sketchbook location to `examples/arduino/`, or copy `examples/arduino/libraries/` to the `libraries` folder of your sketchbook.
3. Select `Waveshare ESP32-P4-WIFI6-DB-POE-ETH`.
4. Set `selected_panel` at the top of `mipi_dsi.ino` to match your screen (defaults to `BOARD_LCD_7_DSI_TOUCH_A`). No external display libraries are required.
5. Open `mipi_dsi.ino`, upload it and open the serial monitor at 115200 baud.

## Expected Result

Horizontal and vertical color bars cycle on the panel.

## Troubleshooting

If `LCD: start complete` appears without an image, check that the driver and timing match the panel. If backlight setup fails, check the device at I2C address `0x45`.
