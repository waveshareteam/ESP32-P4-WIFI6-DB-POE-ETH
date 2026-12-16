/*
 * SPDX-FileCopyrightText: 2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */
#include <stdlib.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_private/esp_cache_private.h"
#include "esp_timer.h"
#include "driver/ppa.h"
#include "app_video.h"

#include "esp_board_device.h"
#include "dev_display_lcd.h"
#include "dev_lcd_touch.h"
#include "dev_camera.h"
#include "lcd_brightness.h"
#include "gen_board_device_custom.h"
#include "esp_lv_adapter.h"

#define ALIGN_UP(num, align) (((num) + ((align) - 1)) & ~((align) - 1))

static void camera_video_frame_operation(
    uint8_t *camera_buf,
    uint8_t camera_buf_index,
    uint32_t camera_buf_hes,
    uint32_t camera_buf_ves,
    size_t camera_buf_len,
    void *user_data);

static const char *TAG = "app_main";

static ppa_client_handle_t ppa_srm_handle = NULL;
static size_t data_cache_line_size = 0;

static lv_display_t *s_display;
static void *s_pending_backlight;
static uint16_t s_display_width;
static uint16_t s_display_height;
static bool dummy_draw_enabled = true;
static bool dummy_mode_delay_flag = false;

static bool configure_preview_crop(ppa_srm_oper_config_t *config)
{
    // ESP32-P4 PPA truncates scale factors to eight integer and four fractional bits.
    const uint32_t scale_unit = 16;
    const uint32_t max_scale = 256 * scale_unit;
    const uint32_t target_w = config->out.pic_w * scale_unit;
    const uint32_t target_h = config->out.pic_h * scale_unit;
    const uint32_t src_w = config->in.pic_w;
    const uint32_t src_h = config->in.pic_h;
    if (src_w == 0 || src_h == 0 || target_w == 0 || target_h == 0) {
        return false;
    }

    const uint32_t min_scale_x = (target_w + src_w - 1) / src_w;
    const uint32_t min_scale_y = (target_h + src_h - 1) / src_h;
    const uint32_t min_scale = min_scale_x > min_scale_y ? min_scale_x : min_scale_y;
    for (uint32_t scale = min_scale; scale < max_scale; scale++) {
        const uint32_t crop_w = (target_w + scale - 1) / scale;
        const uint32_t crop_h = (target_h + scale - 1) / scale;
        if (crop_w * scale / scale_unit != config->out.pic_w ||
            crop_h * scale / scale_unit != config->out.pic_h) {
            continue;
        }

        config->in.block_w = crop_w;
        config->in.block_h = crop_h;
        config->in.block_offset_x = (src_w - crop_w) / 2;
        config->in.block_offset_y = (src_h - crop_h) / 2;
        config->scale_x = (float)scale / scale_unit;
        config->scale_y = config->scale_x;
        return true;
    }
    return false;
}

static esp_err_t init_preview_backlight(void)
{
    const dev_custom_lcd_brightness_config_t *board_config = NULL;
    ESP_RETURN_ON_ERROR(esp_board_device_get_config("lcd_brightness", (void **)&board_config),
                        TAG, "Get backlight configuration failed");
    dev_custom_lcd_brightness_config_t config = *board_config;
    config.default_percent = 0;
    ESP_RETURN_ON_ERROR(esp_board_device_override_config("lcd_brightness", &config, sizeof(config)),
                        TAG, "Override backlight configuration failed");
    return esp_board_device_init("lcd_brightness");
}

static esp_err_t display_start(void)
{
    dev_display_lcd_config_t *display_config = NULL;
    dev_display_lcd_handles_t *display_handles = NULL;
    dev_lcd_touch_handles_t *touch_handles = NULL;
    void *brightness = NULL;
    lv_display_t *display = NULL;
    lv_indev_t *touch = NULL;
    bool adapter_initialized = false;
    bool display_initialized = false;
    bool touch_initialized = false;
    bool brightness_initialized = false;

    esp_err_t ret = esp_board_device_get_config("display_lcd", (void **)&display_config);
    if (ret != ESP_OK || display_config == NULL || display_config->bits_per_pixel != 16) {
        ret = ret != ESP_OK ? ret : ESP_ERR_NOT_SUPPORTED;
        goto cleanup;
    }
    // Initialize touch first so the panel and backlight can share its I2C bus.
    ret = esp_board_device_init("lcd_touch");
    if (ret != ESP_OK) {
        goto cleanup;
    }
    touch_initialized = true;
    ret = esp_board_device_get_handle("lcd_touch", (void **)&touch_handles);
    if (ret != ESP_OK || touch_handles == NULL) {
        goto cleanup;
    }
    ret = esp_board_device_init("display_lcd");
    if (ret != ESP_OK) {
        goto cleanup;
    }
    display_initialized = true;
    ret = esp_board_device_get_handle("display_lcd", (void **)&display_handles);
    if (ret != ESP_OK || display_handles == NULL) {
        goto cleanup;
    }
    ret = init_preview_backlight();
    if (ret != ESP_OK) {
        goto cleanup;
    }
    brightness_initialized = true;
    ret = esp_board_device_get_handle("lcd_brightness", &brightness);
    if (ret != ESP_OK || brightness == NULL) {
        goto cleanup;
    }
    esp_lv_adapter_config_t adapter_config = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    ret = esp_lv_adapter_init(&adapter_config);
    if (ret != ESP_OK) {
        goto cleanup;
    }
    adapter_initialized = true;
    esp_lv_adapter_display_config_t adapter_display = ESP_LV_ADAPTER_DISPLAY_MIPI_DEFAULT_CONFIG(
        display_handles->panel_handle, display_handles->io_handle, display_config->lcd_width,
        display_config->lcd_height, ESP_LV_ADAPTER_ROTATE_0);
    adapter_display.tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_DEFAULT_MIPI_DSI;
    display = esp_lv_adapter_register_display(&adapter_display);
    if (display == NULL) {
        ret = ESP_FAIL;
        goto cleanup;
    }
    esp_lv_adapter_touch_config_t adapter_touch = ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(display, touch_handles->touch_handle);
    touch = esp_lv_adapter_register_touch(&adapter_touch);
    if (touch == NULL) {
        ret = ESP_FAIL;
        goto cleanup;
    }
    ret = esp_lv_adapter_start();
    if (ret != ESP_OK) {
        goto cleanup;
    }
    ret = esp_lv_adapter_set_dummy_draw(display, true);
    if (ret != ESP_OK) {
        goto cleanup;
    }
    s_display = display;
    s_pending_backlight = brightness;
    s_display_width = display_config->lcd_width;
    s_display_height = display_config->lcd_height;
    return ESP_OK;

cleanup:
    ESP_LOGE(TAG, "Failed to initialize display: %s", esp_err_to_name(ret != ESP_OK ? ret : ESP_FAIL));
    if (touch != NULL) {
        esp_lv_adapter_unregister_touch(touch);
    }
    if (display != NULL) {
        esp_lv_adapter_unregister_display(display);
    }
    if (adapter_initialized) {
        esp_lv_adapter_deinit();
    }
    if (brightness_initialized) {
        esp_board_device_deinit("lcd_brightness");
    }
    if (display_initialized) {
        esp_board_device_deinit("display_lcd");
    }
    if (touch_initialized) {
        esp_board_device_deinit("lcd_touch");
    }
    return ret != ESP_OK ? ret : ESP_FAIL;
}

void app_main(void)
{
    esp_err_t ret = display_start();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Display start failed: %s", esp_err_to_name(ret));
        return;
    }

    ppa_client_config_t ppa_srm_config = {
        .oper_type = PPA_OPERATION_SRM,
    };
    ESP_ERROR_CHECK(ppa_register_client(&ppa_srm_config, &ppa_srm_handle));

    ESP_ERROR_CHECK(esp_cache_get_alignment(MALLOC_CAP_SPIRAM, &data_cache_line_size));

    ret = esp_board_device_init("camera");
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Camera start failed: %s", esp_err_to_name(ret));
        return;
    }
    dev_camera_handle_t *camera_handle = NULL;
    ret = esp_board_device_get_handle("camera", (void **)&camera_handle);
    if (ret != ESP_OK || camera_handle == NULL || camera_handle->dev_path == NULL) {
        ESP_LOGE(TAG, "Camera handle unavailable: %s", esp_err_to_name(ret));
        esp_board_device_deinit("camera");
        return;
    }
    int video_cam_fd0 = app_video_open((char *)camera_handle->dev_path, APP_VIDEO_FMT);
    if (video_cam_fd0 < 0)
    {
        ESP_LOGE(TAG, "video cam open failed");
        return;
    }

    ESP_LOGI(TAG, "Using LVGL adapter managed frame buffers");
    void *camera_buf[2];
    for (int i = 0; i < 2; i++)
    {
        camera_buf[i] = heap_caps_aligned_calloc(
            data_cache_line_size,
            1,
            app_video_get_buf_size(),
            MALLOC_CAP_SPIRAM);
        if (camera_buf[i] == NULL) {
            ESP_LOGE(TAG, "Failed to allocate camera buffer");
            for (int j = 0; j < i; j++) {
                free(camera_buf[j]);
            }
            esp_board_device_deinit("camera");
            return;
        }
    }
    ESP_ERROR_CHECK(app_video_set_bufs(video_cam_fd0, 2, (void *)camera_buf));

    ESP_ERROR_CHECK(app_video_register_frame_operation_cb(camera_video_frame_operation));

    ESP_ERROR_CHECK(app_video_stream_task_start(video_cam_fd0, 0, NULL));

}

static void camera_video_frame_operation(
    uint8_t *camera_buf,
    uint8_t camera_buf_index,
    uint32_t camera_buf_hes,
    uint32_t camera_buf_ves,
    size_t camera_buf_len,
    void *user_data)
{
    if (!dummy_draw_enabled || dummy_mode_delay_flag)
    {
        return;
    }

    (void)camera_buf_index;
    (void)camera_buf_len;
    (void)user_data;

    const uint32_t display_width = s_display_width;
    const uint32_t display_height = s_display_height;

    const size_t bytes_per_pixel = APP_VIDEO_FMT == APP_VIDEO_FMT_RGB565 ? 2 : 3;
    const size_t frame_buffer_size = ALIGN_UP(display_width * display_height * bytes_per_pixel,
                                              data_cache_line_size);

    ppa_srm_oper_config_t srm_config = {
        .in.buffer = camera_buf,
        .in.pic_w = camera_buf_hes,
        .in.pic_h = camera_buf_ves,
        .in.srm_cm = APP_VIDEO_FMT == APP_VIDEO_FMT_RGB565 ? PPA_SRM_COLOR_MODE_RGB565 : PPA_SRM_COLOR_MODE_RGB888,

        .out.buffer_size = frame_buffer_size,
        .out.pic_w = display_width,
        .out.pic_h = display_height,
        .out.block_offset_x = 0,
        .out.block_offset_y = 0,
        .out.srm_cm = APP_VIDEO_FMT == APP_VIDEO_FMT_RGB565 ? PPA_SRM_COLOR_MODE_RGB565 : PPA_SRM_COLOR_MODE_RGB888,

        .rotation_angle = PPA_SRM_ROTATION_ANGLE_0,
        .mirror_x = 0,
        // Flip after demosaicing to preserve the sensor mode's Bayer order.
        .mirror_y = 1,
        .rgb_swap = 0,
        .byte_swap = 0,
        .mode = PPA_TRANS_MODE_BLOCKING,
    };

    if (!configure_preview_crop(&srm_config)) {
        ESP_LOGE(TAG, "Cannot scale camera frame to fit the LCD");
        return;
    }

    void *lcd_frame_buffer = esp_lv_adapter_dummy_draw_get_free_buf(s_display);
    if (lcd_frame_buffer == NULL) {
        ESP_LOGE(TAG, "No free LCD frame buffer");
        return;
    }
    srm_config.out.buffer = lcd_frame_buffer;

    esp_err_t ret = ppa_do_scale_rotate_mirror(ppa_srm_handle, &srm_config);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "PPA SRM failed: %d", ret);
        return;
    }

    if (dummy_draw_enabled && !dummy_mode_delay_flag)
    {
        ret = esp_lv_adapter_dummy_draw_flush_buf(s_display, lcd_frame_buffer);

        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "Dummy draw flush failed: %s", esp_err_to_name(ret));
            return;
        }
        if (s_pending_backlight != NULL) {
            ret = esp_custom_lcd_brightness_set(s_pending_backlight, 100);
            if (ret != ESP_OK) {
                ESP_LOGE(TAG, "Enable preview backlight failed: %s", esp_err_to_name(ret));
            }
            s_pending_backlight = NULL;
        }
    }
}
