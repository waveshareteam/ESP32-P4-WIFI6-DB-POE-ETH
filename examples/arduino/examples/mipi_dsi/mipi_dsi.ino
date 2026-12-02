/**
 * MIPI-DSI LCD example for the Waveshare ESP32-P4-WIFI6-DB-POE-ETH.
 *
 * Change `selected_panel` below to match the connected Waveshare MIPI-DSI screen:
 *   - BOARD_LCD_5_DSI_TOUCH_A     (5-DSI-TOUCH-A,    HX8394,   720x1280)
 *   - BOARD_LCD_7_DSI_TOUCH_A     (7-DSI-TOUCH-A,    ILI9881C, 720x1280)
 *   - BOARD_LCD_8_DSI_TOUCH_A     (8-DSI-TOUCH-A,    JD9365,   800x1280)
 *   - BOARD_LCD_10_1_DSI_TOUCH_A  (10.1-DSI-TOUCH-A, JD9365,   800x1280)
 */

#include <Arduino.h>
#include <board_display.h>

static constexpr board_lcd_panel_t selected_panel = BOARD_LCD_7_DSI_TOUCH_A;

static board_display_info_t display = {};

static void show_pattern(mipi_dsi_pattern_type_t pattern)
{
    if (display.panel == nullptr) {
        return;
    }

    const esp_err_t err = esp_lcd_dpi_panel_set_pattern(display.panel, pattern);
    if (err != ESP_OK) {
        Serial.printf("LCD: pattern update failed: %s\n", esp_err_to_name(err));
    }
}

void setup()
{
    Serial.begin(115200);

    if (!board_display_init(selected_panel, 1, &display)) {
        Serial.println("LCD: startup failed");
        return;
    }

    Serial.println("LCD: show MIPI-DSI color bar patterns");
}

void loop()
{
    show_pattern(MIPI_DSI_PATTERN_BAR_HORIZONTAL);
    delay(1000);
    show_pattern(MIPI_DSI_PATTERN_BAR_VERTICAL);
    delay(1000);
    show_pattern(MIPI_DSI_PATTERN_BER_VERTICAL);
    delay(1000);
    show_pattern(MIPI_DSI_PATTERN_NONE);
    delay(1000);
}
