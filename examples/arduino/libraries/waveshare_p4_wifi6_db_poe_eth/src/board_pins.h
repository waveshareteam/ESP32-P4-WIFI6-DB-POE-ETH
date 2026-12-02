#pragma once

#include <Arduino.h>

// Shared board I2C bus (ES8311, GT911, LCD backlight, camera SCCB).
#ifndef BOARD_I2C_SDA
#define BOARD_I2C_SDA 7
#endif
#ifndef BOARD_I2C_SCL
#define BOARD_I2C_SCL 8
#endif
#ifndef BOARD_I2C_PORT
#define BOARD_I2C_PORT 1
#endif
#ifndef BOARD_I2C_FREQUENCY_HZ
#define BOARD_I2C_FREQUENCY_HZ 400000
#endif

// LCD I2C backlight controller.
#ifndef LCD_BACKLIGHT_I2C_ADDRESS
#define LCD_BACKLIGHT_I2C_ADDRESS 0x45
#endif
#ifndef LCD_BACKLIGHT_I2C_REGISTER
#define LCD_BACKLIGHT_I2C_REGISTER 0x96
#endif

// ES8311 audio codec and speaker amplifier.
#ifndef I2S_DOUT
#define I2S_DOUT 9
#endif
#ifndef I2S_LRCLK
#define I2S_LRCLK 10
#endif
#ifndef I2S_DIN
#define I2S_DIN 11
#endif
#ifndef I2S_BCLK
#define I2S_BCLK 12
#endif
#ifndef I2S_MCLK
#define I2S_MCLK 13
#endif
#ifndef PA_POWER
#define PA_POWER 53
#endif

// microSD card slot (SDMMC slot 0, 4-bit mode).
#ifndef BOARD_SDMMC_SLOT
#define BOARD_SDMMC_SLOT 0
#endif
#ifndef BOARD_SDMMC_CLK
#define BOARD_SDMMC_CLK 43
#endif
#ifndef BOARD_SDMMC_CMD
#define BOARD_SDMMC_CMD 44
#endif
#ifndef BOARD_SDMMC_D0
#define BOARD_SDMMC_D0 39
#endif
#ifndef BOARD_SDMMC_D1
#define BOARD_SDMMC_D1 40
#endif
#ifndef BOARD_SDMMC_D2
#define BOARD_SDMMC_D2 41
#endif
#ifndef BOARD_SDMMC_D3
#define BOARD_SDMMC_D3 42
#endif
#ifndef BOARD_SDMMC_POWER_PIN
#define BOARD_SDMMC_POWER_PIN 45
#endif
#ifndef BOARD_SDMMC_POWER_ON_LEVEL
#define BOARD_SDMMC_POWER_ON_LEVEL LOW
#endif

// IP101 RMII Ethernet PHY.
#ifndef BOARD_ETH_PHY_ADDR
#define BOARD_ETH_PHY_ADDR 1
#endif
#ifndef BOARD_ETH_PHY_RST
#define BOARD_ETH_PHY_RST 51
#endif
#ifndef BOARD_ETH_MDC
#define BOARD_ETH_MDC 31
#endif
#ifndef BOARD_ETH_MDIO
#define BOARD_ETH_MDIO 52
#endif
