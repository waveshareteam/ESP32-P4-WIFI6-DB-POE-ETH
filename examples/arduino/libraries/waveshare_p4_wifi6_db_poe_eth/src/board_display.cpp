#include "board_display.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_idf_version.h>
#include <esp_lcd_panel_io.h>
#include <esp_ldo_regulator.h>

#include "drivers/board_lcd_vendor_types.h"
#include "drivers/esp_lcd_hx8394.h"
#include "drivers/esp_lcd_ili9881c.h"
#include "drivers/esp_lcd_jd9365.h"

namespace {

constexpr int dsi_phy_ldo_channel = 3;
constexpr int dsi_phy_ldo_voltage_mv = 2500;
constexpr uint8_t lcd_backlight_mode_register = 0x95;
constexpr uint32_t lcd_backlight_setup_delay_ms = 100;
constexpr uint32_t lcd_backlight_startup_delay_ms = 1000;

struct panel_profile_t {
    int width;
    int height;
    float lane_bit_rate_mbps;
    float dpi_clock_freq_mhz;
    esp_lcd_video_timing_t timing;
    bool use_dma2d;
};

static bool board_i2c_started = false;
static i2c_master_bus_handle_t board_i2c_bus = nullptr;
static esp_ldo_channel_handle_t dsi_phy_ldo = nullptr;
static esp_lcd_dsi_bus_handle_t dsi_bus = nullptr;
static esp_lcd_panel_io_handle_t dbi_io = nullptr;
static esp_lcd_panel_handle_t lcd_panel = nullptr;

static bool get_panel_profile(board_lcd_panel_t panel, panel_profile_t *out)
{
    switch (panel) {
    case BOARD_LCD_5_DSI_TOUCH_A:
        *out = {720, 1280, 700.0f, 58.0f, {720, 1280, 20, 20, 40, 4, 10, 24}, true};
        return true;
    case BOARD_LCD_7_DSI_TOUCH_A:
        *out = {720, 1280, 1000.0f, 80.0f, {720, 1280, 50, 239, 33, 30, 20, 2}, true};
        return true;
    case BOARD_LCD_8_DSI_TOUCH_A:
    case BOARD_LCD_10_1_DSI_TOUCH_A:
        *out = {800, 1280, 1500.0f, 80.0f, {800, 1280, 20, 20, 40, 4, 10, 30}, false};
        return true;
    default:
        return false;
    }
}

static bool ensure_board_i2c()
{
    if (board_i2c_started) {
        return true;
    }

    if (!Wire1.begin(BOARD_I2C_SDA, BOARD_I2C_SCL, BOARD_I2C_FREQUENCY_HZ)) {
        Serial.println("LCD: Wire1.begin() failed");
        return false;
    }

    const esp_err_t err = i2c_master_get_bus_handle(static_cast<i2c_port_num_t>(BOARD_I2C_PORT), &board_i2c_bus);
    if (err != ESP_OK) {
        Serial.printf("LCD: I2C bus handle acquisition failed: %s\n", esp_err_to_name(err));
        return false;
    }

    board_i2c_started = true;
    return true;
}

static bool write_backlight_register(uint8_t reg, uint8_t value)
{
    if (!ensure_board_i2c()) {
        return false;
    }

    Wire1.beginTransmission(LCD_BACKLIGHT_I2C_ADDRESS);
    Wire1.write(reg);
    Wire1.write(value);
    const uint8_t err = Wire1.endTransmission();
    if (err != 0) {
        Serial.printf("LCD: backlight write failed (reg=0x%02X, err=%u)\n", reg, err);
        return false;
    }
    return true;
}

static bool init_backlight_chip()
{
    if (!write_backlight_register(LCD_BACKLIGHT_I2C_REGISTER, 0x00)) {
        return false;
    }
    if (!write_backlight_register(lcd_backlight_mode_register, 0x11)) {
        return false;
    }
    if (!write_backlight_register(lcd_backlight_mode_register, 0x17)) {
        return false;
    }
    if (!write_backlight_register(LCD_BACKLIGHT_I2C_REGISTER, 0x00)) {
        return false;
    }
    delay(lcd_backlight_setup_delay_ms);
    if (!write_backlight_register(LCD_BACKLIGHT_I2C_REGISTER, 0xFF)) {
        return false;
    }
    delay(lcd_backlight_startup_delay_ms);
    return true;
}

static void cleanup_lcd()
{
    if (lcd_panel != nullptr) {
        esp_lcd_panel_del(lcd_panel);
        lcd_panel = nullptr;
    }
    if (dbi_io != nullptr) {
        esp_lcd_panel_io_del(dbi_io);
        dbi_io = nullptr;
    }
    if (dsi_bus != nullptr) {
        esp_lcd_del_dsi_bus(dsi_bus);
        dsi_bus = nullptr;
    }
    if (dsi_phy_ldo != nullptr) {
        esp_ldo_release_channel(dsi_phy_ldo);
        dsi_phy_ldo = nullptr;
    }
}

static bool check_err(esp_err_t err, const char *stage)
{
    if (err == ESP_OK) {
        return true;
    }
    Serial.printf("LCD: %s failed: %s\n", stage, esp_err_to_name(err));
    return false;
}

}  // namespace

bool board_display_get_i2c_bus(i2c_master_bus_handle_t *bus)
{
    if ((bus == nullptr) || !ensure_board_i2c()) {
        return false;
    }
    *bus = board_i2c_bus;
    return true;
}

bool board_display_set_backlight(uint8_t brightness)
{
    return write_backlight_register(LCD_BACKLIGHT_I2C_REGISTER, brightness);
}

bool board_display_init(board_lcd_panel_t panel, uint8_t num_fbs, board_display_info_t *info)
{
    if (info == nullptr) {
        return false;
    }
    *info = {};

    panel_profile_t profile = {};
    if (!get_panel_profile(panel, &profile)) {
        Serial.println("LCD: unsupported panel type");
        return false;
    }

    if (!init_backlight_chip()) {
        return false;
    }

    const esp_ldo_channel_config_t ldo_config = {
        .chan_id = dsi_phy_ldo_channel,
        .voltage_mv = dsi_phy_ldo_voltage_mv,
    };
    if (!check_err(esp_ldo_acquire_channel(&ldo_config, &dsi_phy_ldo), "DSI PHY LDO acquire")) {
        return false;
    }

    esp_lcd_dsi_bus_config_t dsi_bus_config = {};
    dsi_bus_config.bus_id = 0;
    dsi_bus_config.num_data_lanes = 2;
    dsi_bus_config.phy_clk_src = MIPI_DSI_PHY_PLLREF_CLK_SRC_DEFAULT;
    dsi_bus_config.lane_bit_rate_mbps = profile.lane_bit_rate_mbps;
    if (!check_err(esp_lcd_new_dsi_bus(&dsi_bus_config, &dsi_bus), "DSI bus creation")) {
        cleanup_lcd();
        return false;
    }

    const esp_lcd_dbi_io_config_t dbi_config = {
        .virtual_channel = 0,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    if (!check_err(esp_lcd_new_panel_io_dbi(dsi_bus, &dbi_config, &dbi_io), "DBI IO creation")) {
        cleanup_lcd();
        return false;
    }

    esp_lcd_dpi_panel_config_t dpi_config = {};
    dpi_config.virtual_channel = 0;
    dpi_config.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
    dpi_config.dpi_clock_freq_mhz = profile.dpi_clock_freq_mhz;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 0, 0)
    dpi_config.in_color_format = LCD_COLOR_FMT_RGB565;
#else
    dpi_config.pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565;
#endif
    dpi_config.num_fbs = (num_fbs > 0) ? num_fbs : 1;
    dpi_config.video_timing = profile.timing;
#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(6, 0, 0)
    dpi_config.flags.use_dma2d = profile.use_dma2d;
#endif

    board_lcd_vendor_config_t vendor_config = {};
    vendor_config.hor_res = profile.width;
    vendor_config.ver_res = profile.height;
    vendor_config.mipi_config.lane_num = 2;
    vendor_config.mipi_config.dsi_bus = dsi_bus;
    vendor_config.mipi_config.dpi_config = &dpi_config;

    esp_lcd_panel_dev_config_t panel_config = {};
    panel_config.reset_gpio_num = GPIO_NUM_NC;
    panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
    panel_config.data_endian = LCD_RGB_DATA_ENDIAN_LITTLE;
    panel_config.bits_per_pixel = 16;
    panel_config.flags.reset_active_high = 0;
    panel_config.vendor_config = &vendor_config;

    esp_err_t err = ESP_ERR_INVALID_ARG;
    if (panel == BOARD_LCD_7_DSI_TOUCH_A) {
        err = board_esp_lcd_new_panel_ili9881c(dbi_io, &panel_config, &lcd_panel);
    } else if (panel == BOARD_LCD_5_DSI_TOUCH_A) {
        err = board_esp_lcd_new_panel_hx8394(dbi_io, &panel_config, &lcd_panel);
    } else {
        uint32_t init_cmds_size = 0;
        vendor_config.init_cmds = board_jd9365_get_init_cmds(panel, &init_cmds_size);
        vendor_config.init_cmds_size = init_cmds_size;
        err = board_esp_lcd_new_panel_jd9365(dbi_io, &panel_config, &lcd_panel);
    }
    if (!check_err(err, "panel creation")) {
        cleanup_lcd();
        return false;
    }

    if (!check_err(esp_lcd_panel_reset(lcd_panel), "panel reset") ||
        !check_err(esp_lcd_panel_init(lcd_panel), "panel init") ||
        !check_err(esp_lcd_panel_disp_on_off(lcd_panel, true), "display on")) {
        cleanup_lcd();
        return false;
    }

    if (!board_display_set_backlight(255)) {
        cleanup_lcd();
        return false;
    }

    info->panel = lcd_panel;
    info->width = profile.width;
    info->height = profile.height;
    Serial.printf("LCD: start complete (%d x %d)\n", info->width, info->height);
    return true;
}
