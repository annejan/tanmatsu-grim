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

// The same for the other double-precision functions that the engine and
// TinyGL call on float values (lighting, rotations, where actors look).
#define sin(x) sinf(x)
#define cos(x) cosf(x)
#define tan(x) tanf(x)
#define asin(x) asinf(x)
#define acos(x) acosf(x)
#define atan2(y, x) atan2f(y, x)
#define pow(x, y) powf(x, y)
#define floor(x) floorf(x)
#define ceil(x) ceilf(x)
#define fmod(x, y) fmodf(x, y)

// List nodes without the heap. TinyGL keeps the draw calls of a frame in a
// Common::List of pointers, and the dirty rectangles in another: 2600 nodes
// a frame in the casino, each a malloc and a free, each with interrupts off
// for a while on the badge. These nodes come from a free list of small
// blocks instead. One thread only: the one that draws.
// (Needs FORBIDDEN_SYMBOL_ALLOW_ALL on the command line: this pulls in
// common/scummsys.h before the file can say so itself.)
#include <stdlib.h>
#include "common/list_intern.h"

#define GRIM_NODE_POOL 1
// 28 bytes for a rectangle node on the badge, 36 on a 64-bit PC
#define GRIM_NODE_SIZE (sizeof(void *) == 4 ? 32 : 48)

inline void *&grimNodeHead() {
    static void *head = nullptr;
    return head;
}
inline void *grimNodeAlloc() {
    void *&head = grimNodeHead();
    if (head == nullptr) {
        char *chunk = (char *)malloc(GRIM_NODE_SIZE * 512);
        for (int i = 0; i < 512; i++) {
            *(void **)(chunk + i * GRIM_NODE_SIZE) = head;
            head = chunk + i * GRIM_NODE_SIZE;
        }
    }
    void *p = head;
    head = *(void **)p;
    return p;
}
inline void grimNodeRelease(void *p) {
    if (p == nullptr)
        return;
    void *&head = grimNodeHead();
    *(void **)p = head;
    head = p;
}

namespace TinyGL {
class DrawCall;
}
namespace Common {
namespace ListInternal {
template<>
struct Node<TinyGL::DrawCall *> : public NodeBase {
    TinyGL::DrawCall *_data;
    Node(TinyGL::DrawCall *const &x) : _data(x) {}
    static void *operator new(size_t) { return grimNodeAlloc(); }
    static void operator delete(void *p) { grimNodeRelease(p); }
};
} // namespace ListInternal
} // namespace Common
#endif
