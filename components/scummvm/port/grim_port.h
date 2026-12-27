// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the Grim Fandango plugin uses from the app besides ScummVM itself:
// the badge's clock, heap figures and log, without ESP-IDF headers in the
// plugin (port/grim_port.c), and a call once per turn of the engine's main
// loop (port/tanmatsu_events.cpp).

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/// Called when the engine has read all waiting events: once per turn of its
/// main loop. The plugin sets it (port/grim_test.cpp).
extern void (*grim_port_loop_hook)(void);
// The port's own keys, set by the engine plugin: 1 = F1 or the pad's Select (the keys of the
// device used last), 2 = F2 (save), 3 = F3 (load), 4 = Tab (tank or modern walking),
// 9 = the power button (leave). The Remastered edition's own menu needs its overlay pictures,
// which this build leaves out.
extern void (*grim_port_key_hook)(int key);
/// The device used last: 0 the keys, 1 a gamepad, 2 a mouse. The help shows its keys.
extern volatile int grim_port_device;

/// Pictures shown, and the time updateScreen() took for them, in microseconds.
extern volatile uint32_t grim_port_pictures;
extern volatile uint32_t grim_port_present_us;
/// Writes last.txt in the game folder: the version, the set, the pictures
/// shown so far and the memory. A start check reads it; no camera needed.
void grim_port_last(const char* set, const char* state);

int64_t  grim_port_us(void);
uint32_t grim_port_psram_free(void);
uint32_t grim_port_psram_lowest(void);
/// Walks the heap with interrupts off: the panel can blink. Tests only.
uint32_t grim_port_psram_largest(void);
uint32_t grim_port_internal_free(void);
uint32_t grim_port_internal_largest(void);
void     grim_port_log(const char* text);

/// Allocations and frees since the start (CONFIG_HEAP_USE_HOOKS).
extern volatile uint32_t grim_port_allocs;
extern volatile uint32_t grim_port_frees;

/// The kit's tick profiler on the calling task (the engine's, on core 0),
/// with the plugin's code in its backtraces; stop writes /sd/grim/tprofile.bin.
void grim_port_profile_start(void);
void grim_port_profile_stop(void);

/// Films (the FilmDecoder of patches/classic-path.patch): one JPEG picture to
/// RGB565 with the P4's hardware decoder. The picture is valid until the next
/// call. Baseline JPEG, 4:2:0, width and height multiples of 16, up to 640x480.
/// grim_port_jpeg_open() once at the start of the app, while there is DMA memory.
void            grim_port_jpeg_open(void);
const uint16_t* grim_port_jpeg(const uint8_t* jpg, unsigned size, int* w, int* h);
void            grim_port_jpeg_close(void);

/// The power button's second press: back to the launcher in four seconds,
/// whatever the engine does.
void grim_port_leave_soon(void);

void grim_port_worker_begin(void);
void *grim_port_thread(void);

#ifdef __cplusplus
}
#endif
