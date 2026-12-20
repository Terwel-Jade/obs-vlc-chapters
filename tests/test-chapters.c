/* Unit tests for src/chapters.c. Build: cmake -DENABLE_TESTS=ON, or
 * cc -I../src test-chapters.c ../src/chapters.c -o test-chapters */
#include "chapters.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                              \
	do {                                                                     \
		if (!(cond)) {                                                   \
			fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                              \
		}                                                                \
	} while (0)

#define CHECK_CH(list, i, ms, ttl)                                         \
	do {                                                               \
		CHECK((list).count > (size_t)(i));                         \
		if ((list).count > (size_t)(i)) {                          \
			CHECK((list).items[i].start_ms == (ms));           \
			CHECK(strcmp((list).items[i].title, (ttl)) == 0);  \
		}                                                          \
	} while (0)

static void test_timestamps(void)
{
	CHECK(chapters_parse_timestamp("0:00", NULL) == 0);
	CHECK(chapters_parse_timestamp("02:15", NULL) == 135000);
	CHECK(chapters_parse_timestamp("1:02:15", NULL) == 3735000);
	CHECK(chapters_parse_timestamp("00:01:02.5", NULL) == 62500);
	CHECK(chapters_parse_timestamp("00:01:02,250", NULL) == 62250);
	CHECK(chapters_parse_timestamp("75", NULL) == 75000);
	CHECK(chapters_parse_timestamp("1:75", NULL) == -1);
	CHECK(chapters_parse_timestamp("abc", NULL) == -1);

	char buf[32];
	chapters_format_time(3735000, buf, sizeof(buf));
	CHECK(strcmp(buf, "1:02:15") == 0);
	chapters_format_time(65000, buf, sizeof(buf));
	CHECK(strcmp(buf, "1:05") == 0);
}

static void test_txt(void)
{
	struct chapter_list l;
	chapter_list_init(&l);
	const char *txt = "\xEF\xBB\xBF"
			  "00:00 Intro\r\n"
			  "# comment\n"
			  "[02:30] Worship\n"
			  "15:00 - Sermon: Part one\n"
			  "1:02:15 \xE2\x80\x93 Q&A\n"
			  "\n"
			  "Closing prayer 1:10:00\n";
	CHECK(chapters_parse_txt(txt, &l) == 5);
	chapter_list_finalize(&l, 4500000);
	CHECK_CH(l, 0, 0, "Intro");
	CHECK_CH(l, 1, 150000, "Worship");
	CHECK_CH(l, 2, 900000, "Sermon: Part one");
	CHECK_CH(l, 3, 3735000, "Q&A");
	CHECK_CH(l, 4, 4200000, "Closing prayer");
	CHECK(l.items[0].end_ms == 150000);
	CHECK(l.items[4].end_ms == 4500000);
	CHECK(chapter_list_find(&l, 149999) == 0);
	CHECK(chapter_list_find(&l, 150000) == 1);
	CHECK(chapter_list_find(&l, 5000000) == 4);
	chapter_list_free(&l);
}

static void test_cue(void)
{
	struct chapter_list l;
	chapter_list_init(&l);
	const char *cue = "TITLE \"Album\"\n"
			  "FILE \"mix.mp3\" MP3\n"
			  "  TRACK 01 AUDIO\n"
			  "    TITLE \"Opening\"\n"
			  "    INDEX 01 00:00:00\n"
			  "  TRACK 02 AUDIO\n"
			  "    TITLE \"Second song\"\n"
			  "    INDEX 00 03:58:00\n"
			  "    INDEX 01 04:00:37\n"
			  "  TRACK 03 AUDIO\n"
			  "    INDEX 01 08:10:00\n";
	CHECK(chapters_parse_cue(cue, &l) == 3);
	CHECK_CH(l, 0, 0, "Opening");
	CHECK_CH(l, 1, 240000 + 37 * 1000 / 75, "Second song");
	CHECK_CH(l, 2, 490000, "Track 3");
	chapter_list_free(&l);
}

static void test_vtt(void)
{
	struct chapter_list l;
	chapter_list_init(&l);
	const char *vtt = "WEBVTT\n\n"
			  "1\n00:00:00.000 --> 00:01:00.000\nWelcome\n\n"
			  "chapter-2\n00:01:00.000 --> 00:10:30.500\nMain talk\n";
	CHECK(chapters_parse_vtt(vtt, &l) == 2);
	CHECK_CH(l, 0, 0, "Welcome");
	CHECK_CH(l, 1, 60000, "Main talk");
	CHECK(l.items[1].end_ms == 630500);
	chapter_list_free(&l);
}

static void test_ffmetadata(void)
{
	struct chapter_list l;
	chapter_list_init(&l);
	const char *ff = ";FFMETADATA1\ntitle=Whole file\n\n"
			 "[CHAPTER]\nTIMEBASE=1/1000\nSTART=0\nEND=60000\ntitle=Intro\n\n"
			 "[CHAPTER]\nTIMEBASE=1/90000\nSTART=5400000\nEND=10800000\ntitle=Next\n"
			 "[STREAM]\ntitle=ignored\n";
	CHECK(chapters_parse_ffmetadata(ff, &l) == 2);
	CHECK_CH(l, 0, 0, "Intro");
	CHECK_CH(l, 1, 60000, "Next");
	CHECK(l.items[1].end_ms == 120000);
	chapter_list_free(&l);
}

static void test_merge_and_json(void)
{
	struct chapter_list l;
	chapter_list_init(&l);
	chapter_list_add(&l, 0, -1, "Embedded start", CHAPTER_ORIGIN_EMBEDDED);
	chapter_list_add(&l, 60000, -1, "Embedded one", CHAPTER_ORIGIN_EMBEDDED);
	chapter_list_add(&l, 60200, -1, "My \"marker\"", CHAPTER_ORIGIN_USER);
	chapter_list_add(&l, 30000, -1, "Second user", CHAPTER_ORIGIN_USER);
	chapter_list_finalize(&l, 90000);
	CHECK(l.count == 3);
	CHECK_CH(l, 0, 0, "Embedded start");
	CHECK_CH(l, 1, 30000, "Second user");
	CHECK_CH(l, 2, 60200, "My \"marker\"");
	CHECK(l.items[2].origin == CHAPTER_ORIGIN_USER);

	char *json = chapter_list_to_json(&l);
	CHECK(json && strstr(json, "\"title\":\"My \\\"marker\\\"\"") != NULL);
	CHECK(json && strstr(json, "\"origin\":\"user\"") != NULL);
	CHECK(json && strstr(json, "\"end_ms\":90000") != NULL);
	free(json);

	struct chapter_list empty;
	chapter_list_init(&empty);
	json = chapter_list_to_json(&empty);
	CHECK(json && strcmp(json, "[]") == 0);
	free(json);

	CHECK(chapters_parse_sidecar("a/b.CUE", "TRACK 01 AUDIO\nINDEX 01 00:01:00\n", &empty) == 1);
	chapter_list_free(&empty);
	chapter_list_free(&l);
}

int main(void)
{
	test_timestamps();
	test_txt();
	test_cue();
	test_vtt();
	test_ffmetadata();
	test_merge_and_json();
	if (failures) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	printf("all chapter tests passed\n");
	return 0;
}
