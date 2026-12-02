# lvgl_demo

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Runs the LVGL v8.4 `lv_demo_benchmark()` suite on the MIPI-DSI panel with GT911 capacitive touch support.

## Hardware Required

- ESP32-P4-WIFI6-DB-POE-ETH development board
- Supported Waveshare MIPI-DSI panel (`5-DSI-TOUCH-A`, `7-DSI-TOUCH-A`, `8-DSI-TOUCH-A`, or `10.1-DSI-TOUCH-A`)

## How to Run

1. Install `esp32` (Arduino-ESP32) in the Boards Manager; the version is listed in the repository README.
2. Set the sketchbook location to `examples/arduino/`, or copy `examples/arduino/libraries/` (which already bundles `lvgl` `8.4.0` and `waveshare_p4_wifi6_db_poe_eth`) into your sketchbook's `libraries` folder. No external display or touch libraries are required.
3. Copy `lv_conf.h` from this directory into your Arduino `libraries` folder next to `lvgl`.
4. Select `Waveshare ESP32-P4-WIFI6-DB-POE-ETH`.
5. Set `selected_panel` at the top of `lvgl_demo.ino` to match your screen (defaults to `BOARD_LCD_7_DSI_TOUCH_A`).
6. Open `lvgl_demo.ino`, upload it, and open the serial monitor at 115200 baud.

## Expected Result

The screen cycles through the LVGL benchmark scenes and reports the FPS summary on both the screen and the serial monitor.

## Troubleshooting

If compilation fails because `lv_conf.h` is missing, verify that `lv_conf.h` from this directory is copied into your Arduino `libraries` folder next to `lvgl` and `#define LV_USE_DEMO_BENCHMARK 1` is enabled.
