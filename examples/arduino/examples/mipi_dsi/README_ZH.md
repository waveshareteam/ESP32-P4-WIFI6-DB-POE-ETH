# mipi_dsi

[English](README.md) | [简体中文](README_ZH.md)

## 功能

在 MIPI-DSI 屏幕上循环显示色条，并测试 I2C 背光控制器。

## 硬件需求

- ESP32-P4-WIFI6-DB-POE-ETH 开发板
- 支持的 MIPI-DSI 屏幕（5、7、8 或 10.1 英寸）

## 怎么运行

1. 在开发板管理器中安装 `esp32`（Arduino-ESP32），版本见仓库 README。
2. 把项目文件夹位置设为 `examples/arduino/`，或把 `examples/arduino/libraries/` 复制到项目文件夹下的 `libraries` 文件夹。
3. 选择 `Waveshare ESP32-P4-WIFI6-DB-POE-ETH`。
4. 在 `mipi_dsi.ino` 顶部修改 `selected_panel` 以匹配实际屏幕（默认 `BOARD_LCD_7_DSI_TOUCH_A`），无需额外安装第三方显示库。
5. 打开 `mipi_dsi.ino` 并上传，然后以 115200 波特率打开串口监视器。

## 预期现象

屏幕循环显示水平和垂直色条。

## 常见问题

看到 `LCD: start complete` 但没有图像时，检查驱动和时序是否与屏幕匹配。背光初始化失败时，检查 I2C 地址 `0x45` 的设备。
