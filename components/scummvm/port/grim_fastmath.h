// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Included in front of every C++ file of the engine plugin (-include, in
// components/scummvm/CMakeLists.txt). TinyGL and the engine's vectors call
// sqrt() on float values: that is the double-precision function, and the
// P4 has only a single-precision FPU, so it runs in software. It was 21% of
// the engine's core in the casino (profile of build 1, 2026-12-26). For a
// float argument, the float square root rounds to the same value as the
// double one rounded to float.

#pragma once

#ifdef __cplusplus
#include <cmath>
#include <math.h>

static inline float grim_sqrtf(float x) {
    return __builtin_sqrtf(x);
}
#define sqrt(x) grim_sqrtf(x)
#endif
