# mipi_csi

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Shows the OV5647 camera stream on a MIPI-DSI panel.

## Hardware Required

- ESP32-P4-WIFI6-DB-POE-ETH development board
- Supported MIPI-DSI panel (5, 7, 8 or 10.1 inch)
- OV5647 MIPI-CSI camera

## How to Run

1. Install `esp32` (Arduino-ESP32) in the Boards Manager; the version is listed in the repository README.
2. Set the sketchbook location to `examples/arduino/`, or copy `examples/arduino/libraries/` to the `libraries` folder of your sketchbook.
3. Select `Waveshare ESP32-P4-WIFI6-DB-POE-ETH`.
4. Set `selected_panel` at the top of `mipi_csi.ino` to match your screen (defaults to `BOARD_LCD_7_DSI_TOUCH_A`). No external display libraries are required.
5. Open `mipi_csi.ino`, upload it and open the serial monitor at 115200 baud.

## Expected Result

The camera image appears on the panel.

## Troubleshooting

`ESP_Video` must be built with `CONFIG_ESP_VIDEO_ENABLE_MIPI_CSI_VIDEO_DEVICE=y`; keep this setting in a custom Arduino-ESP32 build.
