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
// - "<frame> notice <text>", "<frame> leave": the port's line over the picture and its way out.
// - A log (GRIM_LOG): one line per frame with the instructions the main
//   thread ran in user space (perf_event_open), every tenth frame the bytes
//   of heap in use (mallinfo2), and the marks.
#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include <pthread.h>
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
namespace Grim { extern const char *g_scoutNotice; }

#include "common/scummsys.h"
#include "common/str.h"
#include "common/system.h"
#include "common/events.h"
#include "graphics/surface.h"
#include "engines/grim/grim.h"
#include "engines/grim/actor.h"
#include "engines/grim/set.h"
namespace Grim { int scoutWalkMode(int tank); int scoutMouseShape(); }
namespace Grim { void portKey(int key); }
extern "C" volatile int grim_port_device;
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
namespace TinyGL { uint32 scoutDrawCallPeak(); void getSurfaceRef(Graphics::Surface &surface); void scoutJoin(); }
static size_t g_heapCur, g_heapPeak, g_heapBlocks;
// Two builds of the program draw the same frames only when their heaps lie at the same addresses
// (Lua 3.1 hashes by address): before the first allocation the break moves to a fixed address,
// so the size of the binary does not shift the heap. Needs setarch -R.
static inline void fixedBreak() {
	static bool done;
	if (done) return;
	done = true;
	const char *base = (const char *)0x4000000;
	const char *cur = (const char *)sbrk(0);
	if (cur < base)
		sbrk(base - cur);
}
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
// GRIM_HEAPDUMP=1: every live block with the call stack that made it (6 return addresses), so
// that the script command "heapdump <file>" can list the live bytes per call stack. Two dumps
// at the same place in the game, some sets apart, show what grows.
#include <execinfo.h>
#define HD_SLOTS (1u << 22)
#define HD_STACKS (1u << 16)
#define HD_DEPTH 8
struct HdBlock { void *p; uint32 size; uint32 stack; };
struct HdStack { void *ra[HD_DEPTH]; uint32 used; uint32 calls; uint64 callBytes; };
static HdBlock *g_hdBlocks;
static HdStack *g_hdStacks;
static int g_hd = -1;
static __thread int g_hdBusy;
static volatile int g_hdLock;
static void hdInit() {
	g_hd = 0;
	if (!getenv("GRIM_HEAPDUMP")) return;
	g_hdBusy++;
	g_hdBlocks = (HdBlock *)__libc_calloc(HD_SLOTS, sizeof(HdBlock));
	g_hdStacks = (HdStack *)__libc_calloc(HD_STACKS, sizeof(HdStack));
	void *warm[4]; backtrace(warm, 4); // loads libgcc now, not inside a malloc
	g_hdBusy--;
	g_hd = 1;
}
static void hdAdd(void *p, size_t n) {
	if (g_hd < 0) hdInit();
	if (g_hd != 1 || g_hdBusy) return;
	g_hdBusy++;
	void *bt[HD_DEPTH + 3] = {};
	backtrace(bt, HD_DEPTH + 3);
	uintptr_t h = 0;
	for (int i = 1; i < HD_DEPTH + 1; i++) h = h * 1000003u ^ (uintptr_t)bt[i];
	while (__sync_lock_test_and_set(&g_hdLock, 1)) {}
	uint32 si = (uint32)(h ^ (h >> 16)) % HD_STACKS;
	for (;; si = (si + 1) % HD_STACKS) {
		if (!g_hdStacks[si].used) { memcpy(g_hdStacks[si].ra, bt + 1, sizeof(g_hdStacks[si].ra)); g_hdStacks[si].used = 1; break; }
		if (!memcmp(g_hdStacks[si].ra, bt + 1, sizeof(g_hdStacks[si].ra))) break;
	}
	g_hdStacks[si].calls++; g_hdStacks[si].callBytes += n;
	uint32 bi = (uint32)(((uintptr_t)p >> 4) * 2654435761u) % HD_SLOTS;
	while (g_hdBlocks[bi].p && g_hdBlocks[bi].p != (void *)1) bi = (bi + 1) % HD_SLOTS;
	g_hdBlocks[bi].p = p; g_hdBlocks[bi].size = (uint32)n; g_hdBlocks[bi].stack = si;
	__sync_lock_release(&g_hdLock);
	g_hdBusy--;
}
static void hdSub(void *p) {
	if (g_hd != 1 || g_hdBusy) return;
	while (__sync_lock_test_and_set(&g_hdLock, 1)) {}
	uint32 bi = (uint32)(((uintptr_t)p >> 4) * 2654435761u) % HD_SLOTS;
	for (; g_hdBlocks[bi].p; bi = (bi + 1) % HD_SLOTS)
		if (g_hdBlocks[bi].p == p) { g_hdBlocks[bi].p = (void *)1; break; }
	__sync_lock_release(&g_hdLock);
}
static void hdDump(const char *file) {
	if (g_hd != 1) return;
	g_hdBusy++;
	uint64 *bytes = (uint64 *)__libc_calloc(HD_STACKS, 16);
	for (uint32 i = 0; i < HD_SLOTS; i++)
		if (g_hdBlocks[i].p > (void *)1) { bytes[g_hdBlocks[i].stack * 2] += g_hdBlocks[i].size; bytes[g_hdBlocks[i].stack * 2 + 1]++; }
	FILE *f = fopen(file, "w");
	FILE *m = fopen("/proc/self/maps", "r");
	char line[256];
	if (m && fgets(line, sizeof(line), m)) fprintf(f, "# %s", line);
	if (m) fclose(m);
	for (uint32 i = 0; i < HD_STACKS; i++)
		if (bytes[i * 2]) {
			fprintf(f, "%llu %llu", (unsigned long long)bytes[i * 2], (unsigned long long)bytes[i * 2 + 1]);
			for (int k = 0; k < HD_DEPTH; k++) fprintf(f, " %p", g_hdStacks[i].ra[k]);
			fprintf(f, "\n");
		}
	fclose(f);
	__libc_free(bytes);
	g_hdBusy--;
}
// "calldump <file>": allocation calls and bytes per call stack since the last calldump.
static void hdCallDump(const char *file) {
	if (g_hd != 1) return;
	g_hdBusy++;
	FILE *f = fopen(file, "w");
	for (uint32 i = 0; i < HD_STACKS; i++)
		if (g_hdStacks[i].calls) {
			fprintf(f, "%llu %u", (unsigned long long)g_hdStacks[i].callBytes, g_hdStacks[i].calls);
			for (int k = 0; k < HD_DEPTH; k++) fprintf(f, " %p", g_hdStacks[i].ra[k]);
			fprintf(f, "\n");
			g_hdStacks[i].calls = 0; g_hdStacks[i].callBytes = 0;
		}
	fclose(f);
	g_hdBusy--;
}
static inline void heapAdd(void *p, void *ra) {
	if (!p) return;
	size_t n = malloc_usable_size(p) + sizeof(size_t);
	hdAdd(p, n);
	size_t c = __atomic_add_fetch(&g_heapCur, n, __ATOMIC_RELAXED);
	__atomic_add_fetch(&g_heapBlocks, 1, __ATOMIC_RELAXED);
	if (fromSdl(ra)) __atomic_add_fetch(&g_sdlCur, n, __ATOMIC_RELAXED);
	if (c > g_heapPeak) g_heapPeak = c;
	if (c - g_sdlCur > g_enginePeak) g_enginePeak = c - g_sdlCur;
}
static inline void heapSub(void *p, void *ra) {
	if (!p) return;
	hdSub(p);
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
// GRIM_MLIST=<n>: the first n malloc() calls with size and address on stderr, to find where the
// heaps of two builds part.
static void mlist(size_t n, void *p) {
	static int left = -1;
	if (left < 0) { const char *e = getenv("GRIM_MLIST"); left = e ? atoi(e) : 0; }
	if (left > 0) { left--; char b[64]; int l = snprintf(b, sizeof(b), "m %zu %p\n", n, p); if (write(2, b, l)) {} }
}
void *malloc(size_t n) { fixedBreak(); mtrace(n, RA); void *p = __libc_malloc(n); heapAdd(p, RA); mlist(n, p); return p; }
void free(void *p) { heapSub(p, RA); __libc_free(p); }
void *calloc(size_t a, size_t b) { fixedBreak(); mtrace(a * b, RA); void *p = __libc_calloc(a, b); heapAdd(p, RA); return p; }
void *realloc(void *o, size_t n) { fixedBreak(); mtrace(n, RA); heapSub(o, RA); void *p = __libc_realloc(o, n); if (p) heapAdd(p, RA); else if (n) heapAdd(o, RA); return p; }
void *memalign(size_t a, size_t n) { fixedBreak(); void *p = __libc_memalign(a, n); heapAdd(p, RA); return p; }
void *aligned_alloc(size_t a, size_t n) { fixedBreak(); void *p = __libc_memalign(a, n); heapAdd(p, RA); return p; }
int posix_memalign(void **r, size_t a, size_t n) { fixedBreak(); void *p = __libc_memalign(a, n); if (!p) return 12; heapAdd(p, RA); *r = p; return 0; }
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

#include "../components/scummvm/port/film_mix.h"
#include "../components/scummvm/port/nice_mix.h"
// "Picture: nice": what the engine hands over (grim_port_under()), mixed each frame as the
// badge's backend does it, into two buffers in turn, so that its cost is in the frame's count.
const unsigned short *g_hookUnderFull, *g_hookUnderHalf;
unsigned g_hookUnderSerial;
static uint16_t g_hookNice[2][640 * 480];
static unsigned g_hookNiceSerial[2];
static uint8_t g_hookNiceClean[2][240];
static int g_hookNiceAt;
static bool g_hookNiceShown; // g_hookNice[g_hookNiceAt ^ 1] is this frame's picture
extern "C" void grim_port_under(const unsigned short *full, const unsigned short *half, unsigned serial) {
	g_hookUnderFull = full;
	g_hookUnderHalf = half;
	g_hookUnderSerial = serial;
}
const unsigned short *g_hookFilm; // a large film's picture (grim_port_film())
const unsigned short *g_hookCover; // the port's own screen, 800x480 (grim_port_cover())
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
pthread_t g_mainThread = pthread_self();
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
				{ // GRIM_AUDIODUMP=<file>: the mixed sound, raw, as the mixer made it
					static FILE *dump = getenv("GRIM_AUDIODUMP") ? fopen(getenv("GRIM_AUDIODUMP"), "wb") : nullptr;
					if (dump)
						fwrite(g_audioBuf.data(), 1, g_audioBuf.size(), dump);
				}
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
	g_hookNiceShown = false;
	if (g_hookUnderFull && !g_hookFilm) {
		Graphics::Surface gl;
		TinyGL::getSurfaceRef(gl);
		if (gl.w == 320 && gl.h == 240 && gl.format.bytesPerPixel == 2) {
			const long long c0 = readCount();
			if (g_hookNiceSerial[g_hookNiceAt] != g_hookUnderSerial) {
				memset(g_hookNiceClean[g_hookNiceAt], 0, 240);
				g_hookNiceSerial[g_hookNiceAt] = g_hookUnderSerial;
			}
			nice_mix(g_hookNice[g_hookNiceAt], (const uint16_t *)gl.getPixels(), g_hookUnderFull, g_hookUnderHalf, g_hookNiceClean[g_hookNiceAt]);
			int clean = 0;
			for (int y = 0; y < 240; y++)
				clean += g_hookNiceClean[g_hookNiceAt][y];
			g_hookNiceAt ^= 1;
			g_hookNiceShown = true;
			if (g_log) // n: what the mix cost, and the rows it found untouched
				fprintf(g_log, "n %ld %lld %d\n", g_frame, readCount() - c0, clean);
		}
	}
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
	static int yawLog = -1;
	if (yawLog < 0) yawLog = getenv("GRIM_YAWLOG") ? 1 : 0;
	if (yawLog && g_log && Grim::g_grim && Grim::g_grim->getSelectedActor())
		fprintf(g_log, "yaw %u %.2f %d %.5f %.5f\n", (unsigned)g_system->getMillis(), Grim::g_grim->getSelectedActor()->getYaw().getDegrees(),
		        (int)Grim::g_grim->getSelectedActor()->isTalking(), Grim::g_grim->getSelectedActor()->getPos().x(),
		        Grim::g_grim->getSelectedActor()->getPos().y());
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
		} else if (l.cmd == "joy" || l.cmd == "joybtn" || l.cmd == "mouse" || l.cmd == "mbtn") {
			// joy <axis> <-32767..32767>, joybtn <ScummVM button number> down|up,
			// mouse <x> <y> in the game's 640x480, mbtn <1|2|3> down|up: events as a backend sends them
			Common::Event ev;
			int a = 0, b = 0;
			char w[16] = "";
			if (l.cmd == "joy") {
				sscanf(l.arg.c_str(), "%d %d", &a, &b);
				ev.type = Common::EVENT_JOYAXIS_MOTION;
				ev.joystick.axis = a;
				ev.joystick.position = b;
			} else if (l.cmd == "joybtn") {
				sscanf(l.arg.c_str(), "%d %15s", &a, w);
				ev.type = !strcmp(w, "down") ? Common::EVENT_JOYBUTTON_DOWN : Common::EVENT_JOYBUTTON_UP;
				ev.joystick.button = a;
			} else {
				static int mx, my;
				if (l.cmd == "mouse") {
					sscanf(l.arg.c_str(), "%d %d", &mx, &my);
					ev.type = Common::EVENT_MOUSEMOVE;
				} else {
					sscanf(l.arg.c_str(), "%d %15s", &a, w);
					bool down = !strcmp(w, "down");
					ev.type = a == 1 ? (down ? Common::EVENT_LBUTTONDOWN : Common::EVENT_LBUTTONUP)
					        : a == 2 ? (down ? Common::EVENT_RBUTTONDOWN : Common::EVENT_RBUTTONUP)
					                 : (down ? Common::EVENT_MBUTTONDOWN : Common::EVENT_MBUTTONUP);
				}
				ev.mouse.x = mx * g_system->getWidth() / 640;
				ev.mouse.y = my * g_system->getHeight() / 480;
			}
			g_system->getEventManager()->pushEvent(ev);
		} else if (l.cmd == "port") {
			// port <n>: one of the port's own keys (1 F1, 2 F2, 3 F3, 4 Tab, 9 the power button)
			Grim::portKey(atoi(l.arg.c_str()));
		} else if (l.cmd == "dev") {
			// dev <n>: the device used last (0 keys, 1 gamepad, 2 mouse), for the menu's bottom line
			grim_port_device = atoi(l.arg.c_str());
		} else if (l.cmd == "hover") {
			// hover <note>: the shape of the mouse pointer now (-1 hidden, 0 plain, 1 a thing, 2 to 5 arrows)
			if (g_log)
				fprintf(g_log, "hover %ld shape %d %s\n", g_frame, Grim::scoutMouseShape(), l.arg.c_str());
		} else if (l.cmd == "walkmode") {
			// walkmode 0|1: modern or tank, as the port's menu sets it
			int now = Grim::scoutWalkMode(atoi(l.arg.c_str()));
			if (g_log)
				fprintf(g_log, "walkmode %d\n", now);
		} else if (l.cmd == "pos") {
			// where the player's actor is and where it looks, with the game's clock
			Grim::Actor *act = Grim::g_grim ? Grim::g_grim->getSelectedActor() : nullptr;
			if (act && g_log)
				fprintf(g_log, "pos %ld ms %u x %.4f y %.4f z %.4f yaw %.2f talking %d %s set %s cam %d\n", g_frame, (unsigned)g_system->getMillis(),
				        act->getPos().x(), act->getPos().y(), act->getPos().z(), act->getYaw().getDegrees(),
				        (int)act->isTalking(), l.arg.c_str(), Grim::g_grim->getCurrSet() ? Grim::g_grim->getCurrSet()->getName().c_str() : "none",
				        Grim::g_grim->getCurrSet() ? Grim::g_grim->getCurrSet()->getSetup() : -1);
		} else if (l.cmd == "lua") {
			if (Grim::g_grim)
				Grim::g_grim->debugLua(Common::String(l.arg.c_str()));
		} else if (l.cmd == "cgon") {
			grim_scout_cgon();
		} else if (l.cmd == "calldump") {
			hdCallDump(l.arg.c_str());
		} else if (l.cmd == "heapdump") {
			hdDump(l.arg.c_str());
		} else if (l.cmd == "cgdump") {
			grim_scout_cgdump();
		} else if (l.cmd == "shot") {
			Graphics::Surface *sf = g_system->lockScreen();
			if (sf && g_hookCover) {
				// the port's own screen: the panel's picture, 800x480
				FILE *f = fopen(l.arg.c_str(), "wb");
				fprintf(f, "P6 800 480 255\n");
				for (int i = 0; i < 800 * 480; i++) {
					const unsigned p = g_hookCover[i];
					const unsigned r = p >> 11, g = p >> 5 & 63, b = p & 31;
					fputc(r << 3 | r >> 2, f); fputc(g << 2 | g >> 4, f); fputc(b << 3 | b >> 2, f);
				}
				fclose(f);
				if (g_log)
					fprintf(g_log, "# shot 800x480 menu\n");
				g_system->unlockScreen();
			} else if (sf && g_hookNiceShown && !g_hookFilm) {
				FILE *f = fopen(l.arg.c_str(), "wb");
				fprintf(f, "P6 640 480 255\n");
				for (int i = 0; i < 640 * 480; i++) {
					byte r, g, b;
					sf->format.colorToRGB(g_hookNice[g_hookNiceAt ^ 1][i], r, g, b);
					fputc(r, f); fputc(g, f); fputc(b, f);
				}
				fclose(f);
				// and the game's own picture beside it, to compare: <name>.game.ppm
				f = fopen((l.arg + ".game.ppm").c_str(), "wb");
				fprintf(f, "P6 320 240 255\n");
				for (int i = 0; i < 320 * 240; i++) {
					byte r, g, b;
					sf->format.colorToRGB(((const uint16_t *)sf->getPixels())[i], r, g, b);
					fputc(r, f); fputc(g, f); fputc(b, f);
				}
				fclose(f);
				if (g_log)
					fprintf(g_log, "# shot 640x480 nice\n");
				g_system->unlockScreen();
			} else if (sf && g_hookFilm && sf->w == 320 && sf->h == 240 && sf->format.bytesPerPixel == 2) {
				// a large film: the panel's picture, 640x480
				std::vector<uint16_t> out(640 * 480);
				film_mix(out.data(), g_hookFilm, (const uint16_t *)sf->getPixels(), 320, 240);
				FILE *f = fopen(l.arg.c_str(), "wb");
				fprintf(f, "P6 640 480 255\n");
				for (uint16_t p : out) {
					byte r, g, b;
					sf->format.colorToRGB(p, r, g, b);
					fputc(r, f); fputc(g, f); fputc(b, f);
				}
				fclose(f);
				if (g_log)
					fprintf(g_log, "# shot 640x480 film\n");
				g_system->unlockScreen();
			} else if (sf) {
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
		} else if (l.cmd == "notice") {
			// notice <text>: the port's line over the picture (no text: take it away)
			static std::string text;
			text = l.arg;
			Grim::g_scoutNotice = text.empty() ? nullptr : text.c_str();
		} else if (l.cmd == "leave") {
			// leave: what the badge's power button does at its second press
			Grim::g_grim->quitGame();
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
	TinyGL::scoutJoin(); // the picture of the last frame is complete before a script line looks at it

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
	// Only the engine's thread moves the clock: a run with the picture on a second thread
	// (GRIM_ASYNC) then sees the same times as a run without.
	if (pthread_equal(pthread_self(), g_mainThread) && ++g_calls % 2000 == 0)
		g_now++;
	return g_now;
}

extern "C" void __wrap_SDL_Delay(Uint32 ms) {
	if (pthread_equal(pthread_self(), g_mainThread))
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

// ---- films: the port's JPEG decoder on the PC (on the badge it is the P4's hardware decoder,
// components/scummvm/port/grim_port.c). stb_image, baseline JPEG only, to RGB565.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "stb_image.h"
static unsigned short *s_jpegOut;
static int s_jpegRoom;
unsigned long long grim_scout_jpegs, grim_scout_jpeg_bytes;
// A film of twice the render's size, handed over by the engine: kept for the "shot" command,
// which mixes it with the game's picture as the badge's backend does (port/film_mix.h).
extern "C" void grim_port_film(const unsigned short *pixels, int width, int height) {
	g_hookFilm = (width == 640 && height == 480) ? pixels : nullptr;
}
extern "C" const unsigned short *grim_port_jpeg(const unsigned char *jpg, unsigned size, int *w, int *h) {
	int n = 0;
	unsigned char *rgb = stbi_load_from_memory(jpg, (int)size, w, h, &n, 3);
	if (!rgb)
		return nullptr;
	if (*w * *h > s_jpegRoom) {
		s_jpegRoom = *w * *h;
		s_jpegOut = (unsigned short *)realloc(s_jpegOut, s_jpegRoom * 2);
	}
	for (int i = 0; i < *w * *h; i++)
		s_jpegOut[i] = (unsigned short)(((rgb[i * 3] >> 3) << 11) | ((rgb[i * 3 + 1] >> 2) << 5) | (rgb[i * 3 + 2] >> 3));
	stbi_image_free(rgb);
	grim_scout_jpegs++;
	grim_scout_jpeg_bytes += size;
	return s_jpegOut;
}
// What port/grim_menu.cpp uses from the app (port/grim_port.c on the badge).
extern "C" {
volatile int grim_port_device;
static int s_hookVolume = 60;
void grim_port_cover(const unsigned short *pixels, int width, int height) {
	g_hookCover = (width == 800 && height == 480) ? pixels : nullptr;
}
int grim_port_volume(int percent) {
	if (percent >= 0)
		s_hookVolume = percent;
	return s_hookVolume;
}
void grim_port_last(const char *set, const char *state) { fprintf(stderr, "last: %s, %s\n", set, state); }
void grim_port_log(const char *text) { fprintf(stderr, "portlog: %s\n", text); }
void grim_port_leave_soon(void) {}
}
extern "C" void grim_port_jpeg_close(void) {
	free(s_jpegOut);
	s_jpegOut = nullptr;
	s_jpegRoom = 0;
	if (getenv("GRIM_LOG") || getenv("GRIM_FILMLOG"))
		fprintf(stderr, "film: %llu pictures, %llu bytes of JPEG\n", grim_scout_jpegs, grim_scout_jpeg_bytes);
}
