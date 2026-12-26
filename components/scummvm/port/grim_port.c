// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See grim_port.h.

#include "grim_port.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scummvm_tanmatsu.h"
#include "sdlog.h"
#include "tpk_profiler.h"

static char const TAG[] = "grim";

void (*grim_port_loop_hook)(void);
void (*grim_port_key_hook)(int key);
volatile uint32_t grim_port_pictures;
volatile uint32_t grim_port_present_us;

int64_t grim_port_us(void) {
    return esp_timer_get_time();
}

uint32_t grim_port_psram_free(void) {
    return heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
}

uint32_t grim_port_psram_lowest(void) {
    return heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);
}

uint32_t grim_port_psram_largest(void) {
    return heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
}

uint32_t grim_port_internal_free(void) {
    return heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
}

uint32_t grim_port_internal_largest(void) {
    return heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
}

void grim_port_log(const char* text) {
    ESP_LOGI(TAG, "%s", text);
#ifndef SCUMMVM_RELEASE
    sdlog_flush();
#endif
}

volatile uint32_t grim_port_allocs;
volatile uint32_t grim_port_frees;

// Called by the heap for every block (CONFIG_HEAP_USE_HOOKS). Only counts.
void esp_heap_trace_alloc_hook(void* ptr, size_t size, uint32_t caps) {
    (void)ptr;
    (void)size;
    (void)caps;
    grim_port_allocs = grim_port_allocs + 1;
}

void esp_heap_trace_free_hook(void* ptr) {
    (void)ptr;
    grim_port_frees = grim_port_frees + 1;
}

extern uint8_t scummvm_plugin_area[];

void grim_port_profile_start(void) {
#ifndef SCUMMVM_RELEASE
    tpk_profiler_code_range(scummvm_plugin_area, scummvm_plugin_area + SCUMMVM_PLUGIN_AREA_KB * 1024);
    tpk_profiler_start(xTaskGetCurrentTaskHandle(), xPortGetCoreID());
#endif
}

void grim_port_profile_stop(void) {
#ifndef SCUMMVM_RELEASE
    tpk_profiler_stop(SCUMMVM_DIR "/tprofile.bin");
#endif
}

// The engine's second thread (TinyGL's present worker, patches/classic-path.patch):
// on core 1 beside the mixer, below it in priority, with its stack in PSRAM
// (internal RAM has 46 KB left).
#include "esp_pthread.h"
void grim_port_worker_begin(void) {
    esp_pthread_cfg_t cfg = esp_pthread_get_default_config();
    cfg.stack_size = 48 * 1024;
    cfg.prio = 5;
    cfg.pin_to_core = 1;
    cfg.thread_name = "grim-draw";
    cfg.stack_alloc_caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    esp_pthread_set_cfg(&cfg);
}

// pthread_self() asserts in a task that is not a pthread (the engine's).
void *grim_port_thread(void) {
    return xTaskGetCurrentTaskHandle();
}
