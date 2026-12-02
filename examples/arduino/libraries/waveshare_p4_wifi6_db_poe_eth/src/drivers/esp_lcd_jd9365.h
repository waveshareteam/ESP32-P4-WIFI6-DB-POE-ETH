#pragma once
#include <stdint.h>
#include "esp_lcd_panel_vendor.h"
#include "board_lcd_vendor_types.h"
#include "../board_display.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t board_esp_lcd_new_panel_jd9365(const esp_lcd_panel_io_handle_t io, const esp_lcd_panel_dev_config_t *panel_dev_config, esp_lcd_panel_handle_t *ret_panel);
const board_lcd_vendor_init_cmd_t *board_jd9365_get_init_cmds(board_lcd_panel_t panel, uint32_t *size);

#ifdef __cplusplus
}
#endif
