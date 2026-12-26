// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: BSD-2-Clause
//
// From tanmatsu-lara (main/fastread.c, 4c9d616).
//
// Faster big reads from the SD card. The SD controller can only DMA into
// buffers aligned to the cache line (128 bytes); for any other buffer the
// driver reads through a 2 KB bounce buffer, four sectors per command, at
// about 2.8 MB/s. Plugins, videos and big game files are read in big blocks,
// so fread is wrapped (-Wl,--wrap=fread, in components/scummvm/CMakeLists.txt):
// a read of 16 KB or more goes past stdio into an aligned buffer of our own,
// placed so that the whole sectors FatFS transfers straight into it land
// aligned, and is copied from there. The approach comes from the Red Alert port for the
// Tanmatsu.

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define BIG_READ     (16 * 1024)
#define BOUNCE_SIZE  (128 * 1024)
#define BOUNCE_ALIGN 128

size_t __real_fread(void* ptr, size_t size, size_t count, FILE* stream);

static const char        TAG[]  = "fastread";
static uint8_t*          bounce = NULL;
static SemaphoreHandle_t lock   = NULL;

// Returns SIZE_MAX when the read did not start: then stdio does it.
static size_t big_read(void* ptr, size_t want, FILE* stream) {
    long pos = ftell(stream);
    int  fd  = fileno(stream);
    if (pos < 0 || fd < 0) {
        return SIZE_MAX;
    }
    if (lseek(fd, pos, SEEK_SET) != pos) {
        ESP_LOGW(TAG, "seek to %ld for %u bytes failed (errno %d), using stdio", pos, (unsigned)want, errno);
        return SIZE_MAX;
    }
    size_t done = 0;
    while (done < want) {
        // FatFS reads up to the next sector boundary through its own cache,
        // and the whole sectors after that straight into the buffer. Sectors
        // are a multiple of 128 bytes, so starting the buffer at the file
        // position modulo 128 puts those sectors on an aligned address.
        size_t  shift = (size_t)(pos + done) % BOUNCE_ALIGN;
        size_t  n     = want - done < BOUNCE_SIZE - shift ? want - done : BOUNCE_SIZE - shift;
        ssize_t got   = read(fd, bounce + shift, n);
        if (got < 0) {
            // Let stdio try the rest, and leave a trace of what failed
            ESP_LOGW(TAG, "read of %u bytes at %ld failed (errno %d), using stdio", (unsigned)n, pos + (long)done,
                     errno);
            fseek(stream, pos + (long)done, SEEK_SET);
            return done + __real_fread((uint8_t*)ptr + done, 1, want - done, stream);
        }
        if (got == 0) {
            break;
        }
        memcpy((uint8_t*)ptr + done, bounce + shift, got);
        done += got;
        if ((size_t)got < n) {
            break;
        }
    }
    // Put stdio where the file now is
    fseek(stream, pos + (long)done, SEEK_SET);
    return done;
}

size_t __wrap_fread(void* ptr, size_t size, size_t count, FILE* stream) {
    if (size == 0 || size * count < BIG_READ) {
        return __real_fread(ptr, size, count, stream);
    }
    if (lock == NULL) {
        // The first big read is a plugin's, while ScummVM waits for it.
        lock   = xSemaphoreCreateMutex();
        bounce = heap_caps_aligned_alloc(BOUNCE_ALIGN, BOUNCE_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
    }
    size_t res = SIZE_MAX;
    if (lock != NULL && bounce != NULL && xSemaphoreTake(lock, portMAX_DELAY) == pdTRUE) {
        res = big_read(ptr, size * count, stream);
        xSemaphoreGive(lock);
    }
    if (res == SIZE_MAX) {
        return __real_fread(ptr, size, count, stream);
    }
    return res / size;
}

// ---- big writes ---------------------------------------------------------------------------
// The same for fwrite (-Wl,--wrap=fwrite): a save game of 3.7 MB went to the
// card at 0.4 to 0.6 MB/s through stdio from the engine's own buffer (7 to
// 10 s). A write of 16 KB or more is copied to the aligned buffer and
// written with write().
size_t __real_fwrite(const void* ptr, size_t size, size_t count, FILE* stream);

static size_t big_write(const void* ptr, size_t want, FILE* stream) {
    if (fflush(stream) != 0) {
        return SIZE_MAX;
    }
    long pos = ftell(stream);
    int  fd  = fileno(stream);
    if (pos < 0 || fd < 0 || lseek(fd, pos, SEEK_SET) != pos) {
        return SIZE_MAX;
    }
    size_t done = 0;
    while (done < want) {
        // As for reading: whole sectors leave from an aligned address.
        size_t shift = (size_t)(pos + done) % BOUNCE_ALIGN;
        size_t n     = want - done < BOUNCE_SIZE - shift ? want - done : BOUNCE_SIZE - shift;
        memcpy(bounce + shift, (const uint8_t*)ptr + done, n);
        ssize_t put = write(fd, bounce + shift, n);
        if (put <= 0) {
            ESP_LOGW(TAG, "write of %u bytes at %ld failed (errno %d)", (unsigned)n, pos + (long)done, errno);
            break;
        }
        done += put;
    }
    // Put stdio where the file now is
    fseek(stream, pos + (long)done, SEEK_SET);
    return done;
}

size_t __wrap_fwrite(const void* ptr, size_t size, size_t count, FILE* stream) {
    if (size == 0 || size * count < BIG_READ || stream == stdout || stream == stderr) {
        return __real_fwrite(ptr, size, count, stream);
    }
    if (lock == NULL) {
        lock   = xSemaphoreCreateMutex();
        bounce = heap_caps_aligned_alloc(BOUNCE_ALIGN, BOUNCE_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
    }
    size_t res = SIZE_MAX;
    if (lock != NULL && bounce != NULL && xSemaphoreTake(lock, portMAX_DELAY) == pdTRUE) {
        res = big_write(ptr, size * count, stream);
        xSemaphoreGive(lock);
    }
    if (res == SIZE_MAX) {
        return __real_fwrite(ptr, size, count, stream);
    }
    return res / size;
}
