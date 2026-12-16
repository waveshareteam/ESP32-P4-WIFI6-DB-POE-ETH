# ESP-Brookesia Factory Firmware

[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.5%2B%20%7C%20v6.1-E7352C?logo=espressif)](https://github.com/espressif/esp-idf/releases)
[![Target](https://img.shields.io/badge/target-ESP32--P4-1F6FEB)](https://www.espressif.com/en/products/socs/esp32-p4)
[![LVGL](https://img.shields.io/badge/LVGL-9.4.0-2AA9E0?logo=lvgl)](https://lvgl.io/)

English | [简体中文](README_ZH.md)

ESP-Brookesia factory firmware source for **Waveshare ESP32-P4-WIFI6-DB-POE-ETH**, integrating MIPI-DSI touch display, ES8311 audio, OV5647 camera, SD card, ESP32-C5 Wi-Fi, and IP101 Ethernet.

> **Tip**: If you only want to restore or try the factory firmware without setting up ESP-IDF, flash a prebuilt binary from [`firmware/`](../../firmware/README.md).

## Platform configuration

| Item | Configuration |
| --- | --- |
| MCU & memory | ESP32-P4NRW32X (32 MB flash / 32 MB PSRAM) |
| Display & touch | Waveshare MIPI-DSI panel (default 10.1" 800 × 1280; see [Select display panel](#2-select-display-panel-required-for-non-101-panels)), GT911 touch |
| Audio & vision | ES8311 audio codec, OV5647 MIPI-CSI camera, microSD card |
| Networking | ESP32-C5 (SDIO Wi-Fi), IP101 RMII Ethernet |
| Software stack | ESP-IDF v6.1 (requires `>=5.5.6`), LVGL 9.4.0, ESP-Brookesia |
| Board support | `esp_board_manager` + `waveshare/waveshare_boards` (`esp32_p4_wifi6_db_poe_eth`) |

## Applications

<table>
  <tr>
    <td align="center"><img src="components/draw/assets/img_app_drawpanel.png" width="64" alt="DrawPanel icon"><br><b>DrawPanel</b></td>
    <td align="center"><img src="components/brookesia_app_squareline_demo/assets/esp_brookesia_app_icon_launcher_squareline_112_112.png" width="64" alt="Squareline icon"><br><b>Squareline</b></td>
    <td align="center"><img src="components/brookesia_app_calculator/assets/img_app_calculator.png" width="64" alt="Calculator icon"><br><b>Calculator</b></td>
    <td align="center"><img src="components/SpecAnalyzer/assets/img_app_specanalyzer.png" width="64" alt="SpecAnalyzer icon"><br><b>SpecAnalyzer</b></td>
    <td align="center"><img src="components/MusicPlayer/assets/img_app_musicplayer.png" width="64" alt="MusicPlayer icon"><br><b>MusicPlayer</b></td>
  </tr>
  <tr>
    <td align="center"><img src="components/Camera/assets/img_app_camera.png" width="64" alt="Camera icon"><br><b>Camera</b></td>
    <td align="center"><img src="components/VideoPlayer/assets/img_app_vedioplayer.png" width="64" alt="VideoPlayer icon"><br><b>VideoPlayer</b></td>
    <td align="center"><img src="components/Settings/assets/img_app_settings.png" width="64" alt="Settings icon"><br><b>Settings</b></td>
    <td align="center"><img src="components/Ethernet/assets/img_app_ethernet.png" width="64" alt="Ethernet icon"><br><b>Ethernet</b></td>
    <td align="center"><img src="components/XiaozhiApp/assets/img_app_xiaozhi.png" width="64" alt="AIChats icon"><br><b>AIChats</b></td>
  </tr>
</table>

| Application | Function | Dependencies |
| --- | --- | --- |
| DrawPanel | Fixed-canvas touch drawing | Display, touch |
| Squareline | Squareline Studio UI demo template | Display, touch |
| Calculator | Touch calculator | Display, touch |
| SpecAnalyzer | Single-channel microphone FFT spectrum | ES8311 input |
| MusicPlayer | Plays built-in MP3 files from `/spiffs/music` with spectrum | SPIFFS `storage`, ES8311 output |
| Camera | OV5647 MIPI-CSI live preview | OV5647, `esp_video` |
| VideoPlayer | Plays MJPEG/PCM AVI files from `/sdcard/avi` | SD card, JPEG/PPA, ES8311 |
| Settings | WLAN, volume, brightness (auto-saved), SNTP, device info | ESP32-C5 Wi-Fi |
| Ethernet | IP101 link status, IPv4/netmask/gateway, MAC, PHY | IP101, DHCP |
| AIChats | Xiaozhi activation, WakeNet wake word, voice chat & TTS | Wi-Fi/Ethernet, `model`/`storage`, ES8311 |

## Quick start (build and flash)

Install **ESP-IDF v6.1** (with the `esp32p4` toolchain; internet access is required on the first build to fetch components), and connect the board's **UART0 port** to your PC with a data-capable USB cable.

### 1. Enter the project and set target

```sh
cd examples/factory
idf.py set-target esp32p4
```

### 2. Select display panel (required for non-10.1" panels)

The default configuration targets `10.1-DSI-TOUCH-A` (800 × 1280) — skip this step if you use the 10.1" panel. For other panels, run the matching command **before** `idf.py build`:

| Panel | Resolution | Controller | Command |
| --- | --- | --- | --- |
| 10.1-DSI-TOUCH-A (default) | 800 × 1280 | JD9365 | `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth` |
| 5-DSI-TOUCH-A | 720 × 1280 | HX8394 | `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth -a ../esp32_p4_dsi_overlay/5_dsi_touch_a` |
| 7-DSI-TOUCH-A (local overlay) | 720 × 1280 | ILI9881C | `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth -a overlays/7_dsi_touch_a` |
| 8-DSI-TOUCH-A | 800 × 1280 | JD9365 | `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth -a ../esp32_p4_dsi_overlay/8_dsi_touch_a` |

> Do not run `idf.py set-target` again after `idf.py bmgr`, as it resets the board configuration. Run `idf.py bmgr -b esp32_p4_wifi6_db_poe_eth` without `-a` to restore the default 10.1" panel.

### 3. Build and flash

Replace `PORT` with your serial port (e.g. `COMx` on Windows, `/dev/ttyUSBx` on Linux):

```sh
# Build
idf.py build

# First full flash (bootloader, partition table, app, speech models, and SPIFFS assets)
idf.py -p PORT flash monitor
```

Other flashing options:

```sh
# Erase before full flash after partition changes or stale images
idf.py -p PORT erase-flash flash monitor

# App-only flash when only application code changed (keeps partition table, models, and SPIFFS)
idf.py -p PORT app-flash monitor
```

When upgrading an existing AIChats build, select `vadnet1 medium` under ESP Speech Recognition in `idf.py menuconfig`. Rebuild and run `idf.py -p PORT flash` to update both the speech models and the app. The log line `Speech detector: vadnet1_medium` confirms VADNet selection.

## App usage

The RJ45 icon next to Wi-Fi appears while the Ethernet link is up, including while DHCP is pending. Open Ethernet to check the IPv4 address. The icon conveys no information about PoE power.

### AIChats / Xiaozhi

1. Connect WLAN in Settings or plug in Ethernet.
2. Open AIChats; on first use it displays and announces an activation code.
3. Add the device in the [Xiaozhi control panel](https://xiaozhi.me) with the activation code.
4. In standby, say “Ni Hao Xiao Zhi” or tap the chat screen to start listening. Tap while Xiaozhi is listening, processing or speaking to end the conversation and return to standby.
5. During a reply, speak directly to interrupt and continue talking. AIChats uses the ES8311 playback reference for echo cancellation and checks for speech locally before resuming the microphone uplink.
6. With the Ethernet cable unplugged and AIChats in the foreground, a single BOOT press also wakes or interrupts Xiaozhi. BOOT shares GPIO35 with Ethernet TXD1. Use the screen when the cable is connected to avoid disrupting transmissions.

- **Troubleshooting**: If logs show `No speech model found` or `contains no compatible models`, rebuild and run a full `flash`. If Wi-Fi fails to initialize, verify the ESP32-C5 coprocessor firmware is compatible (prebuilt binary in [`firmware/ESP32-C5/`](../../firmware/ESP32-C5/)).
- **UI language**: Switch under `idf.py menuconfig` → `Xiaozhi Application` → `Local UI language` (firmware text only; strings in `components/XiaozhiApp/XiaozhiLocalization.*`).

### Camera and media

- **Camera**: OV5647 runs at `800 × 800` RAW8 50 fps, cropped and scaled to fill the panel via PPA.
- **VideoPlayer**: Scans `/sdcard/avi` only for `.avi` files with **MJPEG video + PCM audio** (other audio formats play silently), center-cropped to fill the current screen orientation.
  Convert with ffmpeg (raise `-q:v` or lower resolution if frames drop):
  ```sh
  ffmpeg -i input.mov -c:v mjpeg -q:v 5 -pix_fmt yuvj420p -r 24 -c:a pcm_s16le -ar 44100 -ac 2 output.avi
  ```
- **MusicPlayer**: Plays MP3 files from `/spiffs/music`; run a full `flash` after changing tracks to update `storage.bin`.

## Advanced reference

### Flash partitions

Defined in `partitions.csv`, partition table at `0x9000`:

| Name | Type | Offset | Size | Purpose |
| --- | --- | --- | --- | --- |
| `nvsfactory` | data / nvs | `0xA000` | 200 KiB | Factory NVS |
| `nvs` | data / nvs | `0x3C000` | 840 KiB | Wi-Fi, settings, Xiaozhi state |
| `otadata` | data / ota | `0x10E000` | 8 KiB | OTA data (reserved) |
| `phy_init` | data / phy | `0x110000` | 4 KiB | PHY calibration |
| `model` | data / spiffs | `0x111000` | 956 KiB | ESP-SR models (`srmodels.bin`) |
| `factory` | app / factory | `0x200000` | 8 MiB | Application |
| `storage` | data / spiffs | `0xA00000` | 6 MiB | Music, prompts, fonts (`storage.bin`) |

### Development notes

- **Adding apps**: Derive from `esp_brookesia::systems::phone::App` (`run()` / `back()`) and self-register via `ESP_UTILS_REGISTER_PLUGIN_WITH_CONSTRUCTOR`; `BOOT_APP_GROUPS` in `main/main.cpp` sets the home-screen order.
- **MCP tools**: Entry point is `registerXiaozhiDeveloperTools()` in `components/XiaozhiApp/XiaozhiDeveloperTools.cpp`; run long operations in a separate task.
- **Threading & resources**: Use the LVGL lock for UI only (keep network, SD, audio, NVS, and model loading outside); release timers, tasks, and codec sessions on exit (audio apps share one bus).
- **Memory stats**: `EXAMPLE_SHOW_MEM_INFO` (default `true`) and `EXAMPLE_SHOW_MEM_INFO_LOG` in `main/main.cpp` control SRAM/PSRAM logging.

The local Brookesia core uses the [Apache-2.0 license](components/brookesia_core/license.txt) (applies to that component only).
