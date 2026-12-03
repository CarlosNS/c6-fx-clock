// The watch's own storage: a LittleFS file system in the flash partition "storage" (about 18 MB).
// It keeps the custom faces (Mis esferas), which used to live on the microSD: a card that has been
// talked to draws ~6 mA until it loses power (app_files.c), more than the whole watch asleep.
// Paths are from its root ("/esferas/3/face.json"). Every call blocks until done.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Room left unused: LittleFS needs free blocks to rewrite its own records (copy on write)
#define STORE_RESERVE (128 * 1024)

// Mounts it (formatting it the first time); false if it cannot be used
bool store_init(void);
bool store_ok(void);
// Total size and free bytes (free already less STORE_RESERVE); false if unusable
bool store_space(uint32_t *total, uint32_t *free_b);
// The whole file in PSRAM (one spare byte at the end; free() it), NULL if missing or over max bytes
void *store_read_file(const char *path, size_t max, size_t *len);
// Writes a whole file, its folders made if needed. The old one stays until the new one is complete
bool store_write_file(const char *path, const void *data, size_t len);
// Names in a folder (files and folders, no dot-names, cut to 15 bytes); returns how many
int store_list_names(const char *path, char names[][16], int max);
// The size of a file, or of the files in a folder (one level); 0 if missing
uint32_t store_size(const char *path);
// Deletes a folder and the files in it (one level)
bool store_remove_dir(const char *path);
// A file arriving in pieces (over Bluetooth): written to <path>.part, then put in place (keep) or
// dropped. One at a time
bool store_stream_begin(const char *path);
bool store_stream_write(const void *data, size_t len);
bool store_stream_end(bool keep);
