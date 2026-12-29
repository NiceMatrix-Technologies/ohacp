/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The JSON interface of the desktop app: well formed, right values, the stage of an error.
 * Usage: oad_test_app PROJECT (made by oad_make_project) */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oad_app.h"
#include "oad_io.h"
#include "oad_json.h"
#include "ohacp_test.h"

/* ---- a JSON reader that only checks: returns what follows the value, NULL when it is not JSON ---- */

static const char *string(const char *s)
{
    if (*s++ != '"') {
        return NULL;
    }
    for (; *s != '"'; s++) {
        if ((unsigned char)*s < 0x20u) {
            return NULL;
        }
        if (*s == '\\' && strchr("\"\\u", *++s) == NULL) {
            return NULL;
        }
    }
    return s + 1;
}

static const char *value(const char *s)
{
    if (*s == '{' || *s == '[') {
        char end = *s == '{' ? '}' : ']';
        int first = 1;
        for (s++; *s != end; first = 0) {
            if (!first && *s++ != ',') {
                return NULL;
            }
            if (end == '}' && ((s = string(s)) == NULL || *s++ != ':')) {
                return NULL;
            }
            if ((s = value(s)) == NULL) {
                return NULL;
            }
        }
        return s + 1;
    }
    if (*s == '"') {
        return string(s);
    }
    if (isdigit((unsigned char)*s) || *s == '-') {
        char *rest;
        (void)strtod(s, &rest);
        return rest;
    }
    return strncmp(s, "true", 4u) == 0 || strncmp(s, "null", 4u) == 0 ? s + 4 : strncmp(s, "false", 5u) == 0 ? s + 5 : NULL;
}

static int is_json(const char *s)
{
    const char *end = s != NULL ? value(s) : NULL;
    return end != NULL && *end == '\0';
}

static double number(const char *json, const char *key)
{
    char want[64];
    const char *at;
    (void)snprintf(want, sizeof want, "\"%s\":", key);
    at = strstr(json, want);
    return at != NULL ? strtod(at + strlen(want), NULL) : NAN;
}

static unsigned number_lists(const char *json)
{
    unsigned n = 0;
    while ((json = strchr(json, '[')) != NULL) {
        json++;
        n += isdigit((unsigned char)*json) || *json == '-';
    }
    return n;
}

static void test_writer(void)
{
    static const double v[3] = {1.5, -2.0, 0.0};
    oad_json_t j = {0};
    char *t;
    oad_json_open(&j, NULL, '{');
    oad_json_str(&j, "a", "x\"y\\z\n\xe8\x80\xb3");
    oad_json_open(&j, "b", '[');
    oad_json_nums(&j, NULL, v, 3u);
    oad_json_open(&j, NULL, '{');
    oad_json_close(&j, '}');
    oad_json_num(&j, NULL, INFINITY);
    oad_json_close(&j, ']');
    oad_json_word(&j, "c", "true");
    oad_json_close(&j, '}');
    t = oad_json_done(&j);
    CHECK(t != NULL && strcmp(t, "{\"a\":\"x\\\"y\\\\z\\u000a\xe8\x80\xb3\",\"b\":[[1.5,-2,0],{},null],\"c\":true}") == 0);
    CHECK(is_json(t));
    CHECK(!is_json("{\"a\":}") && !is_json("[1,]") && !is_json("[1 2]") && !is_json(NULL));
    free(t);
}

static void test_project(const char *dir)
{
    char *t = oad_app_project(dir);
    CHECK(is_json(t) && strstr(t, "\"ok\":true") != NULL && strstr(t, "\"name\":\"Test Earphone\"") != NULL);
    if (t != NULL) {
        CHECK(number(t, "rate_hz") == 48000.0 && number(t, "ff_sections") == 6.0 && number(t, "pass_reduction_db") == 15.0);
        CHECK(strstr(t, "{\"name\":\"medium\",\"ff\":0.6,\"fb\":0.6}") != NULL);
        CHECK(strstr(t, "\"side\":\"right\"") != NULL && strstr(t, "\"key\":false") != NULL);
    }
    oad_app_free(t);
    t = oad_app_project("no-such-folder");
    CHECK(is_json(t) && strstr(t, "\"ok\":false,\"stage\":\"project\"") != NULL);
    oad_app_free(t);
}

/* How many design folders there are. */
static unsigned designs(const char *dir)
{
    char path[OAD_PATH_MAX];
    unsigned n = 0, i;
    for (i = 1; i <= 50u; i++) {
        FILE *fp;
        (void)snprintf(path, sizeof path, "%s/designs/%u/project.ini", dir, i);
        if ((fp = fopen(path, "rb")) != NULL) {
            fclose(fp);
            n++;
        }
    }
    return n;
}

static void test_design(const char *dir)
{
    static oad_project_t p;
    char err[OAD_ERR_MAX], *t;
    unsigned curves, before = designs(dir);
    CHECK(oad_project_load(dir, &p, err) == 0);
    t = oad_app_design(dir, 0);
    CHECK(is_json(t));
    if (t == NULL) {
        return;
    }
    CHECK(strstr(t, "\"ok\":true") != NULL && strstr(t, "\"design\":") == NULL);
    CHECK(number(t, "fittings") == 3.0);
    /* arrays of numbers: per level 3 totals, feedforward, feedback and the filter counts; 2 fits of 2 curves,
     * 3 loops, 2 x 3 for transparency, the frequencies */
    curves = number_lists(t);
    CHECK(curves == 3u * 6u + 4u + 3u + 6u + 1u);
    CHECK(number(t, "phase_margin_deg") >= 30.0 && number(t, "gain_margin_db") >= 6.0);
    CHECK(number(t, "mac_per_s") == 7.0 * 14.0 * 48000.0);
    oad_app_free(t);
    CHECK(designs(dir) == before); /* a preview leaves nothing behind */
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        return 2;
    }
    test_writer();
    test_project(argv[1]);
    test_design(argv[1]);
    return ohacp_test_report("openanc-designer app interface");
}
