// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A film at twice the game's size, with the game's own picture over it.
//
// The game is drawn at 320x240 and shown doubled. A 640x480 film would lose three of every
// four pixels on the way through that picture, so the engine hands it over as it is
// (grim_port_film(), port/grim_port.h) and draws only what lies over a film: the
// subtitles, on black. This puts the two together for the panel: the film, and each pixel
// of the game's picture that is not black as 2x2 over it.
#pragma once

#include <stdint.h>
#include <string.h>

// True when the game drew nothing over the film: every pixel black. Then the film's own
// picture can go to the panel as it is.
static inline int film_text_empty(const uint16_t* text, int width, int height) {
    const uint16_t* end = text + (size_t)width * height;
    uint16_t        any = 0;
    for (; text + 8 <= end && any == 0; text += 8) {
        any = text[0] | text[1] | text[2] | text[3] | text[4] | text[5] | text[6] | text[7];
    }
    for (; text < end; text++) {
        any |= *text;
    }
    return any == 0;
}

// out and film: 2 * width by 2 * height pixels. text: width by height.
static inline void film_mix(uint16_t* out, const uint16_t* film, const uint16_t* text, int width, int height) {
    memcpy(out, film, (size_t)width * height * 4 * sizeof(uint16_t));
    for (int y = 0; y < height; y++) {
        const uint16_t* row = text + (size_t)y * width;
        uint16_t*       to  = out + (size_t)y * 2 * width * 2;
        for (int x = 0; x < width; x++) {
            const uint16_t pixel = row[x];
            if (pixel != 0) {
                to[x * 2] = to[x * 2 + 1] = pixel;
                to[x * 2 + width * 2] = to[x * 2 + width * 2 + 1] = pixel;
            }
        }
    }
}
