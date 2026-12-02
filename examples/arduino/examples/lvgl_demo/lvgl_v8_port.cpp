#include "lvgl_v8_port.h"

#include <Arduino.h>
#include <board_touch.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

namespace {

static SemaphoreHandle_t lvgl_mux = nullptr;
static TaskHandle_t lvgl_task_handle = nullptr;
static esp_timer_handle_t lvgl_tick_timer = nullptr;
static lv_disp_draw_buf_t disp_buf;
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;
static void *draw_buf_1 = nullptr;
static void *draw_buf_2 = nullptr;

static bool IRAM_ATTR on_color_trans_done(esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t *, void *user_ctx)
{
    auto *drv = static_cast<lv_disp_drv_t *>(user_ctx);
    lv_disp_flush_ready(drv);
    return false;
}

static void disp_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map)
{
    auto panel = static_cast<esp_lcd_panel_handle_t>(drv->user_data);
    esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, color_map);
}

static void touch_read_cb(lv_indev_drv_t *, lv_indev_data_t *data)
{
    int x = 0;
    int y = 0;
    if (board_touch_read(&x, &y)) {
        data->point.x = static_cast<lv_coord_t>(x);
        data->point.y = static_cast<lv_coord_t>(y);
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static void lvgl_tick_cb(void *)
{
    lv_tick_inc(LVGL_PORT_TICK_PERIOD_MS);
}

static void lvgl_task(void *)
{
    while (true) {
        uint32_t delay_ms = LVGL_PORT_TASK_MAX_DELAY_MS;
        if (lvgl_port_lock(-1)) {
            delay_ms = lv_timer_handler();
            lvgl_port_unlock();
        }
        if (delay_ms > LVGL_PORT_TASK_MAX_DELAY_MS) {
            delay_ms = LVGL_PORT_TASK_MAX_DELAY_MS;
        } else if (delay_ms < LVGL_PORT_TASK_MIN_DELAY_MS) {
            delay_ms = LVGL_PORT_TASK_MIN_DELAY_MS;
        }
        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }
}

}  // namespace

bool lvgl_port_lock(int timeout_ms)
{
    if (lvgl_mux == nullptr) {
        return false;
    }
    const TickType_t ticks = (timeout_ms < 0) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTakeRecursive(lvgl_mux, ticks) == pdTRUE;
}

bool lvgl_port_unlock(void)
{
    if (lvgl_mux == nullptr) {
        return false;
    }
    return xSemaphoreGiveRecursive(lvgl_mux) == pdTRUE;
}

bool lvgl_port_init(const board_display_info_t *display, bool enable_touch)
{
    if ((display == nullptr) || (display->panel == nullptr) || (display->width <= 0) || (display->height <= 0)) {
        return false;
    }

    lv_init();

    const size_t buf_pixels = static_cast<size_t>(display->width) * LVGL_PORT_BUFFER_HEIGHT;
    const size_t buf_bytes = buf_pixels * sizeof(lv_color_t);
    draw_buf_1 = heap_caps_malloc(buf_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    draw_buf_2 = heap_caps_malloc(buf_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if ((draw_buf_1 == nullptr) || (draw_buf_2 == nullptr)) {
        if (draw_buf_1 != nullptr) {
            heap_caps_free(draw_buf_1);
            draw_buf_1 = nullptr;
        }
        if (draw_buf_2 != nullptr) {
            heap_caps_free(draw_buf_2);
            draw_buf_2 = nullptr;
        }
        draw_buf_1 = heap_caps_malloc(buf_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        draw_buf_2 = heap_caps_malloc(buf_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if ((draw_buf_1 == nullptr) || (draw_buf_2 == nullptr)) {
        Serial.println("LVGL: draw buffer allocation failed");
        return false;
    }

    lv_disp_draw_buf_init(&disp_buf, draw_buf_1, draw_buf_2, buf_pixels);

    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = static_cast<lv_coord_t>(display->width);
    disp_drv.ver_res = static_cast<lv_coord_t>(display->height);
    disp_drv.flush_cb = disp_flush_cb;
    disp_drv.draw_buf = &disp_buf;
    disp_drv.user_data = display->panel;

    esp_lcd_dpi_panel_event_callbacks_t cbs = {};
    cbs.on_color_trans_done = on_color_trans_done;
    const esp_err_t cb_err = esp_lcd_dpi_panel_register_event_callbacks(display->panel, &cbs, &disp_drv);
    if (cb_err != ESP_OK) {
        Serial.printf("LVGL: panel callback registration failed: %s\n", esp_err_to_name(cb_err));
        return false;
    }

    if (lv_disp_drv_register(&disp_drv) == nullptr) {
        Serial.println("LVGL: display driver registration failed");
        return false;
    }

    if (enable_touch) {
        lv_indev_drv_init(&indev_drv);
        indev_drv.type = LV_INDEV_TYPE_POINTER;
        indev_drv.read_cb = touch_read_cb;
        lv_indev_drv_register(&indev_drv);
    }

    const esp_timer_create_args_t tick_timer_args = {
        .callback = lvgl_tick_cb,
        .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "lvgl_tick",
        .skip_unhandled_events = false,
    };
    if ((esp_timer_create(&tick_timer_args, &lvgl_tick_timer) != ESP_OK) ||
        (esp_timer_start_periodic(lvgl_tick_timer, LVGL_PORT_TICK_PERIOD_MS * 1000) != ESP_OK)) {
        Serial.println("LVGL: tick timer initialization failed");
        return false;
    }

    lvgl_mux = xSemaphoreCreateRecursiveMutex();
    if (lvgl_mux == nullptr) {
        Serial.println("LVGL: mutex creation failed");
        return false;
    }

    const BaseType_t core_id =
#ifdef ARDUINO_RUNNING_CORE
        ARDUINO_RUNNING_CORE;
#else
        0;
#endif
    if (xTaskCreatePinnedToCore(lvgl_task, "lvgl", LVGL_PORT_TASK_STACK_SIZE, nullptr, LVGL_PORT_TASK_PRIORITY,
                                &lvgl_task_handle, core_id) != pdPASS) {
        Serial.println("LVGL: task creation failed");
        return false;
    }

    return true;
}
