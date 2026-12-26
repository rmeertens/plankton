/* SPDX-License-Identifier: MPL-2.0 */
/* VavePlankton: this firmware's settings and its half of the contract with fm1-base (plat.h) */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PLANKTON"
#define APP_SPLASH_RGB RGB(90, 200, 255)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms */
#define APP_CANVAS_PX (240u * 80u)       /* the screen is drawn in three strips */

enum { OBJ_SONG, OBJ_PANEL, OBJ_NOBJ };  /* saved: the grid, and the platform's panel calibration */
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
