// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Sets the port's keys (port/grim_menu.cpp has them) and writes last.txt, part of the engine
// plugin.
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
#include "grim_menu.h"

namespace TinyGL {
void scoutAsyncSet(int on);
extern uint32 g_scoutJobUs, g_scoutJoinUs;
}


namespace {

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
    // Leaves as the menu's Leave does, without its save. The app is back in the launcher before this phase ends;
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

bool s_scriptOn;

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
        Grim::portKey(2);
        break;
    case kLoad:
        Grim::portKey(3);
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
            Grim::portLeave();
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

// A run by a script from the card, as the PC harness has it: /sd/grim/script.txt with lines
//   <ms> key <ScummVM key code> down|up     (273 up, 274 down, 275 right, 276 left, 27 Esc, 13 Enter)
//   <ms> lua <text>      <ms> port <n> (Grim::portKey)      <ms> pos <label>      <ms> shot <name>
//   <ms> leave
// The time counts from the end of the first phase (Manny in his office for five seconds).
// "pos" writes a line GRIMSCRIPT with Manny's place, direction, set and camera to the log.
struct ScriptLine {
    uint32 ms;
    char   cmd[8];
    char   arg[200];
};
ScriptLine *s_script;
int         s_scriptCount, s_scriptAt;
int64_t     s_scriptStart;

void scriptLoad() {
    FILE *f = fopen("/sd/grim/script.txt", "r");
    if (f == nullptr)
        return;
    s_script = (ScriptLine *)calloc(200, sizeof(ScriptLine));
    char line[240];
    while (s_script != nullptr && s_scriptCount < 200 && fgets(line, sizeof(line), f) != nullptr) {
        ScriptLine &l = s_script[s_scriptCount];
        unsigned ms = 0;
        l.arg[0] = 0;
        if (sscanf(line, "%u %7s %199[^\r\n]", &ms, l.cmd, l.arg) >= 2) {
            l.ms = ms;
            s_scriptCount++;
        }
    }
    fclose(f);
    char text[80];
    snprintf(text, sizeof(text), "GRIMSCRIPT: %d lines from /sd/grim/script.txt", s_scriptCount);
    grim_port_log(text);
}

void scriptTurn(int64_t now) {
    const uint32 ms = (uint32)((now - s_scriptStart) / 1000);
    while (s_scriptAt < s_scriptCount && s_script[s_scriptAt].ms <= ms) {
        const ScriptLine &l = s_script[s_scriptAt++];
        char text[400];
        if (!strcmp(l.cmd, "key")) {
            int code = 0;
            char how[8] = "";
            sscanf(l.arg, "%d %7s", &code, how);
            key((Common::KeyCode)code, !strcmp(how, "down"));
        } else if (!strcmp(l.cmd, "lua")) {
            Grim::g_grim->debugLua(l.arg);
        } else if (!strcmp(l.cmd, "port")) {
            Grim::portKey(atoi(l.arg));
        } else if (!strcmp(l.cmd, "shot")) {
            shot(l.arg);
        } else if (!strcmp(l.cmd, "pos")) {
            Grim::Actor *a = Grim::g_grim->getSelectedActor();
            Grim::Set *set = Grim::g_grim->getCurrSet();
            const Math::Vector3d at = a != nullptr ? a->getPos() : Math::Vector3d();
            snprintf(text, sizeof(text),
                     "GRIMSCRIPT pos %s: %u ms, x %d y %d z %d mm, yaw %d, set %s camera %d, mode %d, menu %d, "
                     "pictures %u, psram free %u lowest %u",
                     l.arg, (unsigned)ms, (int)(at.x() * 1000), (int)(at.y() * 1000), (int)(at.z() * 1000),
                     a != nullptr ? (int)a->getYaw().getDegrees() : 0, set != nullptr ? set->getName().c_str() : "none",
                     set != nullptr ? set->getSetup() : -1, (int)Grim::g_grim->getMode(), Grim::portMenuOpen() ? 1 : 0,
                     (unsigned)grim_port_pictures, (unsigned)grim_port_psram_free(), (unsigned)grim_port_psram_lowest());
            grim_port_log(text);
        } else if (!strcmp(l.cmd, "leave")) {
            grim_port_log("GRIMSCRIPT: leave");
            Grim::portLeave();
        }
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
    if (s_scriptOn) {
        scriptTurn(now);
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
        if (s_phase == 0 && s_scriptCount > 0) {
            s_scriptStart = grim_port_us(); // the script takes over from here
            s_scriptOn = true;
        } else
        begin(s_phase + 1, grim_port_us());
    }
    s_inHook = false;
}

#endif // SCUMMVM_RELEASE

// Once per turn of the engine's main loop.
void turn() {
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

struct Install {
    Install() {
#ifndef SCUMMVM_RELEASE
        s_timed = getenv("GRIM_TEST") != nullptr;
        if (s_timed)
            scriptLoad();
#endif
        grim_port_loop_hook = turn;
        grim_port_key_hook  = Grim::portKey;
    }
} s_install;

} // namespace
