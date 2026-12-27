// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See grim_port.h.

#include "audio.h"
#include "grim_port.h"
#include <stdio.h>
#include <stdlib.h>
#include "esp_app_desc.h"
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
volatile int grim_port_device;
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

void grim_port_last(const char* set, const char* state) {
    FILE* f = fopen(SCUMMVM_DIR "/last.txt", "w");
    if (f == NULL) {
        return;
    }
    const esp_app_desc_t* app = esp_app_get_description();
#ifdef SCUMMVM_RELEASE
    const char* kind = "release";
#else
    const char* kind = "debug";
#endif
    fprintf(f, "Grim Fandango %s (%s build of %s %s)\n", app->version, kind, app->date, app->time);
    fprintf(f, "state: %s\n", state);
    fprintf(f, "set: %s\n", set);
    fprintf(f, "pictures shown: %u in %u s\n", (unsigned)grim_port_pictures, (unsigned)(esp_timer_get_time() / 1000000));
    fprintf(f, "psram free: %u, lowest %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
            (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM));
    fprintf(f, "internal free: %u, lowest %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
            (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
    fclose(f);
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

// ---- films --------------------------------------------------------------------------------
#include "bsp/device.h"
#include "driver/jpeg_decode.h"

static jpeg_decoder_handle_t s_jpeg;
static uint8_t*              s_jpeg_out;
static uint8_t*              s_jpeg_other;  // GRIM_FILMZERO: the second of two buffers
static size_t                s_jpeg_room;
static uint32_t              s_jpeg_count, s_jpeg_us, s_jpeg_worst, s_jpeg_failed;
static int64_t               s_jpeg_first, s_jpeg_last;  // when the film's first and last picture were decoded

// The decoder wants a little DMA-capable internal memory, which is nearly
// gone once the game runs (43 KB free): opened before ScummVM starts
// (tanmatsu-kingdoms found the same).
void grim_port_jpeg_open(void) {
    const jpeg_decode_engine_cfg_t cfg = {.timeout_ms = 200};
    if (s_jpeg == NULL && jpeg_new_decoder_engine(&cfg, &s_jpeg) != ESP_OK) {
        ESP_LOGW(TAG, "No JPEG decoder: films will not play");
        s_jpeg = NULL;
    }
}

const uint16_t* grim_port_jpeg(const uint8_t* jpg, unsigned size, int* w, int* h) {
    if (s_jpeg == NULL) {
        return NULL;
    }
    const int64_t              start = esp_timer_get_time();
    jpeg_decode_picture_info_t info;
    // The decoder pads its output to whole blocks of 16x16 (4:2:0): a film
    // with another size or sampling would come out with another stride.
    if (jpeg_decoder_get_info(jpg, size, &info) != ESP_OK || ((info.width | info.height) & 15) != 0 ||
        info.sample_method != JPEG_DOWN_SAMPLING_YUV420 || info.width > 640 || info.height > 480) {
        s_jpeg_failed++;
        return NULL;
    }
    const size_t need = (size_t)info.width * info.height * 2;
    if (need > s_jpeg_room) {
        free(s_jpeg_out);
        free(s_jpeg_other);
        s_jpeg_other                             = NULL;
        const jpeg_decode_memory_alloc_cfg_t use = {.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER};
        s_jpeg_out                               = jpeg_alloc_decoder_mem(need, &use, &s_jpeg_room);
        if (s_jpeg_out == NULL) {
            s_jpeg_room = 0;
            return NULL;
        }
        // GRIM_FILMZERO: the panel is drawn from the picture before this one while this one
        // is decoded, so there are two buffers, filled in turn.
        if (getenv("GRIM_FILMZERO") != NULL) {
            size_t room  = 0;
            s_jpeg_other = jpeg_alloc_decoder_mem(need, &use, &room);
        }
    }
    if (s_jpeg_other != NULL) {
        uint8_t* swap = s_jpeg_out;
        s_jpeg_out    = s_jpeg_other;
        s_jpeg_other  = swap;
    }
    // BGR is the order that gives little-endian RGB565, as the panel and
    // ScummVM's screen have it.
    const jpeg_decode_cfg_t how = {
        .output_format = JPEG_DECODE_OUT_FORMAT_RGB565,
        .rgb_order     = JPEG_DEC_RGB_ELEMENT_ORDER_BGR,
        .conv_std      = JPEG_YUV_RGB_CONV_STD_BT601,
    };
    uint32_t made = 0;
    if (jpeg_decoder_process(s_jpeg, &how, jpg, size, s_jpeg_out, s_jpeg_room, &made) != ESP_OK) {
        s_jpeg_failed++;
        return NULL;
    }
    const uint32_t took = (uint32_t)(esp_timer_get_time() - start);
    if (s_jpeg_count == 0) {
        s_jpeg_first = start;
    }
    s_jpeg_last = start;
    s_jpeg_count++;
    s_jpeg_us += took;
    if (took > s_jpeg_worst) {
        s_jpeg_worst = took;
    }
    *w = (int)info.width;
    *h = (int)info.height;
    return (const uint16_t*)s_jpeg_out;
}

static const uint16_t* s_cover;
static int             s_cover_w, s_cover_h, s_cover_fresh;

void grim_port_cover(const uint16_t* pixels, int width, int height) {
    s_cover       = pixels;
    s_cover_w     = width;
    s_cover_h     = height;
    s_cover_fresh = 1;
}

const uint16_t* grim_port_cover_now(int* width, int* height, int* fresh) {
    *width        = s_cover_w;
    *height       = s_cover_h;
    *fresh        = s_cover_fresh;
    s_cover_fresh = 0;
    return s_cover;
}

int grim_port_volume(int percent) {
    if (percent >= 0) {
        audio_set_volume(percent);
    }
    return audio_get_volume();
}

static const uint16_t* s_film;
static int             s_film_w, s_film_h;

void grim_port_film(const uint16_t* pixels, int width, int height) {
    s_film   = pixels;
    s_film_w = width;
    s_film_h = height;
}

const uint16_t* grim_port_film_now(int* width, int* height) {
    *width  = s_film_w;
    *height = s_film_h;
    return s_film;
}

static const uint16_t* s_under_full;
static const uint16_t* s_under_half;
static unsigned        s_under_serial;

void grim_port_under(const uint16_t* full, const uint16_t* half, unsigned serial) {
    s_under_full   = full;
    s_under_half   = half;
    s_under_serial = serial;
}

const uint16_t* grim_port_under_now(const uint16_t** half, unsigned* serial) {
    *half   = s_under_half;
    *serial = s_under_serial;
    return s_under_full;
}

// The end of a film: its buffer goes back, and the log gets what it cost.
void grim_port_jpeg_close(void) {
    s_film = NULL;  // it pointed into the buffer that goes now
    free(s_jpeg_out);
    free(s_jpeg_other);
    s_jpeg_out   = NULL;
    s_jpeg_other = NULL;
    s_jpeg_room  = 0;
    if (s_jpeg_count != 0 || s_jpeg_failed != 0) {
        // No write to the card here: this can be ScummVM's timer task, with a stack of 8 KB.
        // The film has 15 pictures a second: fewer decoded in its time means pictures were left out.
        const uint32_t ms = (uint32_t)((s_jpeg_last - s_jpeg_first) / 1000);
        ESP_LOGI(TAG, "film: %u pictures in %u ms (%u.%u a second), %u us each, worst %u us, %u not decoded",
                 (unsigned)s_jpeg_count, (unsigned)ms, (unsigned)(ms ? (s_jpeg_count - 1) * 1000 / ms : 0),
                 (unsigned)(ms ? ((s_jpeg_count - 1) * 10000 / ms) % 10 : 0),
                 (unsigned)(s_jpeg_count ? s_jpeg_us / s_jpeg_count : 0), (unsigned)s_jpeg_worst, (unsigned)s_jpeg_failed);
    }
    s_jpeg_count = s_jpeg_us = s_jpeg_worst = s_jpeg_failed = 0;
}

// ---- leaving ------------------------------------------------------------------------------
static void leave_task(void* arg) {
    vTaskDelay(pdMS_TO_TICKS(4000));
    ESP_LOGW(TAG, "The engine did not end after Leave: leaving without it");
#ifndef SCUMMVM_RELEASE
    sdlog_stop();
#endif
    bsp_device_restart_to_launcher();
    vTaskDelete(NULL);
}

void grim_port_leave_soon(void) {
    static bool started;
    if (!started) {
        started = true;
        xTaskCreate(leave_task, "leave", 4096, NULL, 5, NULL);
    }
}
