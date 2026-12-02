#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <board_display.h>
#include <lvgl.h>

#define LVGL_PORT_TICK_PERIOD_MS     (2)
#define LVGL_PORT_BUFFER_HEIGHT      (40)
#define LVGL_PORT_TASK_MAX_DELAY_MS  (500)
#define LVGL_PORT_TASK_MIN_DELAY_MS  (2)
#define LVGL_PORT_TASK_STACK_SIZE    (8 * 1024)
#define LVGL_PORT_TASK_PRIORITY      (2)

#ifdef __cplusplus
extern "C" {
#endif

bool lvgl_port_init(const board_display_info_t *display, bool enable_touch);
bool lvgl_port_lock(int timeout_ms);
bool lvgl_port_unlock(void);

#ifdef __cplusplus
}
#endif
