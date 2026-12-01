/* SPDX-License-Identifier: MPL-2.0 */
/* PARROT: a lo-fi resampler that is a parrot (parrot.h has the engine and the words). Started from fm1-base's
 * template. This header is the app's half of the contract with the platform (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PARROT"
#define APP_SPLASH_RGB RGB(90, 210, 110)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */
#define APP_USB_ROUTE                    /* the computer's audio comes to the render (the window), not mixed after it */
#define APP_CANVAS_PX (120u * 120u)      /* the biggest piece of screen drawn at once; the pool's room is the phrases' */

/* the store: the settings, the panel calibration (the platform's) and Bluetooth's record, and their flash offsets.
 * The phrases are not store objects: they live in the data area from PLAT_DATA_LO (app.c "cracker") */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}

/* the contract: the platform calls these */
void app_init(void);                     /* boot: the engine, the saved settings, the phrases kept in flash */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);   /* audio interrupt: n stereo frames, 24-bit */
void app_panic(void);                    /* silence now (before an update rewrites the flash) */
void app_ui_init(void);                  /* the first screen, after the splash */
void app_frame(void);                    /* the UI: input and a redraw, about 60 times a second */
void app_input_only(void);               /* between frames: input only */
void app_say(const char *a, const char *b);   /* a short message on the screen and to a screen reader */

/* the host simulator's checks (host/plat_host.c "expect"): app.c app_expect lists them */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
#define APP_HOST_REBOOT                  /* a reboot forgets what RAM held: the phrases, unless a cracker kept them */
void app_host_reboot(void);
