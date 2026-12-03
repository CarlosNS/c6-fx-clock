#pragma once
#include <stdbool.h>

// FT3168 touch screen. Coordinates are panel pixels
// (BOARD_PANEL_W x BOARD_PANEL_H), upright like the portrait screen.

// false if the controller does not answer
bool touch_init(void);
// true while a finger is down, with its position
bool touch_read(int *x, int *y);
// Screen off and no tap to wake: the controller hibernates (it kept scanning all night); only its
// reset line brings it back, and it needs ~300 ms after that, during which reads say "no touch"
void touch_sleep(bool sleep);
// Console "touchdiag": whether it is meant to hibernate and whether it answers on I2C right now
void touch_diag(void);
