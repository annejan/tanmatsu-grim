// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The port's own keys and its menu (port/grim_menu.cpp).
#pragma once

#include "common/scummsys.h"

namespace Grim {

/// The port's own keys: 1 = F1 or Select (the page with keys), 2 = F2 (save in the slot
/// chosen last), 3 = F3 (load it), 4 = Tab (the other way of walking), 9 = the power button
/// or Start (the menu opens or closes).
void portKey(int key);
/// A line over the game's picture for a moment.
void portNotice(const char *text, uint32 ms);
bool portMenuOpen();
/// Leaves the game without a question and without a save: for the timed test.
void portLeave();

} // namespace Grim
