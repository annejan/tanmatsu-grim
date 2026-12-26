// SPDX-License-Identifier: GPL-3.0-or-later
//
// Scout harness for ScummVM's grim engine on the PC. Linked into the host
// binary with -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetTicks,--wrap=SDL_Delay:
// the ScummVM tree itself is not changed.
//
// - A virtual clock: every "frame" (one drain of the event queue) is
//   GRIM_STEP_MS long, so a run does not depend on how fast the PC or
//   valgrind is, and the game sees the frame rate the badge would give.
// - A script (GRIM_SCRIPT): lines "<frame> key <sdl keycode> down|up",
//   "<frame> lua <code>", "<frame> mark <name>", "<frame> quit".
// - A log (GRIM_LOG): one line per frame with the instructions the main
//   thread ran in user space (perf_event_open), and the marks.
#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include <SDL.h>
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "common/scummsys.h"
#include "common/str.h"
#include "common/system.h"
#include "graphics/surface.h"
#include "engines/grim/grim.h"

extern "C" {
int __real_SDL_PollEvent(SDL_Event *ev);
Uint32 __real_SDL_GetTicks(void);
void __real_SDL_Delay(Uint32 ms);
}

namespace {
struct Line {
	long frame;
	std::string cmd, arg, arg2;
};
std::vector<Line> g_script;
size_t g_next = 0;
long g_frame = 0;
Uint32 g_now = 1000;
unsigned g_calls = 0;
unsigned g_step = 66;
FILE *g_log = nullptr;
int g_perf = -1;
long long g_lastCount = 0;
bool g_init = false;
std::vector<SDL_Event> g_pending;

long long readCount() {
	long long v = 0;
	if (g_perf >= 0 && read(g_perf, &v, sizeof(v)) != sizeof(v))
		v = 0;
	return v;
}

void init() {
	g_init = true;
	if (const char *s = getenv("GRIM_STEP_MS"))
		g_step = atoi(s);
	if (const char *s = getenv("GRIM_LOG"))
		g_log = fopen(s, "w");
	if (const char *s = getenv("GRIM_SCRIPT")) {
		FILE *f = fopen(s, "r");
		char buf[1024];
		while (f && fgets(buf, sizeof(buf), f)) {
			if (buf[0] == '#' || buf[0] == '\n')
				continue;
			buf[strcspn(buf, "\n")] = 0;
			Line l;
			char cmd[32];
			int used = 0;
			if (sscanf(buf, "%ld %31s %n", &l.frame, cmd, &used) < 2)
				continue;
			l.cmd = cmd;
			l.arg = buf + used;
			if (l.cmd == "key") {
				size_t sp = l.arg.find(' ');
				l.arg2 = l.arg.substr(sp + 1);
				l.arg = l.arg.substr(0, sp);
			}
			g_script.push_back(l);
		}
		if (f)
			fclose(f);
	}
	struct perf_event_attr pe;
	memset(&pe, 0, sizeof(pe));
	pe.type = PERF_TYPE_HARDWARE;
	pe.size = sizeof(pe);
	pe.config = PERF_COUNT_HW_INSTRUCTIONS;
	pe.exclude_kernel = 1;
	pe.exclude_hv = 1;
	g_perf = (int)syscall(SYS_perf_event_open, &pe, 0, -1, -1, 0);
}

void endOfFrame() {
	long long c = readCount();
	if (g_log) {
		fprintf(g_log, "f %ld %lld\n", g_frame, c - g_lastCount);
	}
	g_lastCount = c;
	g_frame++;
	g_now += g_step;
	while (g_next < g_script.size() && g_script[g_next].frame <= g_frame) {
		const Line &l = g_script[g_next++];
		if (g_log) {
			fprintf(g_log, "# %ld %s %s %s\n", g_frame, l.cmd.c_str(), l.arg.c_str(), l.arg2.c_str());
			fflush(g_log);
		}
		if (l.cmd == "key") {
			SDL_Event e;
			memset(&e, 0, sizeof(e));
			bool down = l.arg2 == "down";
			e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
			e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
			e.key.keysym.sym = (SDL_Keycode)strtol(l.arg.c_str(), nullptr, 0);
			e.key.keysym.scancode = SDL_GetScancodeFromKey(e.key.keysym.sym);
			g_pending.push_back(e);
		} else if (l.cmd == "lua") {
			if (Grim::g_grim)
				Grim::g_grim->debugLua(Common::String(l.arg.c_str()));
		} else if (l.cmd == "shot") {
			Graphics::Surface *sf = g_system->lockScreen();
			if (sf) {
				FILE *f = fopen(l.arg.c_str(), "wb");
				fprintf(f, "P6 %d %d 255\n", sf->w, sf->h);
				for (int y = 0; y < sf->h; y++)
					for (int x = 0; x < sf->w; x++) {
						byte r, g, b;
						sf->format.colorToRGB(sf->getPixel(x, y), r, g, b);
						fputc(r, f); fputc(g, f); fputc(b, f);
					}
				fclose(f);
				if (g_log)
					fprintf(g_log, "# shot %dx%d bpp %d\n", sf->w, sf->h, sf->format.bytesPerPixel);
				g_system->unlockScreen();
			}
		} else if (l.cmd == "quit") {
			SDL_Event e;
			memset(&e, 0, sizeof(e));
			e.type = SDL_QUIT;
			g_pending.push_back(e);
		}
	}
}
} // namespace

extern "C" int __wrap_SDL_PollEvent(SDL_Event *ev) {
	if (!g_init)
		init();
	if (!g_pending.empty()) {
		if (ev)
			*ev = g_pending.front();
		g_pending.erase(g_pending.begin());
		return 1;
	}
	int r = __real_SDL_PollEvent(ev);
	if (r == 0)
		endOfFrame();
	return r;
}

extern "C" Uint32 __wrap_SDL_GetTicks(void) {
	// A loop that waits for the clock without polling events still ends.
	if (++g_calls % 2000 == 0)
		g_now++;
	return g_now;
}

extern "C" void __wrap_SDL_Delay(Uint32 ms) {
	g_now += ms;
}
