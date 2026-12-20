/*
 * Minimal public libretro.h subset for hostsim PC unit testing (avoids requiring
 * the 450 MB third_party/fbneo source snapshot just to run fast PC unit tests).
 */

#ifndef HOSTSIM_LIBRETRO_H_
#define HOSTSIM_LIBRETRO_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define RETRO_DEVICE_MASK          0xff
#define RETRO_DEVICE_NONE          0
#define RETRO_DEVICE_JOYPAD        1
#define RETRO_DEVICE_MOUSE         2
#define RETRO_DEVICE_KEYBOARD      3
#define RETRO_DEVICE_LIGHTGUN      4
#define RETRO_DEVICE_ANALOG        5
#define RETRO_DEVICE_POINTER       6

#define RETRO_DEVICE_ID_JOYPAD_B        0
#define RETRO_DEVICE_ID_JOYPAD_Y        1
#define RETRO_DEVICE_ID_JOYPAD_SELECT   2
#define RETRO_DEVICE_ID_JOYPAD_START    3
#define RETRO_DEVICE_ID_JOYPAD_UP       4
#define RETRO_DEVICE_ID_JOYPAD_DOWN     5
#define RETRO_DEVICE_ID_JOYPAD_LEFT     6
#define RETRO_DEVICE_ID_JOYPAD_RIGHT    7
#define RETRO_DEVICE_ID_JOYPAD_A        8
#define RETRO_DEVICE_ID_JOYPAD_X        9
#define RETRO_DEVICE_ID_JOYPAD_L       10
#define RETRO_DEVICE_ID_JOYPAD_R       11
#define RETRO_DEVICE_ID_JOYPAD_L2      12
#define RETRO_DEVICE_ID_JOYPAD_R2      13
#define RETRO_DEVICE_ID_JOYPAD_L3      14
#define RETRO_DEVICE_ID_JOYPAD_R3      15
#define RETRO_DEVICE_ID_JOYPAD_MASK   256

#define RETRO_DEVICE_INDEX_ANALOG_LEFT   0
#define RETRO_DEVICE_INDEX_ANALOG_RIGHT  1
#define RETRO_DEVICE_ID_ANALOG_X         0
#define RETRO_DEVICE_ID_ANALOG_Y         1

#define RETRO_DEVICE_ID_MOUSE_X      0
#define RETRO_DEVICE_ID_MOUSE_Y      1
#define RETRO_DEVICE_ID_MOUSE_LEFT   2
#define RETRO_DEVICE_ID_MOUSE_RIGHT  3
#define RETRO_DEVICE_ID_MOUSE_MIDDLE 6

#define RETRO_DEVICE_ID_POINTER_X       0
#define RETRO_DEVICE_ID_POINTER_Y       1
#define RETRO_DEVICE_ID_POINTER_PRESSED 2

#endif /* HOSTSIM_LIBRETRO_H_ */
