#!/usr/bin/env python3
"""Round 4: the picture is made on a second thread (GRIM_ASYNC=1). flipBuffer() hands the frame's
draw calls to a worker: compare with the last frame, rasterise the changed parts, copy them to
the screen. The engine goes on with its scripts and animation meanwhile; its next TinyGL call
waits for the worker (gl_get_context() and the two blit image calls that do not pass it). So
nothing of TinyGL runs on two threads at once, and no frame needs more memory.
usage: apply-cuts9.py <patched dir>   (after apply-cuts8.py; init.cpp is a new patched file)"""
import sys
d = sys.argv[1]

def edit(path, pairs):
    s = open(d + path).read()
    assert "scoutJoin" not in s, path
    for old, new in pairs:
        assert s.count(old) == 1, (path, old)
        s = s.replace(old, new)
    open(d + path, "w").write(s)

edit("/graphics/tinygl/init.cpp", [("""#include "common/singleton.h"
""", """#define FORBIDDEN_SYMBOL_ALLOW_ALL // scout: pthread.h below

#include "common/singleton.h"
"""), ("""GLContext *gl_get_context() {
	assert(gl_ctx);
	return gl_ctx;
}
""", """} // namespace TinyGL

// scout: one worker thread that makes the picture (see scout/apply-cuts9.py)
#include <pthread.h>
#include <stdlib.h>
extern "C" void grim_port_worker_begin() __attribute__((weak)); // the badge: stack and core of the next thread
extern "C" int64_t grim_port_us() __attribute__((weak));       // the badge: a clock, for the timed run

namespace TinyGL {

static pthread_mutex_t s_asyncLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_asyncCond = PTHREAD_COND_INITIALIZER;
static void (*s_asyncJob)();
static volatile bool s_asyncBusy;
static bool s_asyncThread;
static pthread_t s_asyncId;
static void *volatile s_asyncWorker; // the worker thread, as scoutSelf() names it
static int s_asyncOn = -1;
uint32 g_scoutJobUs, g_scoutJoinUs; // time in the worker's jobs, time the engine waited for them

// Which thread runs. Not pthread_self() on the badge: ESP-IDF's stops the program
// when a task that pthread_create() did not make asks (the engine's own task).
extern "C" void *grim_port_thread() __attribute__((weak));
static void *scoutSelf() {
	return grim_port_thread ? grim_port_thread() : (void *)pthread_self();
}

static void *scoutWorker(void *) {
	s_asyncWorker = scoutSelf();
	for (;;) {
		pthread_mutex_lock(&s_asyncLock);
		while (!s_asyncJob)
			pthread_cond_wait(&s_asyncCond, &s_asyncLock);
		void (*job)() = s_asyncJob;
		pthread_mutex_unlock(&s_asyncLock);
		int64_t t0 = grim_port_us ? grim_port_us() : 0;
		job();
		if (grim_port_us)
			g_scoutJobUs += (uint32)(grim_port_us() - t0);
		pthread_mutex_lock(&s_asyncLock);
		s_asyncJob = nullptr;
		s_asyncBusy = false;
		pthread_cond_broadcast(&s_asyncCond);
		pthread_mutex_unlock(&s_asyncLock);
	}
	return nullptr;
}

// Waits until the worker has finished the picture. Every TinyGL call of the engine comes here.
void scoutJoin() {
	if (!s_asyncBusy || scoutSelf() == s_asyncWorker)
		return;
	int64_t t0 = grim_port_us ? grim_port_us() : 0;
	pthread_mutex_lock(&s_asyncLock);
	while (s_asyncBusy)
		pthread_cond_wait(&s_asyncCond, &s_asyncLock);
	pthread_mutex_unlock(&s_asyncLock);
	if (grim_port_us)
		g_scoutJoinUs += (uint32)(grim_port_us() - t0);
}

// Runs job on the worker and returns at once; false when GRIM_ASYNC is not set.
bool scoutAsyncStart(void (*job)()) {
	int &on = s_asyncOn;
	if (on < 0)
		on = getenv("GRIM_ASYNC") ? atoi(getenv("GRIM_ASYNC")) : 0;
	if (!on)
		return false;
	scoutJoin();
	if (!s_asyncThread) {
		if (grim_port_worker_begin)
			grim_port_worker_begin();
		if (pthread_create(&s_asyncId, nullptr, scoutWorker, nullptr) != 0) {
			on = 0;
			return false;
		}
		s_asyncThread = true;
	}
	pthread_mutex_lock(&s_asyncLock);
	s_asyncJob = job;
	s_asyncBusy = true;
	pthread_cond_broadcast(&s_asyncCond);
	pthread_mutex_unlock(&s_asyncLock);
	if (on == 2) // for a test: on the worker, but nothing at the same time
		scoutJoin();
	return true;
}

// For a timed run that measures with and without in one go.
void scoutAsyncSet(int on) {
	scoutJoin();
	s_asyncOn = on;
}

GLContext *gl_get_context() {
	if (s_asyncBusy)
		scoutJoin();
	assert(gl_ctx);
	return gl_ctx;
}
""")])

edit("/graphics/tinygl/zblit.cpp", [("""	if (blitImage != nullptr) {
		blitImage->loadData(surface, colorKey, applyColorKey, zBuffer);
""", """	TinyGL::scoutJoin(); // scout: the worker may be drawing this image
	if (blitImage != nullptr) {
		blitImage->loadData(surface, colorKey, applyColorKey, zBuffer);
"""), ("""	if (blitImage != nullptr) {
		blitImage->dispose();
""", """	TinyGL::scoutJoin();
	if (blitImage != nullptr) {
		blitImage->dispose();
"""), ("void tglUploadBlitImage(", "namespace TinyGL { void scoutJoin(); }\nvoid tglUploadBlitImage(")])

edit("/engines/grim/gfx_tinygl.cpp", [("""void GfxTinyGL::flipBuffer(bool opportunistic) {
	if (opportunistic) {
		g_system->updateScreen();
		return;
	}

	Common::List<Common::Rect> dirtyAreas;
""", """} // namespace Grim
namespace TinyGL { void scoutJoin(); bool scoutAsyncStart(void (*job)()); extern uint32 g_scoutJobUs; }
extern "C" int64_t grim_port_us() __attribute__((weak));
namespace Grim {

static void scoutPresent();

void GfxTinyGL::flipBuffer(bool opportunistic) {
	if (opportunistic) {
		TinyGL::scoutJoin(); // scout: one thread at a time in the backend's picture
		g_system->updateScreen();
		return;
	}
	if (!TinyGL::scoutAsyncStart(scoutPresent)) { // scout: on the worker thread, or here
		int64_t t0 = grim_port_us ? grim_port_us() : 0;
		scoutPresent();
		if (grim_port_us)
			TinyGL::g_scoutJobUs += (uint32)(grim_port_us() - t0);
	}
}

static void scoutPresent() {
	Common::List<Common::Rect> dirtyAreas;
""")])
