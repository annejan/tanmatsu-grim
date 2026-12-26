// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A timed run with nobody at the badge, part of the engine plugin. With a
// file /sd/grim/test.txt on the card (main/main.c sets GRIM_TEST), the game
// is taken to the casino and to the docks with the script lines that
// scout/mkscript.py used on the PC, Manny turns on the spot for a while, and
// every phase ends with a line in the log: turns of the main loop, time,
// the worst turn, pictures shown and free PSRAM. Then the app quits to the
// launcher.

#include "common/events.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/grim/grim.h"
#include "engines/grim/actor.h"
#include "engines/grim/set.h"

#include <stdio.h>
#include <stdlib.h>
#include "grim_port.h"

namespace TinyGL {
void scoutAsyncSet(int on);
extern uint32 g_scoutJobUs, g_scoutJoinUs;
}

namespace {

enum Act { kNone, kLua, kLeftDown, kLeftUp, kAsyncOn, kAsyncOff, kQuit };

struct Phase {
    const char *name;
    uint32 ms; // counted from the first turn of the phase
    Act act;   // done at its start
    const char *lua;
};

// The docks first: in build 1 the game left the casino by itself after
// Manny had turned (to a set that the test pack does not hold).
const Phase kPhases[] = {
    {"office", 8000, kNone, nullptr},
    {"load_cn", 3000, kLua, "start_script(function() cn:switch_to_set() manny:put_in_set(cn) manny:setpos(0,0,0) end)"},
    {"idle_cn", 8000, kNone, nullptr},
    {"walk_cn", 6000, kLeftDown, nullptr},
    {"idle_cn_2t", 8000, kAsyncOn, nullptr}, // the picture on the second core
    {"walk_cn_2t", 6000, kLeftDown, nullptr},
    {"load_dd", 3000, kLua, "start_script(function() dd:switch_to_set() manny:put_in_set(dd) manny:setpos(0,0,0) end)"},
    {"idle_dd_2t", 8000, kLeftUp, nullptr},
    {"walk_dd_2t", 6000, kLeftDown, nullptr},
    {"idle_dd", 6000, kAsyncOff, nullptr},
    {"walk_dd", 6000, kLeftDown, nullptr},
    {"end", 0, kQuit, nullptr},
};

int s_phase = -1;
int64_t s_phaseStart, s_last;
uint32 s_turns, s_worstUs, s_pictures, s_presentUs, s_allocs, s_jobUs, s_joinUs;
float s_yaw, s_turned, s_walked;
Math::Vector3d s_pos;
uint32 s_inMoSince; // the game's own start has put Manny in his office // how far the player's actor turned in the phase, in degrees
bool s_inHook;

void key(Common::KeyCode code, bool down) {
    Common::Event e;
    e.type = down ? Common::EVENT_KEYDOWN : Common::EVENT_KEYUP;
    e.kbd.keycode = code;
    e.kbd.ascii = 0;
    e.kbd.flags = 0;
    g_system->getEventManager()->pushEvent(e);
}

// A walk phase: left and right in turn, 700 ms each. The arrows walk Manny
// towards that side of the picture; one key held for six seconds walks him
// out of the set through the first door (build 1 lost the casino that way).
bool s_walk;
int s_dir = -1; // 0 left, 1 right, -1 no key down
int64_t s_dirSince;
const Common::KeyCode kDir[2] = {Common::KEYCODE_LEFT, Common::KEYCODE_RIGHT};

void walkStep(int64_t now) {
    if (!s_walk) {
        if (s_dir >= 0)
            key(kDir[s_dir], false);
        s_dir = -1;
        return;
    }
    if (s_dir < 0 || now - s_dirSince > 700000) {
        if (s_dir >= 0)
            key(kDir[s_dir], false);
        s_dir = s_dir == 0 ? 1 : 0;
        key(kDir[s_dir], true);
        s_dirSince = now;
    }
}

void begin(int phase, int64_t now) {
    s_phase = phase;
    s_phaseStart = s_last = now;
    s_turns = 0;
    s_worstUs = 0;
    s_pictures = grim_port_pictures;
    s_presentUs = grim_port_present_us;
    s_allocs = grim_port_allocs;
    s_jobUs = TinyGL::g_scoutJobUs;
    s_turned = 0;
    s_walked = 0;
    s_joinUs = TinyGL::g_scoutJoinUs;
    if (phase == 1)
        grim_port_profile_start(); // keeps the last minute: the office is not in it
    const Phase &p = kPhases[phase];
    switch (p.act) {
    case kLua:
        Grim::g_grim->debugLua(p.lua);
        break;
    case kLeftDown:
        s_walk = true;
        break;
    case kLeftUp:
        s_walk = false;
        break;
    case kAsyncOn:
    case kAsyncOff:
        s_walk = false;
        TinyGL::scoutAsyncSet(p.act == kAsyncOn ? 1 : 0);
        break;
    case kQuit: {
        char line[200];
        snprintf(line, sizeof(line), "GRIMTEST end: psram free %u lowest %u largest %u, internal free %u largest %u",
                 (unsigned)grim_port_psram_free(), (unsigned)grim_port_psram_lowest(),
                 (unsigned)grim_port_psram_largest(), (unsigned)grim_port_internal_free(),
                 (unsigned)grim_port_internal_largest());
        grim_port_log(line);
        grim_port_profile_stop();
        Common::Event e;
        e.type = Common::EVENT_QUIT;
        g_system->getEventManager()->pushEvent(e);
        break;
    }
    default:
        break;
    }
}

void hook() {
    if (s_inHook || Grim::g_grim == nullptr)
        return;
    s_inHook = true;
    const int64_t now = grim_port_us();
    if (s_phase < 0) {
        char line[160];
        snprintf(line, sizeof(line), "GRIMTEST start: psram free %u lowest %u largest %u, internal free %u largest %u",
                 (unsigned)grim_port_psram_free(), (unsigned)grim_port_psram_lowest(),
                 (unsigned)grim_port_psram_largest(), (unsigned)grim_port_internal_free(),
                 (unsigned)grim_port_internal_largest());
        grim_port_log(line);
        begin(0, grim_port_us());
        s_inHook = false;
        return;
    }
    const Phase &p = kPhases[s_phase];
    if (p.act == kQuit) {
        s_inHook = false;
        return;
    }
    const uint32 turn = (uint32)(now - s_last);
    s_last = now;
    s_turns++;
    if (Grim::Actor *a = Grim::g_grim->getSelectedActor()) {
        // Game time is the clock, so degrees a second must not depend on the frame rate.
        const float yaw = a->getYaw().getDegrees();
        float d = yaw - s_yaw;
        while (d > 180) d -= 360;
        while (d < -180) d += 360;
        s_turned += d < 0 ? -d : d;
        s_yaw = yaw;
        const Math::Vector3d pos = a->getPos();
        if (s_turns > 1)
            s_walked += (pos - s_pos).getMagnitude();
        s_pos = pos;
    }
    if (turn > s_worstUs)
        s_worstUs = turn;
    walkStep(now);
    const uint32 ms = (uint32)((now - s_phaseStart) / 1000);
    bool done = ms >= p.ms;
    if (s_phase == 0) {
        // The first phase lasts until the game's start has ended: a jump to another set before
        // that is undone when the start script puts Manny in his office (build 8).
        const bool inMo = Grim::g_grim->getCurrSet() && Grim::g_grim->getCurrSet()->getName() == "mo.set" &&
                          Grim::g_grim->getSelectedActor() != nullptr;
        if (!inMo)
            s_inMoSince = 0;
        else if (s_inMoSince == 0)
            s_inMoSince = ms ? ms : 1;
        done = (s_inMoSince != 0 && ms - s_inMoSince >= 5000) || ms >= 90000;
    }
    if (done) {
        const uint32 pictures = grim_port_pictures - s_pictures;
        const uint32 presentUs = grim_port_present_us - s_presentUs;
        const uint32 n = s_turns ? s_turns : 1;
        char line[460];
        snprintf(line, sizeof(line),
                 "GRIMTEST %s: %u turns in %u ms = %u.%02u a second, worst %u ms, %u pictures, present %u us each, "
                 "%u allocations a turn, psram free %u lowest %u, drawing %u us a turn, waited for it %u us a turn, turned %d degrees, walked %d mm, set %s",
                 p.name, (unsigned)s_turns, (unsigned)ms, (unsigned)(s_turns * 1000 / ms),
                 (unsigned)(s_turns * 100000ull / ms % 100), (unsigned)(s_worstUs / 1000), (unsigned)pictures,
                 (unsigned)(pictures ? presentUs / pictures : 0),
                 (unsigned)((grim_port_allocs - s_allocs) / (s_turns ? s_turns : 1)), (unsigned)grim_port_psram_free(),
                 (unsigned)grim_port_psram_lowest(), (unsigned)((TinyGL::g_scoutJobUs - s_jobUs) / n),
                 (unsigned)((TinyGL::g_scoutJoinUs - s_joinUs) / n), (int)s_turned, (int)(s_walked * 1000),
                 Grim::g_grim->getCurrSet() ? Grim::g_grim->getCurrSet()->getName().c_str() : "none");
        grim_port_log(line);
        begin(s_phase + 1, grim_port_us());
    }
    s_inHook = false;
}

// F2 and F3 on the badge: one save game, written and read by the engine
// itself at the end of its frame.
void portKey(int key) {
    if (Grim::g_grim == nullptr)
        return;
    if (key == 2) {
        grim_port_log("save: grim01.gsv");
        Grim::g_grim->saveGame("grim01.gsv");
    } else if (key == 3) {
        Common::InSaveFile *f = g_system->getSavefileManager()->openForLoading("grim01.gsv");
        if (f == nullptr) {
            grim_port_log("load: no grim01.gsv yet");
            return;
        }
        delete f;
        grim_port_log("load: grim01.gsv");
        Grim::g_grim->loadGame("grim01.gsv");
    }
}

struct Install {
    Install() {
        if (getenv("GRIM_TEST") != nullptr)
            grim_port_loop_hook = hook;
        grim_port_key_hook = portKey;
    }
} s_install;

} // namespace
