/**
 * MIPI-CSI camera to MIPI-DSI LCD example for the Waveshare ESP32-P4-WIFI6-DB-POE-ETH.
 *
 * Change `selected_panel` below to match the connected Waveshare MIPI-DSI screen:
 *   - BOARD_LCD_5_DSI_TOUCH_A     (5-DSI-TOUCH-A,    HX8394,   720x1280)
 *   - BOARD_LCD_7_DSI_TOUCH_A     (7-DSI-TOUCH-A,    ILI9881C, 720x1280)
 *   - BOARD_LCD_8_DSI_TOUCH_A     (8-DSI-TOUCH-A,    JD9365,   800x1280)
 *   - BOARD_LCD_10_1_DSI_TOUCH_A  (10.1-DSI-TOUCH-A, JD9365,   800x1280)
 */

#include <Arduino.h>
#include <ESP_Video.h>
#include <board_display.h>
#include <cstring>
#include <esp_rom_sys.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

static constexpr board_lcd_panel_t selected_panel = BOARD_LCD_7_DSI_TOUCH_A;

static constexpr size_t lcd_bytes_per_pixel = sizeof(uint16_t);
static constexpr size_t display_buffer_count = 3;
static constexpr size_t capture_buffer_count = 2;

static ESPVideoClass video;
static ESPVideoCaptureDevClass capture_device;
static board_display_info_t display = {};
static void *display_buffers[display_buffer_count] = {};
static size_t display_buffer_index = 0;
static SemaphoreHandle_t display_refresh_semaphore = nullptr;
static bool camera_started = false;

static bool check_esp_err(esp_err_t err, const char *message)
{
    if (err == ESP_OK) {
        return true;
    }

    Serial.printf("%s: %s\n", message, esp_err_to_name(err));
    return false;
}

static bool IRAM_ATTR lcd_frame_complete_callback(esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t *, void *)
{
    BaseType_t high_task_woken = pdFALSE;
    xSemaphoreGiveFromISR(display_refresh_semaphore, &high_task_woken);
    return high_task_woken == pdTRUE;
}

static bool start_lcd()
{
    if (!board_display_init(selected_panel, display_buffer_count, &display)) {
        return false;
    }

    if (!check_esp_err(esp_lcd_dpi_panel_get_frame_buffer(display.panel, display_buffer_count, &display_buffers[0],
                                                          &display_buffers[1], &display_buffers[2]),
                       "LCD frame buffer query failed")) {
        return false;
    }

    display_refresh_semaphore = xSemaphoreCreateBinary();
    if (display_refresh_semaphore == nullptr) {
        Serial.println("LCD refresh semaphore creation failed");
        return false;
    }

    esp_lcd_dpi_panel_event_callbacks_t display_callbacks = {};
    display_callbacks.on_frame_buf_complete = lcd_frame_complete_callback;
    if (!check_esp_err(esp_lcd_dpi_panel_register_event_callbacks(display.panel, &display_callbacks, nullptr),
                       "LCD refresh callback registration failed")) {
        return false;
    }

    display_buffer_index = 0;
    return true;
}

static bool start_camera()
{
    i2c_master_bus_handle_t board_i2c_bus = nullptr;
    if (!board_display_get_i2c_bus(&board_i2c_bus)) {
        Serial.println("Camera I2C bus acquisition failed");
        return false;
    }

    Serial.println("Initializing OV5647 SCCB");
    ESPVideoCamConfigClass camera_config;
    if (!camera_config.begin(board_i2c_bus, BOARD_I2C_FREQUENCY_HZ)) {
        Serial.println("Camera SCCB initialization failed");
        return false;
    }

    ESPVideoCSIConfigClass csi_config;
    Serial.println("Configuring MIPI-CSI");
    if (!csi_config.begin(camera_config)) {
        Serial.println("MIPI-CSI configuration failed");
        return false;
    }
    Serial.println("Initializing OV5647");
    if (!video.begin(csi_config)) {
        Serial.println("OV5647 initialization failed");
        return false;
    }
    Serial.println("Opening camera capture device");
    if (!capture_device.begin(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, capture_buffer_count)) {
        Serial.println("Camera capture device open failed");
        return false;
    }
    if (!capture_device.setFormat(ESP_VIDEO_FORMAT_RGB565)) {
        Serial.println("Camera RGB565 format configuration failed");
        return false;
    }
    if (!capture_device.startCapture()) {
        Serial.println("Camera capture start failed");
        return false;
    }

    return true;
}

static bool copy_frame_to_display_buffer(const ESPVideoBufferClass &buffer, void *display_buffer)
{
    const int frame_width = static_cast<int>(buffer.getWidth());
    const int frame_height = static_cast<int>(buffer.getHeight());
    if ((frame_width <= 0) || (frame_height <= 0)) {
        Serial.printf("Unsupported frame size: %d x %d\n", frame_width, frame_height);
        return false;
    }

    const int draw_width = min(frame_width, display.width);
    const int draw_height = min(frame_height, display.height);
    const int source_x = (frame_width - draw_width) / 2;
    const int source_y = (frame_height - draw_height) / 2;
    const int destination_x = (display.width - draw_width) / 2;
    const int destination_y = (display.height - draw_height) / 2;
    const size_t source_row_size = static_cast<size_t>(frame_width) * lcd_bytes_per_pixel;
    const size_t source_offset =
        static_cast<size_t>(source_y) * source_row_size + static_cast<size_t>(source_x) * lcd_bytes_per_pixel;
    const size_t required_buffer_size = source_offset + static_cast<size_t>(draw_height - 1) * source_row_size +
                                        static_cast<size_t>(draw_width) * lcd_bytes_per_pixel;
    if (buffer.size() < required_buffer_size) {
        Serial.printf("Camera frame is truncated: %lu < %lu bytes\n", static_cast<unsigned long>(buffer.size()),
                      static_cast<unsigned long>(required_buffer_size));
        return false;
    }

    uint8_t *destination_buffer = static_cast<uint8_t *>(display_buffer);
    const size_t destination_row_size = static_cast<size_t>(display.width) * lcd_bytes_per_pixel;
    if (destination_y > 0) {
        memset(destination_buffer, 0, static_cast<size_t>(destination_y) * destination_row_size);
    }
    if (destination_y + draw_height < display.height) {
        memset(destination_buffer + static_cast<size_t>(destination_y + draw_height) * destination_row_size, 0,
               static_cast<size_t>(display.height - destination_y - draw_height) * destination_row_size);
    }

    const uint8_t *source_buffer = buffer.data() + source_offset;
    for (int row = 0; row < draw_height; ++row) {
        uint8_t *destination_row = destination_buffer + static_cast<size_t>(destination_y + row) * destination_row_size;
        if (destination_x > 0) {
            memset(destination_row, 0, static_cast<size_t>(destination_x) * lcd_bytes_per_pixel);
        }
        destination_row += static_cast<size_t>(destination_x) * lcd_bytes_per_pixel;
        const size_t draw_row_size = static_cast<size_t>(draw_width) * lcd_bytes_per_pixel;
        memcpy(destination_row, source_buffer + static_cast<size_t>(row) * source_row_size, draw_row_size);
        if (destination_x + draw_width < display.width) {
            memset(destination_row + draw_row_size, 0,
                   static_cast<size_t>(display.width - destination_x - draw_width) * lcd_bytes_per_pixel);
        }
    }

    return true;
}

static bool display_camera_frame(const ESPVideoBufferClass &buffer)
{
    const size_t next_buffer_index = (display_buffer_index + 1) % display_buffer_count;
    if (!copy_frame_to_display_buffer(buffer, display_buffers[next_buffer_index])) {
        return false;
    }

    if (!check_esp_err(esp_lcd_panel_draw_bitmap(display.panel, 0, 0, display.width, display.height,
                                                 display_buffers[next_buffer_index]),
                       "LCD frame switch failed")) {
        return false;
    }

    display_buffer_index = next_buffer_index;
    return true;
}

static bool wait_for_next_display_refresh()
{
    return xSemaphoreTake(display_refresh_semaphore, portMAX_DELAY) == pdTRUE;
}

void setup()
{
    esp_rom_printf("Starting MIPI-CSI display test\n");
    Serial.begin(115200);
    delay(1000);
    Serial.println("Serial initialized");

    if (!start_lcd()) {
        return;
    }
    camera_started = start_camera();
    if (camera_started) {
        Serial.println("OV5647 direct display started");
    }
}

void loop()
{
    if (!camera_started) {
        delay(1000);
        return;
    }

    if (!wait_for_next_display_refresh()) {
        Serial.println("LCD refresh synchronization failed");
        delay(10);
        return;
    }

    ESPVideoBufferClass buffer = capture_device.captureBuffer();
    if (!buffer.valid()) {
        Serial.println("Camera capture failed");
        delay(10);
        return;
    }

    if (!display_camera_frame(buffer)) {
        delay(10);
    }
}
