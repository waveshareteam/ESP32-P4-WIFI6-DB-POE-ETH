#include "board_touch.h"

#include <Arduino.h>
#include <Wire.h>

#include "board_display.h"

namespace {

constexpr uint8_t gt911_addr_primary = 0x5D;
constexpr uint8_t gt911_addr_secondary = 0x14;
constexpr uint16_t gt911_reg_product_id = 0x8140;
constexpr uint16_t gt911_reg_point_info = 0x814E;
constexpr uint16_t gt911_reg_first_point = 0x8150;

static uint8_t gt911_address = 0;
static int touch_max_x = 0;
static int touch_max_y = 0;
static bool touch_pressed = false;
static int last_touch_x = 0;
static int last_touch_y = 0;

static bool gt911_write_reg(uint8_t addr, uint16_t reg, uint8_t value)
{
    Wire1.beginTransmission(addr);
    Wire1.write(static_cast<uint8_t>(reg >> 8));
    Wire1.write(static_cast<uint8_t>(reg & 0xFF));
    Wire1.write(value);
    return Wire1.endTransmission() == 0;
}

static bool gt911_read_regs(uint8_t addr, uint16_t reg, uint8_t *buf, size_t len)
{
    Wire1.beginTransmission(addr);
    Wire1.write(static_cast<uint8_t>(reg >> 8));
    Wire1.write(static_cast<uint8_t>(reg & 0xFF));
    if (Wire1.endTransmission(false) != 0) {
        return false;
    }

    const size_t received = Wire1.requestFrom(addr, len);
    if (received != len) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        buf[i] = static_cast<uint8_t>(Wire1.read());
    }
    return true;
}

static bool probe_gt911(uint8_t addr)
{
    uint8_t product_id[4] = {};
    if (!gt911_read_regs(addr, gt911_reg_product_id, product_id, sizeof(product_id))) {
        return false;
    }
    Serial.printf("Touch: GT911 detected at 0x%02X (ID=%c%c%c)\n", addr, product_id[0], product_id[1], product_id[2]);
    return true;
}

}  // namespace

bool board_touch_init(int max_x, int max_y)
{
    i2c_master_bus_handle_t bus = nullptr;
    if (!board_display_get_i2c_bus(&bus)) {
        return false;
    }

    touch_max_x = max_x;
    touch_max_y = max_y;
    touch_pressed = false;
    gt911_address = 0;

    if (probe_gt911(gt911_addr_primary)) {
        gt911_address = gt911_addr_primary;
    } else if (probe_gt911(gt911_addr_secondary)) {
        gt911_address = gt911_addr_secondary;
    } else {
        Serial.println("Touch: GT911 not found at 0x5D or 0x14");
        return false;
    }

    gt911_write_reg(gt911_address, gt911_reg_point_info, 0x00);
    return true;
}

bool board_touch_read(int *x, int *y)
{
    if ((gt911_address == 0) || (x == nullptr) || (y == nullptr)) {
        return false;
    }

    uint8_t status = 0;
    if (!gt911_read_regs(gt911_address, gt911_reg_point_info, &status, 1)) {
        return touch_pressed;
    }

    if ((status & 0x80U) == 0) {
        if (touch_pressed) {
            *x = last_touch_x;
            *y = last_touch_y;
        }
        return touch_pressed;
    }

    const uint8_t points = status & 0x0FU;
    if (points > 0 && points <= 5) {
        uint8_t data[4] = {};
        if (gt911_read_regs(gt911_address, gt911_reg_first_point, data, sizeof(data))) {
            int raw_x = static_cast<int>(data[0] | (static_cast<uint16_t>(data[1]) << 8));
            int raw_y = static_cast<int>(data[2] | (static_cast<uint16_t>(data[3]) << 8));
            if (touch_max_x > 0 && raw_x >= touch_max_x) {
                raw_x = touch_max_x - 1;
            }
            if (touch_max_y > 0 && raw_y >= touch_max_y) {
                raw_y = touch_max_y - 1;
            }
            last_touch_x = raw_x;
            last_touch_y = raw_y;
            touch_pressed = true;
        }
    } else {
        touch_pressed = false;
    }

    gt911_write_reg(gt911_address, gt911_reg_point_info, 0x00);
    *x = last_touch_x;
    *y = last_touch_y;
    return touch_pressed;
}
