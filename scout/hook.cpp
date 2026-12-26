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
//   "<frame> lua <code>", "<frame> mark <name>", "<frame> quit",
//   "<frame> shot <file.ppm>", "<frame> cgon", "<frame> cgdump"
//   (callgrind --zero-before=grim_scout_cgon --dump-before=grim_scout_cgdump).
// - A log (GRIM_LOG): one line per frame with the instructions the main
//   thread ran in user space (perf_event_open), every tenth frame the bytes
//   of heap in use (mallinfo2), and the marks.
#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include <SDL.h>
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <malloc.h>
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
#include "engines/engine.h"
#include "common/error.h"

// The heap, counted exactly: malloc and friends defined here take the place of libc's
// for the program and all its libraries. A block counts as its usable size plus one
// size_t of header. g_heapPeak is the highest value since the last log line.
#include <fcntl.h>
#include <unistd.h>
long g_scoutFrame;
extern "C" {
void *__libc_malloc(size_t);
void __libc_free(void *);
void *__libc_calloc(size_t, size_t);
void *__libc_realloc(void *, size_t);
void *__libc_memalign(size_t, size_t);
}
namespace TinyGL { uint32 scoutDrawCallPeak(); void getSurfaceRef(Graphics::Surface &surface); }
static size_t g_heapCur, g_heapPeak, g_heapBlocks;
// Blocks asked for by SDL itself (its surfaces and tables) are counted apart: the badge has no SDL.
// A call counts as SDL's when its return address lies in a libSDL mapping.
#include <link.h>
static struct { uintptr_t lo, hi; } g_sdlMap[16];
static int g_sdlMaps = -1;
static int sdlPhdr(struct dl_phdr_info *i, size_t, void *) {
	if (!i->dlpi_name || !strstr(i->dlpi_name, "libSDL"))
		return 0;
	for (int k = 0; k < i->dlpi_phnum && g_sdlMaps < 16; k++)
		if (i->dlpi_phdr[k].p_type == PT_LOAD && (i->dlpi_phdr[k].p_flags & PF_X)) {
			g_sdlMap[g_sdlMaps].lo = i->dlpi_addr + i->dlpi_phdr[k].p_vaddr;
			g_sdlMap[g_sdlMaps].hi = g_sdlMap[g_sdlMaps].lo + i->dlpi_phdr[k].p_memsz;
			g_sdlMaps++;
		}
	return 0;
}
static inline bool fromSdl(void *ra) {
	if (g_sdlMaps < 0) {
		g_sdlMaps = 0;
		dl_iterate_phdr(sdlPhdr, nullptr);
	}
	for (int k = 0; k < g_sdlMaps; k++)
		if ((uintptr_t)ra >= g_sdlMap[k].lo && (uintptr_t)ra < g_sdlMap[k].hi)
			return true;
	return false;
}
static size_t g_sdlCur, g_enginePeak;
static inline void heapAdd(void *p, void *ra) {
	if (!p) return;
	size_t n = malloc_usable_size(p) + sizeof(size_t);
	size_t c = __atomic_add_fetch(&g_heapCur, n, __ATOMIC_RELAXED);
	__atomic_add_fetch(&g_heapBlocks, 1, __ATOMIC_RELAXED);
	if (fromSdl(ra)) __atomic_add_fetch(&g_sdlCur, n, __ATOMIC_RELAXED);
	if (c > g_heapPeak) g_heapPeak = c;
	if (c - g_sdlCur > g_enginePeak) g_enginePeak = c - g_sdlCur;
}
static inline void heapSub(void *p, void *ra) {
	if (!p) return;
	size_t n = malloc_usable_size(p) + sizeof(size_t);
	__atomic_sub_fetch(&g_heapCur, n, __ATOMIC_RELAXED);
	__atomic_sub_fetch(&g_heapBlocks, 1, __ATOMIC_RELAXED);
	if (fromSdl(ra) && g_sdlCur >= n) __atomic_sub_fetch(&g_sdlCur, n, __ATOMIC_RELAXED);
}
#define RA __builtin_return_address(0)
extern "C" {
// GRIM_MTRACE=<file>: every malloc of the first frames (size, caller), to find what differs between two runs
static int g_mtrace = -2;
static void mtrace(size_t n, void *ra) {
	if (g_mtrace == -2) {
		g_mtrace = -1;
		const char *f = getenv("GRIM_MTRACE");
		if (f) g_mtrace = open(f, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	}
	if (g_mtrace < 0 || g_scoutFrame > 12) return;
	char b[64];
	int l = snprintf(b, sizeof(b), "%zu %p\n", n, ra);
	if (write(g_mtrace, b, l) < 0) {}
}
void *malloc(size_t n) { mtrace(n, RA); void *p = __libc_malloc(n); heapAdd(p, RA); return p; }
void free(void *p) { heapSub(p, RA); __libc_free(p); }
void *calloc(size_t a, size_t b) { mtrace(a * b, RA); void *p = __libc_calloc(a, b); heapAdd(p, RA); return p; }
void *realloc(void *o, size_t n) { mtrace(n, RA); heapSub(o, RA); void *p = __libc_realloc(o, n); if (p) heapAdd(p, RA); else if (n) heapAdd(o, RA); return p; }
void *memalign(size_t a, size_t n) { void *p = __libc_memalign(a, n); heapAdd(p, RA); return p; }
void *aligned_alloc(size_t a, size_t n) { void *p = __libc_memalign(a, n); heapAdd(p, RA); return p; }
int posix_memalign(void **r, size_t a, size_t n) { void *p = __libc_memalign(a, n); if (!p) return 12; heapAdd(p, RA); *r = p; return 0; }
}

// The scripts seed rand() from the clock: always the same seed here, so two runs draw the same frames.
// rand() is also the engine's own generator here, so that no library call in between changes the sequence.
static unsigned g_rand = 20261226;
extern "C" void __wrap_srand(unsigned) { g_rand = 20261226; }
static unsigned g_randCalls;
extern "C" int __wrap_rand(void) {
	// 31 bits, as glibc gives: the scripts divide by RAND_MAX
	g_randCalls++;
	g_rand ^= g_rand << 13; g_rand ^= g_rand >> 17; g_rand ^= g_rand << 5;
	return (int)(g_rand & 0x7fffffff);
}

extern "C" {
int __real_SDL_PollEvent(SDL_Event *ev);
Uint32 __real_SDL_GetTicks(void);
void __real_SDL_Delay(Uint32 ms);
int __real_SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained);
}

// For callgrind --zero-before=grim_scout_cgon --dump-before=grim_scout_cgdump
// (no valgrind headers on this PC, so no client requests).
extern "C" {
__attribute__((noinline)) void grim_scout_cgon() { __asm__(""); }
__attribute__((noinline)) void grim_scout_cgdump() { __asm__(""); }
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
// Sound and timers run on the main thread, from the virtual clock: the same
// frame then holds the same work on every run, also under valgrind.
SDL_AudioCallback g_audioCb = nullptr;
void *g_audioUser = nullptr;
int g_audioRate = 44100, g_audioChunk = 1024, g_audioBytesPerFrame = 4;
long long g_audioOwed = 0; // sample frames * 1000
SDL_TimerCallback g_timerCb = nullptr;
void *g_timerParam = nullptr;
std::vector<Uint8> g_audioBuf;
long long g_audioCalls = 0;

void advanceClock(unsigned ms) {
	// timers every 10 ms, sound in the device's chunks
	while (ms > 0) {
		unsigned slice = ms > 10 ? 10 : ms;
		g_now += slice;
		ms -= slice;
		if (g_timerCb)
			g_timerCb(slice, g_timerParam);
		if (g_audioCb) {
			g_audioOwed += (long long)slice * g_audioRate;
			while (g_audioOwed >= (long long)g_audioChunk * 1000) {
				g_audioOwed -= (long long)g_audioChunk * 1000;
				g_audioBuf.resize(g_audioChunk * g_audioBytesPerFrame);
				g_audioCb(g_audioUser, g_audioBuf.data(), (int)g_audioBuf.size());
				g_audioCalls++;
			}
		}
	}
}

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
		if (g_frame % 10 == 0) {
			// the C heap in use: malloc arena plus mmapped blocks
			struct mallinfo2 mi = mallinfo2();
			fprintf(g_log, "h %ld %zu\n", g_frame, mi.uordblks + mi.hblkhd);
			// p: exact count: now, highest since the last line, blocks
			// then: SDL's own blocks now, and the highest value of (all - SDL's) since the last line
			fprintf(g_log, "p %ld %zu %zu %zu %zu %zu\n", g_frame, g_heapCur, g_heapPeak, g_heapBlocks, g_sdlCur, g_enginePeak);
			g_heapPeak = g_heapCur;
			g_enginePeak = g_heapCur - g_sdlCur;
			// d: the most draw-call memory one frame took since the last line
			fprintf(g_log, "d %ld %u\n", g_frame, (unsigned)TinyGL::scoutDrawCallPeak());
		}
	}
	static int fbHash = -1;
	if (fbHash < 0) fbHash = getenv("GRIM_FBHASH") ? 1 : 0;
	if (fbHash && g_log && g_frame > 5) {
		// x: a hash of TinyGL's colour buffer, to find the first frame in which two runs differ
		Graphics::Surface sf;
		TinyGL::getSurfaceRef(sf);
		uint32 h = 2166136261u;
		const byte *px = (const byte *)sf.getPixels();
		if (px)
			for (int i = 0; i < sf.h * sf.pitch; i++) h = (h ^ px[i]) * 16777619u;
		void *probe = malloc(24);
		int onStack;
		fprintf(g_log, "x %ld %08x rand %u ms %u heap %p stack %p\n", g_frame, h, g_randCalls, (unsigned)g_system->getMillis(), probe, (void *)&onStack);
		free(probe);
		c = readCount();
	}
	g_lastCount = c;
	g_frame++;
	g_scoutFrame = g_frame;
	advanceClock(g_step);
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
		} else if (l.cmd == "cgon") {
			grim_scout_cgon();
		} else if (l.cmd == "cgdump") {
			grim_scout_cgdump();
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
		} else if (l.cmd == "save") {
			// save <file>: the engine writes its save game at the end of this frame
			Grim::g_grim->saveGame(l.arg.c_str());
		} else if (l.cmd == "load") {
			// load <file>: the engine restores that save game
			Grim::g_grim->loadGame(l.arg.c_str());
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

extern "C" int __wrap_SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained) {
	int r = __real_SDL_OpenAudio(desired, obtained);
	const SDL_AudioSpec *sp = obtained ? obtained : desired;
	g_audioCb = desired->callback;
	g_audioUser = desired->userdata;
	g_audioRate = sp->freq;
	g_audioChunk = sp->samples;
	g_audioBytesPerFrame = sp->channels * (SDL_AUDIO_BITSIZE(sp->format) / 8);
	return r;
}

// The device stays paused: SDL's own audio thread never calls the mixer.
extern "C" void __wrap_SDL_PauseAudio(int) {
}

extern "C" SDL_TimerID __wrap_SDL_AddTimer(Uint32, SDL_TimerCallback cb, void *param) {
	g_timerCb = cb;
	g_timerParam = param;
	return 1;
}

extern "C" SDL_bool __wrap_SDL_RemoveTimer(SDL_TimerID) {
	g_timerCb = nullptr;
	return SDL_TRUE;
}
