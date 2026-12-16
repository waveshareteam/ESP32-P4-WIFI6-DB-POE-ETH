# ESP-Brookesia 出厂固件

[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.5%2B%20%7C%20v6.1-E7352C?logo=espressif)](https://github.com/espressif/esp-idf/releases)
[![Target](https://img.shields.io/badge/target-ESP32--P4-1F6FEB)](https://www.espressif.com/en/products/socs/esp32-p4)
[![LVGL](https://img.shields.io/badge/LVGL-9.4.0-2AA9E0?logo=lvgl)](https://lvgl.io/)

[English](README.md) | 简体中文

**Waveshare ESP32-P4-WIFI6-DB-POE-ETH** 的 ESP-Brookesia 出厂固件源码，集成 MIPI-DSI 触摸屏、ES8311 音频、OV5647 摄像头、SD 卡、ESP32-C5 Wi-Fi 与 IP101 以太网。

> **提示**：如果只想恢复或体验出厂固件，无需配置编译环境，直接烧录 [`firmware/`](../../firmware/README_ZH.md) 中的预编译固件即可。

## 平台配置

| 项目 | 配置 |
| --- | --- |
| 主控与存储 | ESP32-P4NRW32X（32 MB Flash / 32 MB PSRAM） |
| 显示与触摸 | 微雪 MIPI-DSI 屏（默认 10.1" 800 × 1280，见下方[选择屏幕](#2-选择屏幕非-101-寸屏必选)）、GT911 触摸 |
| 音频与视觉 | ES8311 音频编解码器、OV5647 MIPI-CSI 摄像头、microSD 卡 |
| 网络连接 | ESP32-C5（SDIO Wi-Fi）、IP101 RMII 以太网 |
| 软件框架 | ESP-IDF v6.1（要求 `>=5.5.6`）、LVGL 9.4.0、ESP-Brookesia |
| 板级支持 | `esp_board_manager` + `waveshare/waveshare_boards`（`esp32_p4_wifi6_db_poe_eth`） |

## 应用

<table>
  <tr>
    <td align="center"><img src="components/draw/assets/img_app_drawpanel.png" width="64" alt="DrawPanel 图标"><br><b>DrawPanel</b></td>
    <td align="center"><img src="components/brookesia_app_squareline_demo/assets/esp_brookesia_app_icon_launcher_squareline_112_112.png" width="64" alt="Squareline 图标"><br><b>Squareline</b></td>
    <td align="center"><img src="components/brookesia_app_calculator/assets/img_app_calculator.png" width="64" alt="Calculator 图标"><br><b>Calculator</b></td>
    <td align="center"><img src="components/SpecAnalyzer/assets/img_app_specanalyzer.png" width="64" alt="SpecAnalyzer 图标"><br><b>SpecAnalyzer</b></td>
    <td align="center"><img src="components/MusicPlayer/assets/img_app_musicplayer.png" width="64" alt="MusicPlayer 图标"><br><b>MusicPlayer</b></td>
  </tr>
  <tr>
    <td align="center"><img src="components/Camera/assets/img_app_camera.png" width="64" alt="Camera 图标"><br><b>Camera</b></td>
    <td align="center"><img src="components/VideoPlayer/assets/img_app_vedioplayer.png" width="64" alt="VideoPlayer 图标"><br><b>VideoPlayer</b></td>
    <td align="center"><img src="components/Settings/assets/img_app_settings.png" width="64" alt="Settings 图标"><br><b>Settings</b></td>
    <td align="center"><img src="components/Ethernet/assets/img_app_ethernet.png" width="64" alt="Ethernet 图标"><br><b>Ethernet</b></td>
    <td align="center"><img src="components/XiaozhiApp/assets/img_app_xiaozhi.png" width="64" alt="AIChats 图标"><br><b>AIChats</b></td>
  </tr>
</table>

| 应用 | 功能 | 依赖 |
| --- | --- | --- |
| DrawPanel | 固定画布触摸绘图 | 显示、触摸 |
| Squareline | Squareline Studio UI 演示模板 | 显示、触摸 |
| Calculator | 触摸计算器 | 显示、触摸 |
| SpecAnalyzer | 麦克风单声道 FFT 频谱 | ES8311 输入 |
| MusicPlayer | 播放内置 `/spiffs/music` 中的 MP3 并显示频谱 | SPIFFS `storage`、ES8311 输出 |
| Camera | OV5647 MIPI-CSI 实时预览 | OV5647、`esp_video` |
| VideoPlayer | 播放 SD 卡 `/sdcard/avi` 中的 MJPEG/PCM AVI | SD 卡、JPEG/PPA、ES8311 |
| Settings | WLAN、音量、亮度（自动保存）、SNTP、设备信息 | ESP32-C5 Wi-Fi |
| Ethernet | IP101 链路状态、IPv4/掩码/网关、MAC 与 PHY 信息 | IP101、DHCP |
| AIChats | 小智激活、WakeNet 语音唤醒、对话与 TTS 播报 | Wi-Fi/以太网、`model`/`storage`、ES8311 |

## 快速上手（编译与烧录）

准备 **ESP-IDF v6.1**（含 `esp32p4` 工具链，首次编译需联网拉取组件），使用支持数据传输的 USB 线连接开发板 **UART0 串口**至电脑。

### 1. 进入工程并设置目标芯片

```sh
cd examples/factory
idf.py set-target esp32p4
```

### 2. 选择屏幕（非 10.1 寸屏必选）

默认适配 `10.1-DSI-TOUCH-A`（800 × 1280），使用 10.1 寸屏可直接跳过本步。使用其他屏幕时，请在 `idf.py build` **之前**执行对应命令：

| 屏幕型号 | 分辨率 | 驱动芯片 | 配置命令 |
| --- | --- | --- | --- |
| 10.1-DSI-TOUCH-A（默认） | 800 × 1280 | JD9365 | `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth` |
| 5-DSI-TOUCH-A | 720 × 1280 | HX8394 | `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth -a ../esp32_p4_dsi_overlay/5_dsi_touch_a` |
| 7-DSI-TOUCH-A（本地覆盖） | 720 × 1280 | ILI9881C | `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth -a overlays/7_dsi_touch_a` |
| 8-DSI-TOUCH-A | 800 × 1280 | JD9365 | `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth -a ../esp32_p4_dsi_overlay/8_dsi_touch_a` |

> 执行完 `idf.py bmgr` 后不要再重新运行 `idf.py set-target`，否则会重置配置；执行不带 `-a` 的命令可恢复默认 10.1" 屏幕。

### 3. 编译并烧录

将下方 `PORT` 替换为实际串口号（如 Windows 为 `COMx`，Linux 为 `/dev/ttyUSBx`）：

```sh
# 编译
idf.py build

# 首次完整烧录（含引导、分区表、应用、语音模型与内置资源）
idf.py -p PORT flash monitor
```

其他常用烧录方式：

```sh
# 修改分区或遇到旧镜像残留时，先擦除再完整烧录
idf.py -p PORT erase-flash flash monitor

# 仅修改业务代码时，可只烧录应用（不更新分区表、语音模型与内置资源）
idf.py -p PORT app-flash monitor
```

升级旧版 AIChats 时，请在 `idf.py menuconfig` 的 ESP Speech Recognition 中选择 `vadnet1 medium`，重新构建并用 `idf.py -p PORT flash` 同时更新语音模型和应用。串口日志 `Speech detector: vadnet1_medium` 表示已选择 VADNet。

## 应用使用说明

有线链路建立后，状态栏的 Wi-Fi 图标旁会显示网口图标，断开后自动隐藏。等待 DHCP 分配地址时也会显示。请在 Ethernet 应用中查看 IPv4 地址。网口图标仅表示链路状态，无法据此判断 PoE 供电。

### AIChats / 小智

1. 在 Settings 中连接 Wi-Fi 或插上网线。
2. 打开 AIChats，首次使用会显示并播报激活码。
3. 在[小智控制台](https://xiaozhi.me)添加设备并输入激活码。
4. 待机时说出唤醒词（默认“你好小智”），或轻点对话界面开始聆听。聆听、处理或播报时，轻点对话界面可结束本轮对话并返回待机。
5. 播报时可直接开口打断并继续提问。AIChats 利用 ES8311 播放参考信号消除回声，在本地检测到人声后恢复语音上传。
6. 未接网线时，在 AIChats 前台短按一次 BOOT 也可唤醒或打断。BOOT 与以太网 TXD1 共用 GPIO35，接入网线时请使用屏幕操作，避免干扰以太网发送。

- **常见问题**：若日志提示 `No speech model found` 或 `contains no compatible models`，重新编译并执行完整 `flash` 即可；若 Wi-Fi 无法初始化，请确认 ESP32-C5 协处理器固件版本兼容（预编译包见 [`firmware/ESP32-C5/`](../../firmware/ESP32-C5/)）。
- **界面语言**：可在 `idf.py menuconfig` → `Xiaozhi Application` → `Local UI language` 切换（仅影响固件本地文案，文本位于 `components/XiaozhiApp/XiaozhiLocalization.*`）。

### 摄像头与多媒体

- **Camera**：OV5647 运行在 `800 × 800` RAW8 50 fps，画面经 PPA 裁剪缩放铺满屏幕。
- **VideoPlayer**：仅扫描 SD 卡 `/sdcard/avi` 下的 `.avi` 文件，要求 **MJPEG 视频 + PCM 音频**（其他音频格式将静音播放），按当前屏幕方向居中裁剪铺满。
  可用 ffmpeg 转码（若掉帧可适当调大 `-q:v` 或降低分辨率）：
  ```sh
  ffmpeg -i input.mov -c:v mjpeg -q:v 5 -pix_fmt yuvj420p -r 24 -c:a pcm_s16le -ar 44100 -ac 2 output.avi
  ```
- **MusicPlayer**：播放 `/spiffs/music` 下的 MP3；增删曲目后需执行完整 `flash` 以更新 `storage.bin`。

## 进阶与开发参考

### Flash 分区

定义于 `partitions.csv`，分区表偏移 `0x9000`：

| 名称 | 类型 | 偏移 | 大小 | 用途 |
| --- | --- | --- | --- | --- |
| `nvsfactory` | data / nvs | `0xA000` | 200 KiB | 出厂 NVS |
| `nvs` | data / nvs | `0x3C000` | 840 KiB | Wi-Fi、设置、小智状态 |
| `otadata` | data / ota | `0x10E000` | 8 KiB | OTA 数据（预留） |
| `phy_init` | data / phy | `0x110000` | 4 KiB | PHY 校准数据 |
| `model` | data / spiffs | `0x111000` | 956 KiB | ESP-SR 模型（`srmodels.bin`） |
| `factory` | app / factory | `0x200000` | 8 MiB | 应用程序 |
| `storage` | data / spiffs | `0xA00000` | 6 MiB | 音乐、提示音、字体（`storage.bin`） |

### 二次开发要点

- **新增应用**：继承 `esp_brookesia::systems::phone::App` 并实现 `run()` / `back()`，通过 `ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR` 自注册；`main/main.cpp` 中 `BOOT_APP_GROUPS` 控制主屏排列顺序。
- **MCP 工具**：入口在 `components/XiaozhiApp/XiaozhiDeveloperTools.cpp` 的 `registerXiaozhiDeveloperTools()`，耗时逻辑需放入独立任务。
- **线程与资源**：LVGL 锁仅用于 UI 操作，网络/SD/音频/NVS/模型加载应在锁外执行；退出应用时释放定时器、任务与编解码器会话（音频应用共用物理总线）。
- **内存统计**：`main/main.cpp` 中 `EXAMPLE_SHOW_MEM_INFO`（默认 `true`）与 `EXAMPLE_SHOW_MEM_INFO_LOG` 控制 SRAM/PSRAM 统计输出。

本地 Brookesia core 采用 [Apache-2.0 许可证](components/brookesia_core/license.txt)（仅适用于该组件）。
