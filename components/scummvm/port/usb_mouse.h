// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Start the USB host for a mouse, keyboard or gamepad in the USB-A port.
// Returns at once: the host starts a few seconds later, on a task of its own.
void usb_mouse_start(void);

// What the mouse did since the last call. `buttons` has bit 0 for the left
// button, bit 1 for the right and bit 2 for the middle. `changed` has the
// same bits for the buttons that went down or up since the last call: a
// button that is in `changed` and the same as before did both. False when
// there is no mouse, or nothing changed.
bool usb_mouse_poll(int* dx, int* dy, int* wheel, uint8_t* buttons, uint8_t* changed);

// The pad's buttons, in the order of ScummVM's joystick buttons where there is one
#define USB_PAD_A        (1u << 0)
#define USB_PAD_B        (1u << 1)
#define USB_PAD_X        (1u << 2)
#define USB_PAD_Y        (1u << 3)
#define USB_PAD_SELECT   (1u << 4)
#define USB_PAD_START    (1u << 6)
#define USB_PAD_SHOULDER (1u << 9)
#define USB_PAD_UP       (1u << 11)
#define USB_PAD_DOWN     (1u << 12)
#define USB_PAD_LEFT     (1u << 13)
#define USB_PAD_RIGHT    (1u << 14)

bool usb_pad_poll(int* lx, int* ly, uint32_t* buttons);

#ifdef __cplusplus
}
#endif
