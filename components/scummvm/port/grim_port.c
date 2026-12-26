// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// See grim_port.h.

#include "grim_port.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "sdlog.h"

static char const TAG[] = "grim";

void (*grim_port_loop_hook)(void);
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
