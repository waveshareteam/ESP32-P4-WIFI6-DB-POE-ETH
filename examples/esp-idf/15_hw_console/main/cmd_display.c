#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_board_device.h"
#include "esp_check.h"
#include "esp_console.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"
#include "esp_log.h"
#include "dev_display_lcd.h"
#include "dev_lcd_touch.h"
#include "lcd_brightness.h"
#include "cmd_display.h"
#include "jobs.h"
#include "report.h"

static const char *TAG = "display";
#define STRIP_LINES 32
#define EVTEST_TOUCH_COUNT 5
#define EVTEST_BRUSH_SIZE 8
#define EVTEST_TARGET_COUNT 5
#define EVTEST_TARGET_INSET 40
#define EVTEST_TARGET_ARM 20
#define EVTEST_TARGET_HIT 40

static const uint16_t s_evtest_colors[EVTEST_TOUCH_COUNT] = { 0xFFE0, 0x07FF, 0xF81F, 0xFD20, 0xFFFF };

typedef struct {
    bool down[EVTEST_TOUCH_COUNT];
    uint16_t last_x[EVTEST_TOUCH_COUNT];
    uint16_t last_y[EVTEST_TOUCH_COUNT];
    int target_x[EVTEST_TARGET_COUNT];
    int target_y[EVTEST_TARGET_COUNT];
    bool target_hit[EVTEST_TARGET_COUNT];
    int target_hits;
    uint16_t brush[EVTEST_BRUSH_SIZE * EVTEST_BRUSH_SIZE];
    uint16_t target_buf[(2 * EVTEST_TARGET_ARM + 1) * 3];
} evtest_ctx_t;

static esp_lcd_panel_handle_t s_panel;
static uint16_t s_w;
static uint16_t s_h;
static void *s_brightness;
static esp_lcd_touch_handle_t s_touch;
static uint16_t *s_evtest_clear_frame;

static void evtest_fill_rect(evtest_ctx_t *ctx, int x0, int y0, int x1, int y1, uint16_t color)
{
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > s_w) x1 = s_w;
    if (y1 > s_h) y1 = s_h;
    int count = (x1 - x0) * (y1 - y0);
    if (count <= 0 || count > (int)(sizeof(ctx->target_buf) / sizeof(ctx->target_buf[0]))) return;
    for (int i = 0; i < count; i++) ctx->target_buf[i] = color;
    esp_lcd_panel_draw_bitmap(s_panel, x0, y0, x1, y1, ctx->target_buf);
}

static void evtest_draw_target(evtest_ctx_t *ctx, int index, uint16_t color)
{
    int x = ctx->target_x[index];
    int y = ctx->target_y[index];
    evtest_fill_rect(ctx, x - EVTEST_TARGET_ARM, y - 1, x + EVTEST_TARGET_ARM + 1, y + 2, color);
    evtest_fill_rect(ctx, x - 1, y - EVTEST_TARGET_ARM, x + 2, y + EVTEST_TARGET_ARM + 1, color);
}

static void evtest_frame_target(uint16_t *frame, int x, int y, uint16_t color)
{
    for (int offset = -EVTEST_TARGET_ARM; offset <= EVTEST_TARGET_ARM; offset++) {
        for (int thickness = -1; thickness <= 1; thickness++) {
            int px = x + offset;
            int py = y + thickness;
            if (px >= 0 && px < s_w && py >= 0 && py < s_h) frame[py * s_w + px] = color;
            px = x + thickness;
            py = y + offset;
            if (px >= 0 && px < s_w && py >= 0 && py < s_h) frame[py * s_w + px] = color;
        }
    }
}

static void evtest_check_targets(evtest_ctx_t *ctx, int x, int y)
{
    for (int i = 0; i < EVTEST_TARGET_COUNT; i++) {
        if (ctx->target_hit[i] || abs(x - ctx->target_x[i]) > EVTEST_TARGET_HIT ||
                abs(y - ctx->target_y[i]) > EVTEST_TARGET_HIT) continue;
        ctx->target_hit[i] = true;
        ctx->target_hits++;
        evtest_draw_target(ctx, i, 0x07E0);
        printf("evtest: target %d/%d hit at x=%d y=%d\n", ctx->target_hits, EVTEST_TARGET_COUNT, x, y);
        if (ctx->target_hits == EVTEST_TARGET_COUNT) {
            printf("evtest: all targets hit, lcd.touch PASS (keep drawing or kill <id>)\n");
            report_set("lcd.touch", REPORT_PASS, "5/5 targets", NULL);
        }
    }
}

static esp_err_t touch_ensure(void)
{
    if (s_touch) {
        return ESP_OK;
    }
    esp_err_t ret = esp_board_device_init("lcd_touch");
    if (ret != ESP_OK) {
        return ret;
    }

    dev_lcd_touch_handles_t *handles = NULL;
    ret = esp_board_device_get_handle("lcd_touch", (void **)&handles);
    if (ret != ESP_OK || !handles || !handles->touch_handle) {
        esp_board_device_deinit("lcd_touch");
        return ret != ESP_OK ? ret : ESP_ERR_INVALID_STATE;
    }
    s_touch = handles->touch_handle;
    return ESP_OK;
}

esp_err_t display_ensure(esp_lcd_panel_handle_t *panel, uint16_t *width, uint16_t *height)
{
    if (!s_panel) {
        // Initialize touch first so the panel and backlight can share its I2C bus.
        esp_err_t touch_ret = touch_ensure();
        if (touch_ret != ESP_OK) {
            ESP_LOGW(TAG, "Touch initialization failed: %s", esp_err_to_name(touch_ret));
        }
        ESP_RETURN_ON_ERROR(esp_board_device_init("display_lcd"), TAG, "display_lcd");
        dev_display_lcd_handles_t *h = NULL;
        ESP_RETURN_ON_ERROR(esp_board_device_get_handle("display_lcd", (void **)&h), TAG, "handle");
        dev_display_lcd_config_t *cfg = NULL;
        ESP_RETURN_ON_ERROR(esp_board_device_get_config("display_lcd", (void **)&cfg), TAG, "config");
        s_panel = h->panel_handle;
        s_w = cfg->lcd_width;
        s_h = cfg->lcd_height;
        if (esp_board_device_init("lcd_brightness") == ESP_OK) {
            esp_board_device_get_handle("lcd_brightness", &s_brightness);
        }
        printf("lcd %ux%u ready\n", s_w, s_h);
    }
    if (panel) {
        *panel = s_panel;
    }
    if (width) {
        *width = s_w;
    }
    if (height) {
        *height = s_h;
    }
    return ESP_OK;
}

/* RGB565 */
static uint16_t pattern_pixel(const char *pattern, int x, int y)
{
    static const uint16_t bars[8] = { 0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000 };
    if (strcmp(pattern, "colorbar") == 0) {
        return bars[(x * 8) / s_w];
    }
    if (strcmp(pattern, "checker") == 0) {
        return (((x / 32) + (y / 32)) & 1) ? 0xFFFF : 0x0000;
    }
    if (strcmp(pattern, "red") == 0) {
        return 0xF800;
    }
    if (strcmp(pattern, "green") == 0) {
        return 0x07E0;
    }
    if (strcmp(pattern, "blue") == 0) {
        return 0x001F;
    }
    if (strcmp(pattern, "white") == 0) {
        return 0xFFFF;
    }
    return 0x0000; /* black */
}

/* fbtest colorbar|red|green|blue|white|black|checker */
static int cmd_fbtest(int argc, char **argv)
{
    const char *pattern = argc > 1 ? argv[1] : "colorbar";
    if (display_ensure(NULL, NULL, NULL) != ESP_OK) {
        return 1;
    }
    if (!res_lock(RES_LCD, "fbtest")) {
        return 1;
    }
    size_t strip_bytes = (size_t)s_w * STRIP_LINES * 2;
    uint16_t *strip = heap_caps_malloc(strip_bytes, MALLOC_CAP_SPIRAM);
    if (!strip) {
        res_unlock(RES_LCD);
        return 1;
    }
    for (int y0 = 0; y0 < s_h; y0 += STRIP_LINES) {
        int lines = (y0 + STRIP_LINES <= s_h) ? STRIP_LINES : s_h - y0;
        for (int y = 0; y < lines; y++) {
            for (int x = 0; x < s_w; x++) {
                strip[y * s_w + x] = pattern_pixel(pattern, x, y0 + y);
            }
        }
        esp_lcd_panel_draw_bitmap(s_panel, 0, y0, s_w, y0 + lines, strip);
    }
    free(strip);
    res_unlock(RES_LCD);
    char note[48];
    snprintf(note, sizeof(note), "%s shown, check visually", pattern);
    report_set("lcd.pattern", REPORT_MANUAL, NULL, note);
    return 0;
}

static int cmd_backlight(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: backlight <0-100>\n");
        return 1;
    }
    if (display_ensure(NULL, NULL, NULL) != ESP_OK || !s_brightness) {
        printf("brightness device unavailable\n");
        return 1;
    }
    int pct = atoi(argv[1]);
    if (pct < 0 || pct > 100) {
        printf("usage: backlight <0-100>\n");
        return 1;
    }
    esp_err_t err = esp_custom_lcd_brightness_set(s_brightness, pct);
    if (err != ESP_OK) {
        printf("failed: %s\n", esp_err_to_name(err));
        return 1;
    }
    report_set("lcd.backlight", REPORT_MANUAL, NULL, "check brightness change");
    return 0;
}

static void evtest_draw_point(evtest_ctx_t *ctx, uint16_t x, uint16_t y, uint16_t color)
{
    int x0 = (int)x - EVTEST_BRUSH_SIZE / 2;
    int y0 = (int)y - EVTEST_BRUSH_SIZE / 2;
    int x1 = x0 + EVTEST_BRUSH_SIZE;
    int y1 = y0 + EVTEST_BRUSH_SIZE;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > s_w) x1 = s_w;
    if (y1 > s_h) y1 = s_h;
    int width = x1 - x0;
    int height = y1 - y0;
    if (width <= 0 || height <= 0) return;
    for (int i = 0; i < width * height; i++) ctx->brush[i] = color;
    esp_lcd_panel_draw_bitmap(s_panel, x0, y0, x1, y1, ctx->brush);
}

static void evtest_draw_line(evtest_ctx_t *ctx, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    int dx = abs((int)x1 - x0);
    int dy = abs((int)y1 - y0);
    int steps = (dx > dy ? dx : dy) / (EVTEST_BRUSH_SIZE / 2);
    for (int step = 0; step <= steps; step++) {
        uint16_t x = steps ? x0 + ((int)x1 - x0) * step / steps : x1;
        uint16_t y = steps ? y0 + ((int)y1 - y0) * step / steps : y1;
        evtest_draw_point(ctx, x, y, color);
    }
}

/* evtest: background job printing and drawing touch points until killed */
static bool evtest_iter(void *ctx)
{
    evtest_ctx_t *ev = ctx;
    esp_lcd_touch_point_data_t points[EVTEST_TOUCH_COUNT];
    bool active[EVTEST_TOUCH_COUNT] = { false };
    uint8_t n = 0;
    if (esp_lcd_touch_read_data(s_touch) != ESP_OK ||
            esp_lcd_touch_get_data(s_touch, points, &n, EVTEST_TOUCH_COUNT) != ESP_OK) {
        n = 0;
    }
    for (int i = 0; i < n; i++) {
        uint8_t track_id = points[i].track_id;
        if (track_id >= EVTEST_TOUCH_COUNT) continue;
        uint16_t px = points[i].x < s_w ? points[i].x : s_w - 1;
        uint16_t py = points[i].y < s_h ? points[i].y : s_h - 1;
        active[track_id] = true;
        if (ev->down[track_id]) {
            evtest_draw_line(ev, ev->last_x[track_id], ev->last_y[track_id], px, py, s_evtest_colors[track_id]);
        } else {
            printf("touch[%u] down x=%u y=%u\n", track_id, px, py);
            evtest_draw_point(ev, px, py, s_evtest_colors[track_id]);
        }
        ev->last_x[track_id] = px;
        ev->last_y[track_id] = py;
        evtest_check_targets(ev, px, py);
    }
    for (int i = 0; i < EVTEST_TOUCH_COUNT; i++) {
        if (ev->down[i] && !active[i]) printf("touch[%d] up\n", i);
        ev->down[i] = active[i];
    }
    /* GT911 can report false points when polled more frequently than 20 ms. */
    vTaskDelay(pdMS_TO_TICKS(20));
    return true;
}

static void evtest_cleanup(void *ctx) { free(ctx); }

static int cmd_evtest(int argc, char **argv)
{
    if (display_ensure(NULL, NULL, NULL) != ESP_OK) {
        printf("display init failed\n");
        return 1;
    }
    if (touch_ensure() != ESP_OK) {
        printf("touch init failed (GT911 not found on I2C?)\n");
        report_set("lcd.touch", REPORT_FAIL, NULL, "init failed");
        return 1;
    }
    evtest_ctx_t *ev = calloc(1, sizeof(*ev));
    if (ev == NULL) return 1;
    const int target_x[EVTEST_TARGET_COUNT] = {
        EVTEST_TARGET_INSET, s_w - EVTEST_TARGET_INSET,
        EVTEST_TARGET_INSET, s_w - EVTEST_TARGET_INSET, s_w / 2
    };
    const int target_y[EVTEST_TARGET_COUNT] = {
        EVTEST_TARGET_INSET, EVTEST_TARGET_INSET,
        s_h - EVTEST_TARGET_INSET, s_h - EVTEST_TARGET_INSET, s_h / 2
    };
    memcpy(ev->target_x, target_x, sizeof(target_x));
    memcpy(ev->target_y, target_y, sizeof(target_y));
    if (!res_lock(RES_LCD, "evtest")) {
        free(ev);
        return 1;
    }
    size_t frame_bytes = (size_t)s_w * s_h * sizeof(uint16_t);
    if (s_evtest_clear_frame == NULL) {
        s_evtest_clear_frame = heap_caps_calloc(1, frame_bytes, MALLOC_CAP_SPIRAM);
    }
    if (s_evtest_clear_frame == NULL) {
        res_unlock(RES_LCD);
        free(ev);
        printf("failed to allocate %u-byte clear frame\n", (unsigned)frame_bytes);
        return 1;
    }
    memset(s_evtest_clear_frame, 0, frame_bytes);
    for (int i = 0; i < EVTEST_TARGET_COUNT; i++) {
        evtest_frame_target(s_evtest_clear_frame, ev->target_x[i], ev->target_y[i], 0xF800);
    }
    esp_err_t draw_err = esp_lcd_panel_draw_bitmap(s_panel, 0, 0, s_w, s_h, s_evtest_clear_frame);
    if (draw_err != ESP_OK) {
        res_unlock(RES_LCD);
        free(ev);
        printf("failed to clear display: %s\n", esp_err_to_name(draw_err));
        return 1;
    }
    res_unlock(RES_LCD);
    job_desc_t d = {
        .name = "evtest",
        .iter = evtest_iter,
        .cleanup = evtest_cleanup,
        .ctx = ev,
        .stack_size = 4096,
        .res = RES_LCD,
    };
    if (job_start(&d) < 0) {
        free(ev);
        return 1;
    }
    printf("draw on the panel and touch the 5 red targets; stop with: kill <id>\n");
    report_set("lcd.touch", REPORT_MANUAL, NULL, "touch the 5 targets");
    return 0;
}

void register_display_commands(void)
{
    const esp_console_cmd_t cmds[] = {
        { .command = "fbtest",    .help = "Fill the panel. Usage: fbtest colorbar|red|green|blue|white|black|checker", .func = cmd_fbtest },
        { .command = "backlight", .help = "Set backlight. Usage: backlight <0-100>", .func = cmd_backlight },
        { .command = "evtest",    .help = "Touch drawing board with 5 targets, until killed", .func = cmd_evtest },
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&cmds[i]));
    }
}
