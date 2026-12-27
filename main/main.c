// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Grim Fandango for Tanmatsu: brings up the badge and the SD card, then
// starts ScummVM (components/scummvm) with the game in /grim on the card.
//
// Built from tanmatsu-scummvm (main/main.c).

#include <dirent.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "grim_port.h"
#include "bsp/storage.h"
#include "crashlog.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "pax_fonts.h"
#include "pax_gfx.h"
#include "pax_text.h"
#include "scummvm_tanmatsu.h"
#include "sdlog.h"

static char const TAG[] = "main";

// Makes a picture as large as the panel, turned the way the panel is, with
// the title on it. Only used before ScummVM owns the display.
static bool screen_begin(pax_buf_t* fb, size_t* h_res, size_t* v_res) {
    bsp_display_color_format_t format = 0;
    bsp_display_endianness_t   endian = 0;
    if (bsp_display_get_parameters(h_res, v_res, &format, &endian) != ESP_OK) {
        return false;
    }
    pax_buf_init(fb, NULL, *h_res, *v_res, PAX_BUF_16_565RGB);
    pax_buf_reversed(fb, endian == BSP_DISPLAY_ENDIAN_BIG);
    switch (bsp_display_get_default_rotation()) {
        case BSP_DISPLAY_ROTATION_90:
            pax_buf_set_orientation(fb, PAX_O_ROT_CCW);
            break;
        case BSP_DISPLAY_ROTATION_180:
            pax_buf_set_orientation(fb, PAX_O_ROT_HALF);
            break;
        case BSP_DISPLAY_ROTATION_270:
            pax_buf_set_orientation(fb, PAX_O_ROT_CW);
            break;
        default:
            break;
    }
    pax_background(fb, 0xFF000000);
    pax_draw_text(fb, 0xFF40C0FF, pax_font_sky_mono, 24, 48, 40, "Grim Fandango");
    return true;
}

// Puts the picture on the panel. It stays up until ScummVM draws.
static void screen_end(pax_buf_t* fb, size_t h_res, size_t v_res, const char* footer) {
    pax_draw_text(fb, 0xFFA0A0A0, pax_font_sky_mono, 16, 48, pax_buf_get_height(fb) - 56, footer);
    bsp_display_blit(0, 0, h_res, v_res, pax_buf_get_pixels(fb));
    // The panel driver copies the picture after the call: wait for that
    // before the picture goes away.
    bsp_display_wait(UINT32_MAX);
    pax_buf_destroy(fb);
}

static void show_screen(const char* message, const char* footer) {
    pax_buf_t fb    = {0};
    size_t    h_res = 0, v_res = 0;
    if (screen_begin(&fb, &h_res, &v_res)) {
        pax_draw_text(&fb, 0xFFFFFFFF, pax_font_sky_mono, 16, 48, 80, message);
        screen_end(&fb, h_res, v_res, footer);
    }
}

// Shows a message on the panel until a key is pressed, then returns to the
// launcher.
static bool file_exists(const char* path);

static void fatal_message(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    // A card with the pack for a first test play holds the start of the
    // game only. A player who walks past it gets the engine's "could not
    // find" error: say what it means.
    static char past_pack[400];
    if (getenv("GRIM_TEST") == NULL && file_exists(SCUMMVM_DIR "/GRIMTEST.BIN") &&
        (strstr(message, "ould not find") != NULL || strstr(message, "ot found") != NULL ||
         strstr(message, "an't find") != NULL || strstr(message, "annot open") != NULL)) {
        snprintf(past_pack, sizeof(past_pack),
                 "This is as far as the test pack goes.\n\nThe card holds the start of the game only,\n"
                 "and the game asked for more:\n%.160s\n\nYour save game (F2) is kept.",
                 message);
        message = past_pack;
    }
    show_screen(message, "Press any key to return to the launcher");
    if (getenv("GRIM_TEST") != NULL) {
        // A timed run: nobody is there to press a key.
#ifndef SCUMMVM_RELEASE
        sdlog_stop();
#endif
        bsp_device_restart_to_launcher();
    }

    QueueHandle_t queue = NULL;
    if (bsp_input_get_queue(&queue) == ESP_OK) {
        bsp_input_event_t event;
        // A key that was down a moment ago is released about now: that is
        // not an answer. Nor is a USB mouse, whose buttons come as
        // navigation keys. Every key sends a scancode when it goes down.
        vTaskDelay(pdMS_TO_TICKS(500));
        xQueueReset(queue);
        while (xQueueReceive(queue, &event, portMAX_DELAY) == pdTRUE) {
            if (event.type == INPUT_EVENT_TYPE_KEYBOARD) {
                break;
            }
            if (event.type == INPUT_EVENT_TYPE_SCANCODE &&
                (event.args_scancode.scancode & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0) {
                break;
            }
        }
    }
#ifndef SCUMMVM_RELEASE
    sdlog_stop();
#endif
    bsp_device_restart_to_launcher();
}

#define SCUMMVM_SD_MAX_FILES 24

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        // Some engines keep all their data files open: Teen Agent has 12.
        err = bsp_storage_mount_advanced(BSP_STORAGE_TYPE_SDCARD, SCUMMVM_SD_MOUNT, SCUMMVM_SD_MAX_FILES, false);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

// The switches of patches/classic-path.patch, which reads them with getenv():
// half resolution and the memory cuts of SCOUT.md, rounds 2 and 3.
static void set_engine_switches(void) {
    static const char* const on[] = {
        "GRIM_NEAREST", "GRIM_LEAN", "GRIM_ONELANG", "GRIM_FREEMOVIE", "GRIM_FLUSH", "GRIM_NOCACHE", "GRIM_ONEBM",
        "GRIM_KEYPACK", "GRIM_TEX8",   "GRIM_DCPACK",  "GRIM_SUBTAB",    "GRIM_SAVESTREAM", "GRIM_LABMEM",
    };
    for (size_t i = 0; i < sizeof(on) / sizeof(on[0]); i++) {
        setenv(on[i], "1", 1);
    }
    setenv("GRIM_DIV", "2", 1);
    // Memory for the draw calls of one frame, in KB, twice (this frame and the last).
    // 1024 since the sets bi and nq (the Blue Casket and its neighbour) were found to need 753
    // and 817 KB on the PC, and stopped the game with 640.
    setenv("GRIM_DCMEM", "1024", 1);
}

static bool file_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static void log_memory(const char* when) {
    ESP_LOGI(TAG, "memory %s: psram free %u largest %u, internal free %u largest %u", when,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
}

void app_main(void) {
#ifndef SCUMMVM_RELEASE
    const bool crashed = crashlog_pending();
#endif
    esp_err_t res = nvs_flash_init();
    if (res == ESP_ERR_NVS_NO_FREE_PAGES || res == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize BSP: %s", esp_err_to_name(res));
        return;
    }

    // The C6 radio shares the SD card's SDMMC controller: with it on, SD
    // reads hang for up to a minute. ScummVM has no use for it.
    bsp_radio_state_t radio = BSP_POWER_RADIO_STATE_OFF;
    bsp_power_get_radio_state(&radio);
    if (radio != BSP_POWER_RADIO_STATE_OFF) {
        ESP_LOGI(TAG, "Radio was on (state %d): switching it off", (int)radio);
        bsp_power_set_radio_state(BSP_POWER_RADIO_STATE_OFF);
    }

    if (mount_sd_card() != ESP_OK) {
        fatal_message("No SD card found.\n\nGrim Fandango needs its game data\nin " SCUMMVM_FOLDER
                      " on the SD card.");
        return;
    }

    // The app repository may have put the app, and its engines, in internal
    // flash: /int/apps/<slug>/engines. Without it, the engines come from the
    // SD card.
    esp_err_t int_res = bsp_storage_mount(BSP_STORAGE_TYPE_INTERNAL, "/int");

    mkdir(SCUMMVM_DIR, 0777);
#ifndef SCUMMVM_RELEASE
    // The P4 has no serial console on the Tanmatsu: keep the log on the card.
    sdlog_start(SCUMMVM_DIR "/log.txt", SCUMMVM_DIR "/log.old.txt");
    // ScummVM's own messages, on stdout and stderr. With picolibc, stderr
    // is a plain global pointer that shares one static stream with stdout,
    // and freopen() on that does not take: point them at a new stream
    // instead. sdlog keeps the console it saw at the start. A run that only
    // reports a crash keeps the crashed run's file.
    FILE* engine_log = crashed ? NULL : fopen(SCUMMVM_DIR "/stdout.txt", "w");
    if (engine_log != NULL) {
        setvbuf(engine_log, NULL, _IOLBF, 512);
        stderr = engine_log;
        stdout = engine_log;
    }
    ESP_LOGI(TAG, "Grim Fandango for Tanmatsu starting");
    // A crash early in start-up must not take its own report with it: write
    // the previous one now, and get it onto the card.
    crashlog_report();
    crashlog_report_stall();
    sdlog_flush();
    if (crashed) {
        // This run only reports the crash of the previous one (crashlog.c).
        sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }
#endif

    show_screen("Starting...\n\n"
                "Arrows      walk (Shift: run)\n"
                "Enter       use, talk          E  look\n"
                "P           pick up, put away  I  inventory\n"
                "Esc         skip a film        .  skip a line\n\n"
                "F2          save               F3 load that save\n"
                "Power button  leave: it asks, press it again",
                "The game has no menu here: F2, F3 and the power button are the port's own");
    grim_port_jpeg_open();
    if (int_res != ESP_OK) {
        ESP_LOGW(TAG, "No internal storage at /int: %s", esp_err_to_name(int_res));
    }
    // GRIMTEST.BIN: the test pack of tools/testpack.py instead of the whole game.
    if (!file_exists(SCUMMVM_DIR "/VOX0001.LAB") && !file_exists(SCUMMVM_DIR "/GRIMTEST.BIN")) {
        fatal_message("Game data not found.\n\nCopy the files of Grim Fandango Remastered\n(DATA*.LAB VOX*.LAB YEAR*MUS.LAB "
                      "MOVIE*.LAB\ngrim.en.tab FontsHD) to " SCUMMVM_FOLDER " on the SD card.");
        return;
    }
    // The engine asks for ScummVM's grim-patch.lab in the game folder. It is
    // not part of the game, so the app brings it.
    if (!file_exists(SCUMMVM_DIR "/grim-patch.lab")) {
        extern const uint8_t patch_start[] asm("_binary_grim_patch_lab_start");
        extern const uint8_t patch_end[] asm("_binary_grim_patch_lab_end");
        FILE*                out = fopen(SCUMMVM_DIR "/grim-patch.lab", "wb");
        if (out != NULL) {
            fwrite(patch_start, 1, (size_t)(patch_end - patch_start), out);
            fclose(out);
            ESP_LOGI(TAG, "Wrote grim-patch.lab to the game folder");
        }
    }
    set_engine_switches();
#ifndef SCUMMVM_RELEASE
    // A timed run with nobody at the badge: components/scummvm/port/grim_test.cpp.
    // timed.txt that starts with '1' arms one run: the app writes '0' back,
    // so the next start is the game for a player (badgelink has no delete).
    {
        FILE* armed = fopen(SCUMMVM_DIR "/timed.txt", "r+");
        if (armed != NULL) {
            if (fgetc(armed) == '1') {
                ESP_LOGI(TAG, "timed.txt on the card says 1: timed run");
                setenv("GRIM_TEST", "1", 1);
                rewind(armed);
                fputc('0', armed);
            }
            fclose(armed);
        }
    }
#endif
    log_memory("before ScummVM");
    ESP_LOGI(TAG, "Starting ScummVM");
#ifndef SCUMMVM_RELEASE
    sdlog_flush();
#endif

    static const char* argv_game[] = {
        "scummvm", "--path=" SCUMMVM_DIR, "--renderer=software", "--joystick=-1", "grim:grim", NULL,
    };
    scummvm_tanmatsu_start(5, argv_game, fatal_message);
}
