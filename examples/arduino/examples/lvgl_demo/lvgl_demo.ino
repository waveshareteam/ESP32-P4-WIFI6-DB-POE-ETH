/**
 * LVGL benchmark example for the Waveshare ESP32-P4-WIFI6-DB-POE-ETH.
 *
 * Change `selected_panel` below to match the connected Waveshare MIPI-DSI screen:
 *   - BOARD_LCD_5_DSI_TOUCH_A     (5-DSI-TOUCH-A,    HX8394,   720x1280)
 *   - BOARD_LCD_7_DSI_TOUCH_A     (7-DSI-TOUCH-A,    ILI9881C, 720x1280)
 *   - BOARD_LCD_8_DSI_TOUCH_A     (8-DSI-TOUCH-A,    JD9365,   800x1280)
 *   - BOARD_LCD_10_1_DSI_TOUCH_A  (10.1-DSI-TOUCH-A, JD9365,   800x1280)
 */

#include <Arduino.h>
#include <board_display.h>
#include <board_touch.h>
#include <lvgl.h>

#include "lvgl_v8_port.h"
#include "src/demos/lv_demos.h"

static constexpr board_lcd_panel_t selected_panel = BOARD_LCD_7_DSI_TOUCH_A;

static board_display_info_t display = {};

void setup()
{
    Serial.begin(115200);
    delay(500);

    Serial.println("Initializing display and touch");
    if (!board_display_init(selected_panel, 1, &display)) {
        Serial.println("Display initialization failed");
        return;
    }

    const bool touch_ready = board_touch_init(display.width, display.height);
    if (!touch_ready) {
        Serial.println("Touch not detected, continuing without touch input");
    }

    Serial.println("Initializing LVGL");
    if (!lvgl_port_init(&display, touch_ready)) {
        Serial.println("LVGL port initialization failed");
        return;
    }

    Serial.println("Starting LVGL benchmark");
    lvgl_port_lock(-1);
    lv_demo_benchmark();
    lvgl_port_unlock();
}

void loop()
{
    delay(1000);
}
