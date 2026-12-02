#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "board_pins.h"

#include <driver/i2c_master.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_ops.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOARD_LCD_5_DSI_TOUCH_A = 0,    // 5-DSI-TOUCH-A    (HX8394,   720x1280)
    BOARD_LCD_7_DSI_TOUCH_A,        // 7-DSI-TOUCH-A    (ILI9881C, 720x1280)
    BOARD_LCD_8_DSI_TOUCH_A,        // 8-DSI-TOUCH-A    (JD9365,   800x1280)
    BOARD_LCD_10_1_DSI_TOUCH_A,     // 10.1-DSI-TOUCH-A (JD9365,   800x1280)
} board_lcd_panel_t;

typedef struct {
    esp_lcd_panel_handle_t panel;
    int width;
    int height;
} board_display_info_t;

/**
 * Initialize the shared board I2C bus (Wire1), LCD backlight, MIPI-DSI bus,
 * and the selected LCD panel, then turn the display and backlight on.
 */
bool board_display_init(board_lcd_panel_t panel, uint8_t num_fbs, board_display_info_t *info);

/**
 * Update the I2C LCD backlight brightness (0-255).
 */
bool board_display_set_backlight(uint8_t brightness);

/**
 * Retrieve the underlying ESP-IDF I2C master bus handle created by Wire1,
 * allowing peripherals such as the MIPI-CSI camera to share the same bus.
 */
bool board_display_get_i2c_bus(i2c_master_bus_handle_t *bus);

#ifdef __cplusplus
}
#endif
