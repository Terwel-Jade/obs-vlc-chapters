/*
 * VLC Chapters for OBS: chapter model and sidecar parsers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * Plain C with no OBS or libVLC dependencies, so it can be unit tested on its own.
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum chapter_origin {
	CHAPTER_ORIGIN_EMBEDDED = 0,
	CHAPTER_ORIGIN_SIDECAR = 1,
	CHAPTER_ORIGIN_USER = 2,
};

struct chapter {
	char *title;
	int64_t start_ms;
	int64_t end_ms; /* -1 when unknown */
	enum chapter_origin origin;
};

struct chapter_list {
	struct chapter *items;
	size_t count;
	size_t capacity;
};

void chapter_list_init(struct chapter_list *list);
void chapter_list_free(struct chapter_list *list);
void chapter_list_clear(struct chapter_list *list);
void chapter_list_add(struct chapter_list *list, int64_t start_ms, int64_t end_ms, const char *title,
		      enum chapter_origin origin);
void chapter_list_copy(struct chapter_list *dst, const struct chapter_list *src);

/* Sorts by start time, removes chapters that start within 500 ms of a chapter with a higher-priority
 * origin (user > sidecar > embedded), and fills in end times. duration_ms may be -1 when unknown. */
void chapter_list_finalize(struct chapter_list *list, int64_t duration_ms);

/* Index of the chapter that contains time_ms, or -1 when time_ms is before the first chapter. */
int chapter_list_find(const struct chapter_list *list, int64_t time_ms);

/* Returns a newly allocated JSON array string; free() it. */
char *chapter_list_to_json(const struct chapter_list *list);

/* Parses "1:02:15", "02:15", "00:01:02.500", "75" (seconds) or "1:02:15,250". Returns -1 on failure. */
int64_t chapters_parse_timestamp(const char *text, const char **end);

/* Sidecar parsers. Each appends to list with CHAPTER_ORIGIN_SIDECAR and returns the number added. */
size_t chapters_parse_txt(const char *text, struct chapter_list *list);
size_t chapters_parse_cue(const char *text, struct chapter_list *list);
size_t chapters_parse_vtt(const char *text, struct chapter_list *list);
size_t chapters_parse_ffmetadata(const char *text, struct chapter_list *list);

/* Picks the parser from the file extension (.txt, .cue, .vtt, .ffmetadata, .ffmeta). */
size_t chapters_parse_sidecar(const char *path, const char *text, struct chapter_list *list);

/* Formats ms as "h:mm:ss" or "m:ss" into buf. */
void chapters_format_time(int64_t ms, char *buf, size_t size);

#ifdef __cplusplus
}
#endif
