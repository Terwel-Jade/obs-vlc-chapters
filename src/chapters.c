/*
 * VLC Chapters for OBS: chapter model and sidecar parsers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "chapters.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MERGE_WINDOW_MS 500

/* ------------------------------------------------------------------------- */
/* small string helpers                                                      */

static char *str_ndup(const char *s, size_t n)
{
	char *out = malloc(n + 1);
	if (!out)
		return NULL;
	memcpy(out, s, n);
	out[n] = 0;
	return out;
}

static bool starts_with_ci(const char *s, const char *prefix)
{
	while (*prefix) {
		if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix))
			return false;
		s++;
		prefix++;
	}
	return true;
}

static const char *skip_ws(const char *s)
{
	while (*s == ' ' || *s == '\t')
		s++;
	return s;
}

/* Calls fn for every line (without the line ending), trimmed of trailing whitespace. */
typedef void (*line_fn)(const char *line, size_t len, void *param);

static void for_each_line(const char *text, line_fn fn, void *param)
{
	if (!text)
		return;

	/* skip UTF-8 BOM */
	if ((unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF)
		text += 3;

	const char *p = text;
	while (*p) {
		const char *eol = p;
		while (*eol && *eol != '\n' && *eol != '\r')
			eol++;

		size_t len = (size_t)(eol - p);
		while (len && (p[len - 1] == ' ' || p[len - 1] == '\t'))
			len--;

		char *line = str_ndup(p, len);
		if (line) {
			fn(line, len, param);
			free(line);
		}

		if (*eol == '\r' && eol[1] == '\n')
			eol++;
		p = *eol ? eol + 1 : eol;
	}
}

/* ------------------------------------------------------------------------- */
/* list                                                                      */

void chapter_list_init(struct chapter_list *list)
{
	memset(list, 0, sizeof(*list));
}

void chapter_list_clear(struct chapter_list *list)
{
	for (size_t i = 0; i < list->count; i++)
		free(list->items[i].title);
	list->count = 0;
}

void chapter_list_free(struct chapter_list *list)
{
	chapter_list_clear(list);
	free(list->items);
	memset(list, 0, sizeof(*list));
}

void chapter_list_add(struct chapter_list *list, int64_t start_ms, int64_t end_ms, const char *title,
		      enum chapter_origin origin)
{
	if (start_ms < 0)
		return;

	if (list->count == list->capacity) {
		size_t cap = list->capacity ? list->capacity * 2 : 16;
		struct chapter *items = realloc(list->items, cap * sizeof(*items));
		if (!items)
			return;
		list->items = items;
		list->capacity = cap;
	}

	struct chapter *ch = &list->items[list->count++];
	ch->start_ms = start_ms;
	ch->end_ms = end_ms;
	ch->origin = origin;
	ch->title = str_ndup(title ? title : "", title ? strlen(title) : 0);
}

void chapter_list_copy(struct chapter_list *dst, const struct chapter_list *src)
{
	chapter_list_clear(dst);
	for (size_t i = 0; i < src->count; i++) {
		const struct chapter *ch = &src->items[i];
		chapter_list_add(dst, ch->start_ms, ch->end_ms, ch->title, ch->origin);
	}
}

static int compare_chapters(const void *a, const void *b)
{
	const struct chapter *ca = a;
	const struct chapter *cb = b;
	if (ca->start_ms != cb->start_ms)
		return ca->start_ms < cb->start_ms ? -1 : 1;
	/* higher priority origin first */
	return (int)cb->origin - (int)ca->origin;
}

void chapter_list_finalize(struct chapter_list *list, int64_t duration_ms)
{
	if (!list->count)
		return;

	qsort(list->items, list->count, sizeof(*list->items), compare_chapters);

	/* drop near-duplicates, keeping the higher priority origin */
	size_t out = 0;
	for (size_t i = 0; i < list->count; i++) {
		struct chapter *ch = &list->items[i];
		bool drop = false;

		if (out > 0) {
			struct chapter *prev = &list->items[out - 1];
			if (ch->start_ms - prev->start_ms < MERGE_WINDOW_MS && ch->origin != prev->origin) {
				if (ch->origin > prev->origin) {
					free(prev->title);
					*prev = *ch;
					ch->title = NULL;
				}
				drop = true;
			}
		}

		if (drop) {
			free(ch->title);
			continue;
		}

		if (out != i)
			list->items[out] = *ch;
		out++;
	}
	list->count = out;

	for (size_t i = 0; i < list->count; i++) {
		struct chapter *ch = &list->items[i];
		int64_t next = (i + 1 < list->count) ? list->items[i + 1].start_ms : duration_ms;
		if (next >= 0 && (ch->end_ms < 0 || ch->end_ms > next || i + 1 < list->count))
			ch->end_ms = next;
	}
}

int chapter_list_find(const struct chapter_list *list, int64_t time_ms)
{
	int found = -1;
	for (size_t i = 0; i < list->count; i++) {
		if (list->items[i].start_ms <= time_ms)
			found = (int)i;
		else
			break;
	}
	return found;
}

/* ------------------------------------------------------------------------- */
/* JSON                                                                      */

struct sbuf {
	char *data;
	size_t len;
	size_t cap;
};

static void sbuf_append(struct sbuf *b, const char *s, size_t n)
{
	if (b->len + n + 1 > b->cap) {
		size_t cap = b->cap ? b->cap : 256;
		while (b->len + n + 1 > cap)
			cap *= 2;
		char *data = realloc(b->data, cap);
		if (!data)
			return;
		b->data = data;
		b->cap = cap;
	}
	memcpy(b->data + b->len, s, n);
	b->len += n;
	b->data[b->len] = 0;
}

static void sbuf_puts(struct sbuf *b, const char *s)
{
	sbuf_append(b, s, strlen(s));
}

static void sbuf_json_string(struct sbuf *b, const char *s)
{
	sbuf_puts(b, "\"");
	for (; s && *s; s++) {
		unsigned char c = (unsigned char)*s;
		char esc[8];
		switch (c) {
		case '"':
			sbuf_puts(b, "\\\"");
			break;
		case '\\':
			sbuf_puts(b, "\\\\");
			break;
		case '\n':
			sbuf_puts(b, "\\n");
			break;
		case '\r':
			sbuf_puts(b, "\\r");
			break;
		case '\t':
			sbuf_puts(b, "\\t");
			break;
		default:
			if (c < 0x20) {
				snprintf(esc, sizeof(esc), "\\u%04x", c);
				sbuf_puts(b, esc);
			} else {
				sbuf_append(b, (const char *)&c, 1);
			}
		}
	}
	sbuf_puts(b, "\"");
}

static const char *origin_name(enum chapter_origin origin)
{
	switch (origin) {
	case CHAPTER_ORIGIN_SIDECAR:
		return "sidecar";
	case CHAPTER_ORIGIN_USER:
		return "user";
	default:
		return "embedded";
	}
}

char *chapter_list_to_json(const struct chapter_list *list)
{
	struct sbuf b = {0};
	char num[64];

	sbuf_puts(&b, "[");
	for (size_t i = 0; i < list->count; i++) {
		const struct chapter *ch = &list->items[i];
		if (i)
			sbuf_puts(&b, ",");
		sbuf_puts(&b, "{\"index\":");
		snprintf(num, sizeof(num), "%zu", i);
		sbuf_puts(&b, num);
		sbuf_puts(&b, ",\"title\":");
		sbuf_json_string(&b, ch->title);
		snprintf(num, sizeof(num), ",\"start_ms\":%lld,\"end_ms\":%lld,\"origin\":", (long long)ch->start_ms,
			 (long long)ch->end_ms);
		sbuf_puts(&b, num);
		sbuf_json_string(&b, origin_name(ch->origin));
		sbuf_puts(&b, "}");
	}
	sbuf_puts(&b, "]");
	return b.data;
}

/* ------------------------------------------------------------------------- */
/* timestamps                                                                */

int64_t chapters_parse_timestamp(const char *text, const char **end)
{
	const char *p = text;
	int64_t parts[3] = {0, 0, 0};
	int count = 0;

	if (!p || !isdigit((unsigned char)*p))
		return -1;

	while (count < 3) {
		if (!isdigit((unsigned char)*p))
			return -1;
		int64_t v = 0;
		int digits = 0;
		while (isdigit((unsigned char)*p) && digits < 9) {
			v = v * 10 + (*p - '0');
			p++;
			digits++;
		}
		parts[count++] = v;
		if (*p == ':' && isdigit((unsigned char)p[1]))
			p++;
		else
			break;
	}

	int64_t ms_frac = 0;
	if ((*p == '.' || *p == ',') && isdigit((unsigned char)p[1])) {
		p++;
		int digits = 0;
		while (isdigit((unsigned char)*p)) {
			if (digits < 3) {
				ms_frac = ms_frac * 10 + (*p - '0');
				digits++;
			}
			p++;
		}
		while (digits++ < 3)
			ms_frac *= 10;
	}

	int64_t seconds;
	if (count == 3) {
		if (parts[1] > 59 || parts[2] > 59)
			return -1;
		seconds = parts[0] * 3600 + parts[1] * 60 + parts[2];
	} else if (count == 2) {
		if (parts[1] > 59)
			return -1;
		seconds = parts[0] * 60 + parts[1];
	} else {
		seconds = parts[0];
	}

	if (end)
		*end = p;
	return seconds * 1000 + ms_frac;
}

void chapters_format_time(int64_t ms, char *buf, size_t size)
{
	if (ms < 0)
		ms = 0;
	int64_t s = ms / 1000;
	int64_t h = s / 3600;
	int64_t m = (s / 60) % 60;
	s %= 60;
	if (h > 0)
		snprintf(buf, size, "%lld:%02lld:%02lld", (long long)h, (long long)m, (long long)s);
	else
		snprintf(buf, size, "%lld:%02lld", (long long)m, (long long)s);
}

/* ------------------------------------------------------------------------- */
/* .chapters.txt: "00:00 Intro", "[1:02:15] Q&A", "00:05 - Part one", "Intro 00:00" */

struct txt_state {
	struct chapter_list *list;
	size_t added;
};

static void txt_line(const char *line, size_t len, void *param)
{
	struct txt_state *st = param;
	const char *p = skip_ws(line);
	const char *after = NULL;
	int64_t ms;
	bool bracket = false;

	if (!*p || *p == '#' || *p == ';')
		return;

	if (*p == '[' || *p == '(') {
		bracket = true;
		p++;
	}

	ms = chapters_parse_timestamp(p, &after);
	if (ms >= 0) {
		const char *t = after;
		if (bracket && (*t == ']' || *t == ')'))
			t++;
		t = skip_ws(t);
		while (*t == '-' || *t == '|' || *t == ':' || (unsigned char)*t == 0xE2) {
			/* also skips the UTF-8 en/em dash lead byte and its two continuation bytes */
			if ((unsigned char)*t == 0xE2 && t[1] && t[2])
				t += 3;
			else
				t++;
			t = skip_ws(t);
		}
		chapter_list_add(st->list, ms, -1, t, CHAPTER_ORIGIN_SIDECAR);
		st->added++;
		return;
	}

	/* title first, timestamp last: "Intro 00:00" */
	const char *last_space = NULL;
	for (const char *q = line; q < line + len; q++) {
		if (*q == ' ' || *q == '\t')
			last_space = q;
	}
	if (last_space) {
		ms = chapters_parse_timestamp(last_space + 1, &after);
		if (ms >= 0 && *after == 0) {
			size_t tlen = (size_t)(last_space - p);
			while (tlen && (p[tlen - 1] == ' ' || p[tlen - 1] == '-' || p[tlen - 1] == '\t'))
				tlen--;
			char *title = str_ndup(p, tlen);
			chapter_list_add(st->list, ms, -1, title, CHAPTER_ORIGIN_SIDECAR);
			free(title);
			st->added++;
		}
	}
}

size_t chapters_parse_txt(const char *text, struct chapter_list *list)
{
	struct txt_state st = {list, 0};
	for_each_line(text, txt_line, &st);
	return st.added;
}

/* ------------------------------------------------------------------------- */
/* .cue: TRACK nn / TITLE "..." / INDEX 01 mm:ss:ff (75 frames per second)  */

struct cue_state {
	struct chapter_list *list;
	size_t added;
	bool in_track;
	char *title;
	int track;
	int64_t start_ms;
};

static void cue_flush(struct cue_state *st)
{
	if (st->in_track && st->start_ms >= 0) {
		char fallback[32];
		const char *title = st->title;
		if (!title || !*title) {
			snprintf(fallback, sizeof(fallback), "Track %d", st->track);
			title = fallback;
		}
		chapter_list_add(st->list, st->start_ms, -1, title, CHAPTER_ORIGIN_SIDECAR);
		st->added++;
	}
	free(st->title);
	st->title = NULL;
	st->start_ms = -1;
}

static char *cue_value(const char *p)
{
	p = skip_ws(p);
	if (*p == '"') {
		p++;
		const char *q = strchr(p, '"');
		return str_ndup(p, q ? (size_t)(q - p) : strlen(p));
	}
	return str_ndup(p, strlen(p));
}

static void cue_line(const char *line, size_t len, void *param)
{
	struct cue_state *st = param;
	const char *p = skip_ws(line);
	(void)len;

	if (starts_with_ci(p, "TRACK ")) {
		cue_flush(st);
		st->in_track = true;
		st->track = atoi(skip_ws(p + 6));
	} else if (st->in_track && starts_with_ci(p, "TITLE ")) {
		free(st->title);
		st->title = cue_value(p + 6);
	} else if (st->in_track && starts_with_ci(p, "INDEX ")) {
		p = skip_ws(p + 6);
		int idx = atoi(p);
		while (isdigit((unsigned char)*p))
			p++;
		p = skip_ws(p);
		int mm = 0, ss = 0, ff = 0;
		if (idx == 1 && sscanf(p, "%d:%d:%d", &mm, &ss, &ff) == 3)
			st->start_ms = ((int64_t)mm * 60 + ss) * 1000 + (int64_t)ff * 1000 / 75;
	}
}

size_t chapters_parse_cue(const char *text, struct chapter_list *list)
{
	struct cue_state st = {list, 0, false, NULL, 0, -1};
	for_each_line(text, cue_line, &st);
	cue_flush(&st);
	return st.added;
}

/* ------------------------------------------------------------------------- */
/* WebVTT chapters: "00:00:00.000 --> 00:05:00.000" then the title line      */

struct vtt_state {
	struct chapter_list *list;
	size_t added;
	int64_t start_ms;
	int64_t end_ms;
	bool want_title;
};

static void vtt_line(const char *line, size_t len, void *param)
{
	struct vtt_state *st = param;
	const char *p = skip_ws(line);
	const char *arrow = strstr(p, "-->");
	(void)len;

	if (arrow) {
		int64_t start = chapters_parse_timestamp(p, NULL);
		int64_t end = chapters_parse_timestamp(skip_ws(arrow + 3), NULL);
		if (start >= 0) {
			st->start_ms = start;
			st->end_ms = end;
			st->want_title = true;
		}
		return;
	}

	if (st->want_title && *p) {
		chapter_list_add(st->list, st->start_ms, st->end_ms, p, CHAPTER_ORIGIN_SIDECAR);
		st->added++;
		st->want_title = false;
	}
}

size_t chapters_parse_vtt(const char *text, struct chapter_list *list)
{
	struct vtt_state st = {list, 0, -1, -1, false};
	for_each_line(text, vtt_line, &st);
	return st.added;
}

/* ------------------------------------------------------------------------- */
/* FFmetadata: [CHAPTER] TIMEBASE=1/1000 START=0 END=1000 title=Intro       */

struct ffmeta_state {
	struct chapter_list *list;
	size_t added;
	bool in_chapter;
	int64_t tb_num, tb_den;
	int64_t start, end;
	char *title;
};

static int64_t ffmeta_to_ms(struct ffmeta_state *st, int64_t v)
{
	if (st->tb_den <= 0 || st->tb_num <= 0)
		return v;
	return v * 1000 * st->tb_num / st->tb_den;
}

static void ffmeta_flush(struct ffmeta_state *st)
{
	if (st->in_chapter && st->start >= 0) {
		char fallback[32];
		const char *title = st->title;
		if (!title || !*title) {
			snprintf(fallback, sizeof(fallback), "Chapter %zu", st->list->count + 1);
			title = fallback;
		}
		int64_t end = st->end >= 0 ? ffmeta_to_ms(st, st->end) : -1;
		chapter_list_add(st->list, ffmeta_to_ms(st, st->start), end, title, CHAPTER_ORIGIN_SIDECAR);
		st->added++;
	}
	free(st->title);
	st->title = NULL;
	st->in_chapter = false;
	st->tb_num = 1;
	st->tb_den = 1000;
	st->start = -1;
	st->end = -1;
}

static void ffmeta_line(const char *line, size_t len, void *param)
{
	struct ffmeta_state *st = param;
	const char *p = skip_ws(line);
	(void)len;

	if (*p == '[') {
		ffmeta_flush(st);
		st->in_chapter = starts_with_ci(p, "[CHAPTER]");
		return;
	}
	if (!st->in_chapter || *p == ';' || *p == '#')
		return;

	if (starts_with_ci(p, "TIMEBASE=")) {
		long long num = 1, den = 1000;
		if (sscanf(p + 9, "%lld/%lld", &num, &den) == 2) {
			st->tb_num = num;
			st->tb_den = den;
		}
	} else if (starts_with_ci(p, "START=")) {
		st->start = strtoll(p + 6, NULL, 10);
	} else if (starts_with_ci(p, "END=")) {
		st->end = strtoll(p + 4, NULL, 10);
	} else if (starts_with_ci(p, "title=")) {
		free(st->title);
		st->title = str_ndup(p + 6, strlen(p + 6));
	}
}

size_t chapters_parse_ffmetadata(const char *text, struct chapter_list *list)
{
	struct ffmeta_state st = {list, 0, false, 1, 1000, -1, -1, NULL};
	for_each_line(text, ffmeta_line, &st);
	ffmeta_flush(&st);
	return st.added;
}

/* ------------------------------------------------------------------------- */

static bool ends_with_ci(const char *s, const char *suffix)
{
	size_t sl = strlen(s), xl = strlen(suffix);
	return sl >= xl && starts_with_ci(s + sl - xl, suffix);
}

size_t chapters_parse_sidecar(const char *path, const char *text, struct chapter_list *list)
{
	if (!path || !text)
		return 0;
	if (ends_with_ci(path, ".cue"))
		return chapters_parse_cue(text, list);
	if (ends_with_ci(path, ".vtt"))
		return chapters_parse_vtt(text, list);
	if (ends_with_ci(path, ".ffmetadata") || ends_with_ci(path, ".ffmeta"))
		return chapters_parse_ffmetadata(text, list);
	return chapters_parse_txt(text, list);
}
