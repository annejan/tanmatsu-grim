// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// "Picture: nice": the set's painted background at its full 640x480 behind the game's
// half-size picture.
//
// The game is drawn at 320x240 and shown doubled, and its backgrounds, painted at 640x480,
// are halved for that. Here the engine hands over the background of the camera in use
// twice (grim_port_under(), port/grim_port.h): as painted, and halved exactly as it drew
// it. Where a pixel of the game's picture is still the halved background, nothing stands
// in front of it, and the four painted pixels go to the panel; every other pixel (Manny,
// an object, text) is doubled as before.
#pragma once

#include <stdint.h>
#include <string.h>

#define NICE_W 320
#define NICE_H 240

// out and full: 640x480. game and half: 320x240. clean: one flag a row of the game's
// picture, kept with the out buffer: set when both of its panel rows hold the painted
// background already, so that a row nothing moves in is compared and not written again.
// Clear all flags when the buffer held another picture, or full is another background.
static inline void nice_mix(uint16_t* out, const uint16_t* game, const uint16_t* full, const uint16_t* half,
                            uint8_t* clean) {
    for (int y = 0; y < NICE_H; y++) {
        const uint16_t* g  = game + y * NICE_W;
        const uint16_t* h  = half + y * NICE_W;
        const uint16_t* f  = full + y * 2 * NICE_W * 2;
        uint16_t*       to = out + y * 2 * NICE_W * 2;
        if (memcmp(g, h, NICE_W * sizeof(uint16_t)) == 0) {
            if (!clean[y]) {
                memcpy(to, f, NICE_W * 4 * sizeof(uint16_t));
                clean[y] = 1;
            }
            continue;
        }
        clean[y] = 0;
        for (int x = 0; x < NICE_W; x++) {
            const uint16_t pixel = g[x];
            if (pixel == h[x]) {
                to[x * 2]                  = f[x * 2];
                to[x * 2 + 1]              = f[x * 2 + 1];
                to[x * 2 + NICE_W * 2]     = f[x * 2 + NICE_W * 2];
                to[x * 2 + NICE_W * 2 + 1] = f[x * 2 + NICE_W * 2 + 1];
            } else {
                to[x * 2] = to[x * 2 + 1] = pixel;
                to[x * 2 + NICE_W * 2] = to[x * 2 + NICE_W * 2 + 1] = pixel;
            }
        }
    }
}
