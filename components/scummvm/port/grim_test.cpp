// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The port's own keys (F2 save, F3 load, the power button to leave) and
// their line over the picture, part of the engine plugin.
//
// In a build that is not a release build also a timed run with nobody at
// the badge: with a file /sd/grim/timed.txt that starts with 1 (main/main.c
// sets GRIM_TEST and writes 0 back), the game is taken to the casino and to
// the docks by script lines, Manny walks left and right for a while, the
// game is saved, loaded and left, and every phase ends with a line in the
// log (turns of the main loop, time, the worst turn, pictures shown, free
// PSRAM) and a picture in /sd/grim/shots.

#include "common/events.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/grim/grim.h"
#include "engines/grim/actor.h"
#include "engines/grim/set.h"

#include <stdio.h>
#include <sys/stat.h>
#include "graphics/surface.h"
#include "graphics/tinygl/tinygl.h"
#include <stdlib.h>
#include "grim_port.h"

namespace TinyGL {
void scoutAsyncSet(int on);
extern uint32 g_scoutJobUs, g_scoutJoinUs;
}

namespace Grim {
extern const char *g_scoutNotice;
int scoutWalkMode(int tank); // 1 tank, 0 modern, -1 asks; answers what it is now
}

namespace {

void portKey(int key);

#ifndef SCUMMVM_RELEASE // the timed run, its pictures and the profiler: not in a release build

enum Act { kNone, kLua, kLeftDown, kLeftUp, kAsyncOn, kAsyncOff, kSave, kLoad, kLeave, kQuit };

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
    // The player's own keys: the worst turn of each phase is the time of the save and of the load.
    {"f2_save", 5000, kSave, nullptr},
    {"f3_load", 10000, kLoad, nullptr},
    // The power button twice. The app is back in the launcher before this phase ends;
    // "end" is reached only when that did not work.
    {"leave", 6000, kLeave, nullptr},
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
    case kSave:
        s_walk = false;
        walkStep(now);
        portKey(2);
        break;
    case kLoad:
        portKey(3);
        break;
    case kLeave:
    case kQuit: {
        char line[200];
        snprintf(line, sizeof(line), "GRIMTEST %s: psram free %u lowest %u largest %u, internal free %u largest %u",
                 p.act == kLeave ? "memory" : "end", (unsigned)grim_port_psram_free(),
                 (unsigned)grim_port_psram_lowest(), (unsigned)grim_port_psram_largest(),
                 (unsigned)grim_port_internal_free(), (unsigned)grim_port_internal_largest());
        grim_port_log(line);
        if (p.act == kLeave) {
            grim_port_profile_stop();
            portKey(9);
            portKey(9);
            break;
        }
        Common::Event e;
        e.type = Common::EVENT_QUIT;
        g_system->getEventManager()->pushEvent(e);
        break;
    }
    default:
        break;
    }
}

bool s_timed = false;

// A picture of what the engine drew, for a run with nobody at the badge:
// /sd/grim/shots/NN_<name>.raw, RGB565, little-endian, the render's size.
int s_shots = 0;
void shot(const char *name) {
    Graphics::Surface *src = TinyGL::copyFromFrameBuffer(g_system->getScreenFormat());
    if (src == nullptr)
        return;
    mkdir("/sd/grim/shots", 0777);
    char path[80];
    snprintf(path, sizeof(path), "/sd/grim/shots/%02d_%s.raw", s_shots++, name);
    FILE *f = fopen(path, "wb");
    if (f != nullptr) {
        for (int y = 0; y < src->h; y++)
            fwrite(src->getBasePtr(0, y), 2, src->w, f);
        fclose(f);
    }
    src->free();
    delete src;
}
uint32 s_filmShotAt = 0;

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
        // A film longer than eight seconds (the intro, three minutes with the full file on the
        // card) is skipped with Esc: build 13 measured the casino with the intro still playing.
        const bool film = Grim::g_grim->getMode() == Grim::GrimEngine::SmushMode;
        static uint32 filmSince = 0;
        if (!film) {
            filmSince = 0;
        } else if (filmSince == 0) {
            filmSince = ms ? ms : 1;
        } else if (ms - filmSince >= 8000) {
            grim_port_log("GRIMTEST: Esc skips the film");
            key(Common::KEYCODE_ESCAPE, true);
            key(Common::KEYCODE_ESCAPE, false);
            filmSince = 0;
        }
        const bool inMo = !film && Grim::g_grim->getCurrSet() && Grim::g_grim->getCurrSet()->getName() == "mo.set" &&
                          Grim::g_grim->getSelectedActor() != nullptr;
        if (!inMo)
            s_inMoSince = 0;
        else if (s_inMoSince == 0)
            s_inMoSince = ms ? ms : 1;
        done = (s_inMoSince != 0 && ms - s_inMoSince >= 5000) || ms >= 90000;
    }
    // Up to five pictures of the films of the game's start, three seconds apart.
    if (s_phase == 0 && Grim::g_grim->getMode() == Grim::GrimEngine::SmushMode && s_shots < 5 &&
        ms - s_filmShotAt >= 3000) {
        s_filmShotAt = ms;
        shot("film");
    }
    if (done) {
        shot(p.name);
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

#endif // SCUMMVM_RELEASE

// A line over the picture for a moment (the engine draws it, patches/classic-path.patch).
uint32 s_noticeUntil = 0;
uint32 s_leaveUntil  = 0;
int    s_pendingKey   = 0; // 2 or 3: a save or a load that waits for its line to be shown
int    s_pendingTurns = 0;
void notice(const char *text, uint32 ms) {
    Grim::g_scoutNotice = text;
    s_noticeUntil       = g_system->getMillis() + ms;
}

// Once per turn of the engine's main loop.
void turn() {
    if (Grim::g_scoutNotice != nullptr && (int32)(g_system->getMillis() - s_noticeUntil) >= 0) {
        Grim::g_scoutNotice = nullptr;
        s_leaveUntil        = 0;
    }
    // A save or a load stands still for seconds: its line is on the panel
    // first, two turns before the work starts.
    if (s_pendingKey < 0) {
        // The turn after the request: the engine has done it at the end of its frame.
        if (s_pendingKey == -2)
            notice("Saved (F3 loads it)", 2500);
        else
            notice("Loaded", 1500);
        s_pendingKey = 0;
    } else if (s_pendingKey != 0 && --s_pendingTurns <= 0) {
        if (s_pendingKey == 2) {
            grim_port_log("save: grim01.gsv");
            Grim::g_grim->saveGame("grim01.gsv");
        } else {
            grim_port_log("load: grim01.gsv");
            Grim::g_grim->loadGame("grim01.gsv");
        }
        s_pendingKey = -s_pendingKey;
    }
    // last.txt on the card: what the app drew, for a start check without a
    // camera. Written after the first 30 pictures and at each new set: a set
    // change takes seconds, the file some 40 ms.
    {
        static bool          written;
        static Common::String lastSet;
        Grim::Set           *set  = Grim::g_grim != nullptr ? Grim::g_grim->getCurrSet() : nullptr;
        const char          *name = set != nullptr ? set->getName().c_str() : "";
        if (grim_port_pictures >= 30 && (!written || lastSet != name)) {
            written = true;
            lastSet = name;
            grim_port_last(name[0] != 0 ? name : "none yet (a film, or the start)", "running");
        }
    }
#ifndef SCUMMVM_RELEASE
    if (s_timed)
        hook();
#endif
}

// The port's own keys. F2 and F3: one save game, written and read by the
// engine itself at the end of its frame. 9, the power button: asks, and
// leaves at the second press within five seconds.
void portKey(int key) {
    if (Grim::g_grim == nullptr || s_pendingKey != 0)
        return;
    bool film = Grim::g_grim->getMode() == Grim::GrimEngine::SmushMode;
    if (key == 9) {
        if (s_leaveUntil != 0 && (int32)(g_system->getMillis() - s_leaveUntil) < 0) {
            grim_port_log("leave: second press");
            {
                Grim::Set *set = Grim::g_grim->getCurrSet();
                grim_port_last(set != nullptr ? set->getName().c_str() : "none", "left by the power button");
            }
            Grim::g_grim->quitGame();
            return;
        }
        s_leaveUntil = g_system->getMillis() + 5000;
        notice("Leave? Power button again", 5000);
    } else if (key == 4) {
        // Tab: the other way of walking. The scripts keep it in the registry (scummvm.ini).
        if (film) {
            return;
        }
        int now = Grim::scoutWalkMode(Grim::scoutWalkMode(-1) ? 0 : 1);
        notice(now ? "Walking: tank (Tab changes)" : "Walking: modern (Tab changes)", 3000);
    } else if (key == 1) {
        // F1 or Select: the main keys of the device used last. A line for now; the help
        // screen comes with the menu.
        static const char *const kHelp[3] = {
            "Enter use E look P take I items",
            "A use X look B take Y items",
            "Left use Right look Middle take",
        };
        notice(kHelp[grim_port_device >= 0 && grim_port_device <= 2 ? grim_port_device : 0], 6000);
    } else if (key == 2) {
        if (film) {
            notice("No saving during a film", 2500); // Esc skips it
            return;
        }
        notice("Saving... a few seconds", 20000);
        s_pendingKey   = 2;
        s_pendingTurns = 2;
    } else if (key == 3) {
        if (film) {
            notice("No loading during a film", 2500);
            return;
        }
        Common::InSaveFile *f = g_system->getSavefileManager()->openForLoading("grim01.gsv");
        if (f == nullptr) {
            grim_port_log("load: no grim01.gsv yet");
            notice("No save yet (F2 saves)", 2500);
            return;
        }
        delete f;
        notice("Loading... a few seconds", 20000);
        s_pendingKey   = 3;
        s_pendingTurns = 2;
    }
}

struct Install {
    Install() {
#ifndef SCUMMVM_RELEASE
        s_timed = getenv("GRIM_TEST") != nullptr;
#endif
        grim_port_loop_hook = turn;
        grim_port_key_hook  = portKey;
    }
} s_install;

} // namespace
