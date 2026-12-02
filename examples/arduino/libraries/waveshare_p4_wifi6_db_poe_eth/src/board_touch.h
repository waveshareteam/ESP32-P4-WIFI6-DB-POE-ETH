#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Probe and initialize the onboard GT911 capacitive touch controller over Wire1
 * (automatically probes 7-bit addresses 0x5D and 0x14; RST/INT are not connected).
 */
bool board_touch_init(int max_x, int max_y);

/**
 * Poll the first touch point from GT911.
 * Returns true if a finger is currently touching the screen, false otherwise.
 */
bool board_touch_read(int *x, int *y);

#ifdef __cplusplus
}
#endif
