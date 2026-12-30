/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Tables and recordings of other measuring software: the spellings that occur, the meaning of the columns, and
 * what must not get in. The path in all of them is a gain of 0.5 with a delay of 100 microseconds. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oad_app.h"
#include "oad_io.h"
#include "ohacp_test.h"
#include "write_wav.h"

#define IN  "oad_test_import.txt"
#define OUT "oad_test_import.csv"
#define PI  3.14159265358979323846

static char err[OAD_ERR_MAX];

/* Columns after the frequency: 'c' real and imaginary part, 'p' dB and degrees, 'l' dB. sep between them,
 * comma: decimal comma. */
static void table(const char *heading, char kind, char sep, int comma, const char *footer)
{
    FILE *fp = fopen(IN, "w");
    int i;
    CHECK(fp != NULL);
    if (fp == NULL) {
        return;
    }
    (void)fputs(heading, fp);
    for (i = 0; i < 300; i++) {
        double f = 20.0 * pow(1000.0, i / 299.0), a = -2.0 * PI * f * 100e-6;
        char line[160], *c;
        if (kind == 'c') {
            (void)snprintf(line, sizeof line, "%.4f%c%.8f%c%.8f", f, sep, 0.5 * cos(a), sep, 0.5 * sin(a));
        } else if (kind == 'p') {
            (void)snprintf(line, sizeof line, "%.4f%c%.5f%c%.4f", f, sep, 20.0 * log10(0.5), sep,
                           remainder(a, 2.0 * PI) * 180.0 / PI);
        } else {
            (void)snprintf(line, sizeof line, "%.4f%c%.5f", f, sep, 20.0 * log10(0.5));
        }
        for (c = line; comma && *c != '\0'; c++) {
            *c = *c == '.' ? ',' : *c;
        }
        fprintf(fp, "%s\r\n", line);
    }
    (void)fputs(footer, fp);
    CHECK(fclose(fp) == 0);
}

/* Imports the table and compares it with the path; without phase only the level. */
static void same(oad_columns_t asked, oad_columns_t expected)
{
    static oad_grid_t g;
    static oad_frd_t h;
    oad_import_t look;
    double off = 0.0;
    uint32_t i;
    CHECK(oad_import_look(IN, asked, &look, err) == 0);
    CHECK(!look.recording && look.meaning == expected && look.lo_hz == 20.0 && fabs(look.hi_hz - 20000.0) < 0.1);
    CHECK(fabs(look.delay_us - (expected == OAD_COLUMNS_LEVEL ? 0.0 : 100.0)) < 1.0);
    remove(OUT);
    CHECK(oad_import(IN, asked, OUT, err) == 0);
    CHECK(oad_grid_init(&g, 48000.0, 20.0, 20000.0, 384u) == 0 && oad_frd_load_csv(OUT, &g, &h) == 0);
    for (i = 0; i < g.n; i++) {
        double a = -2.0 * PI * g.f[i] * 100e-6, d;
        d = expected == OAD_COLUMNS_LEVEL ? fabs(oad_cabs(h.h[i]) - 0.5)
                                          : hypot(h.h[i].re - 0.5 * cos(a), h.h[i].im - 0.5 * sin(a));
        off = d > off ? d : off;
    }
    CHECK(off < 0.005);
    CHECK(oad_import(IN, asked, OUT, err) != 0); /* it is there already */
}

static void test_spellings(void)
{
    table("freq_hz,re,im\n", 'c', ',', 0, "");
    same(OAD_COLUMNS_GUESS, OAD_COLUMNS_COMPLEX);
    table("* Measured by some program\n* Freq(Hz) SPL(dB) Phase(degrees)\n", 'p', ' ', 0, "\n");
    same(OAD_COLUMNS_GUESS, OAD_COLUMNS_POLAR);
    table("\xef\xbb\xbf\"Frequency\";\"Real\";\"Imaginary\"\n", 'c', ';', 1, "");
    same(OAD_COLUMNS_GUESS, OAD_COLUMNS_COMPLEX);
    table("Hz\tdB\n", 'l', '\t', 1, "");
    same(OAD_COLUMNS_GUESS, OAD_COLUMNS_LEVEL);
    table("", 'p', ' ', 1, "");
    same(OAD_COLUMNS_GUESS, OAD_COLUMNS_POLAR);
    table("", 'c', '\t', 0, "# the end\n");
    same(OAD_COLUMNS_GUESS, OAD_COLUMNS_COMPLEX);
    table("0,0,0\n", 'c', ',', 0, ""); /* a line for 0 Hz */
    same(OAD_COLUMNS_GUESS, OAD_COLUMNS_COMPLEX);
}

static void test_meaning(void)
{
    oad_import_t look;
    char *t;
    table("", 'p', ',', 0, "");
    same(OAD_COLUMNS_POLAR, OAD_COLUMNS_POLAR);
    same(OAD_COLUMNS_LEVEL, OAD_COLUMNS_LEVEL); /* the phase may be left out */
    table("", 'l', ',', 0, "");
    CHECK(oad_import_look(IN, OAD_COLUMNS_POLAR, &look, err) != 0 && strstr(err, "phase") != NULL);
    remove(OUT);
    CHECK(oad_import(IN, OAD_COLUMNS_COMPLEX, OUT, err) != 0);
    CHECK(fopen(OUT, "r") == NULL);
    t = oad_app_look(IN, OAD_COLUMNS_GUESS);
    CHECK(t != NULL && strstr(t, "\"recording\":false,\"columns\":2,\"meaning\":\"level\"") != NULL);
    CHECK(t != NULL && strstr(t, "\"covers_hz\":[20,20000]") != NULL);
    oad_app_free(t);
}

static void refused(const char *text, const char *why)
{
    oad_import_t look;
    FILE *fp = fopen(IN, "w");
    CHECK(fp != NULL && fputs(text, fp) >= 0 && fclose(fp) == 0);
    err[0] = '\0';
    CHECK(oad_import_look(IN, OAD_COLUMNS_GUESS, &look, err) != 0);
    CHECK(strstr(err, why) != NULL);
}

static void test_damaged(void)
{
    oad_import_t look;
    refused("", "no table");
    refused("a letter\nto somebody\n", "no table");
    refused("20,1\n30,1\n", "no table");
    table("", 'c', ',', 0, "and so on\n");
    CHECK(oad_import_look(IN, OAD_COLUMNS_GUESS, &look, err) != 0 && strstr(err, "no numbers") != NULL);
    table("", 'c', ',', 0, "21000,1\n");
    CHECK(oad_import_look(IN, OAD_COLUMNS_GUESS, &look, err) != 0 && strstr(err, "columns") != NULL);
    table("", 'c', ',', 0, "200,1,1\n");
    CHECK(oad_import_look(IN, OAD_COLUMNS_GUESS, &look, err) != 0 && strstr(err, "rise") != NULL);
    remove(IN);
    CHECK(oad_import_look(IN, OAD_COLUMNS_GUESS, &look, err) != 0);
}

/* The other sign convention of the phase: a design from it would not be stable. */
static void test_backwards(void)
{
    oad_import_t look;
    FILE *fp = fopen(IN, "w");
    int i;
    CHECK(fp != NULL);
    for (i = 0; fp != NULL && i < 200; i++) {
        double f = 20.0 * pow(1000.0, i / 199.0);
        fprintf(fp, "%.3f -6.0 %.3f\n", f, remainder(360.0 * f * 100e-6, 360.0));
    }
    CHECK(fp != NULL && fclose(fp) == 0);
    CHECK(oad_import_look(IN, OAD_COLUMNS_POLAR, &look, err) == 0 && fabs(look.delay_us + 100.0) < 1.0);
}

static void test_recording(void)
{
    static double x[480000], y[480000];
    oad_import_t look;
    char *t;
    size_t i;
    test_noise(x, 480000u, 0.01, 1u);
    for (i = 0; i < 480000u; i++) {
        y[i] = i >= 5u ? 0.5 * x[i - 5u] : 0.0;
    }
    test_write_wav(IN, x, y, 480000u); /* the name does not matter */
    CHECK(oad_import_look(IN, OAD_COLUMNS_GUESS, &look, err) == 0);
    CHECK(look.recording && look.rate_hz == 48000u && look.seconds == 10.0 && look.coherence > 0.99);
    remove(OUT);
    CHECK(oad_import(IN, OAD_COLUMNS_GUESS, OUT, err) == 0);
    t = oad_app_look(IN, OAD_COLUMNS_GUESS);
    CHECK(t != NULL && strstr(t, "\"recording\":true,\"rate_hz\":48000,\"seconds\":10,") != NULL);
    oad_app_free(t);
    test_write_wav(IN, x, NULL, 480000u);
    CHECK(oad_import_look(IN, OAD_COLUMNS_GUESS, &look, err) != 0 && strstr(err, "two channels") != NULL);
}

int main(void)
{
    test_spellings();
    test_meaning();
    test_damaged();
    test_backwards();
    test_recording();
    remove(IN);
    remove(OUT);
    return ohacp_test_report("openanc-designer import");
}
