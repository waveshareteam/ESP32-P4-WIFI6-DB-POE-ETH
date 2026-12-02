# lvgl_demo

[English](README.md) | [简体中文](README_ZH.md)

## 功能

在 MIPI-DSI 屏幕上运行 LVGL v8.4 `lv_demo_benchmark()` 性能基准测试，并支持 GT911 电容触摸。

## 硬件需求

- ESP32-P4-WIFI6-DB-POE-ETH 开发板
- 支持的微雪 MIPI-DSI 屏幕（`5-DSI-TOUCH-A`、`7-DSI-TOUCH-A`、`8-DSI-TOUCH-A` 或 `10.1-DSI-TOUCH-A`）

## 怎么运行

1. 在开发板管理器中安装 `esp32`（Arduino-ESP32），版本见仓库 README。
2. 把项目文件夹位置设为 `examples/arduino/`，或把 `examples/arduino/libraries/`（已内置 `lvgl` `8.4.0` 和 `waveshare_p4_wifi6_db_poe_eth`）复制到项目文件夹下的 `libraries` 文件夹；无需额外安装第三方显示或触摸库。
3. 将本目录下的 `lv_conf.h` 复制到 Arduino `libraries` 目录中与 `lvgl` 文件夹同级。
4. 选择 `Waveshare ESP32-P4-WIFI6-DB-POE-ETH`。
5. 在 `lvgl_demo.ino` 顶部修改 `selected_panel` 以匹配实际屏幕（默认 `BOARD_LCD_7_DSI_TOUCH_A`）。
6. 打开 `lvgl_demo.ino` 并上传，然后以 115200 波特率打开串口监视器。

## 预期现象

屏幕依次运行 LVGL 基准测试场景，结束后在屏幕和串口输出帧率汇总。

## 常见问题

若编译提示找不到 `lv_conf.h`，请确认已将本目录下的 `lv_conf.h` 复制到 Arduino `libraries` 目录中与 `lvgl` 同级，且 `lv_conf.h` 中已启用 `#define LV_USE_DEMO_BENCHMARK 1`。
