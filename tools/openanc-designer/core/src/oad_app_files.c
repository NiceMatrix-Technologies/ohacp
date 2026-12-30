/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The part of oad_app.h about recordings and files of other software, and what all of it shares. */
#include "oad_app.h"

#include "oad_app_json.h"
#include "oad_io.h"

char *oad_app_failed(const char *stage, const char *detail)
{
    oad_json_t j = {0};
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "false");
    oad_json_str(&j, "stage", stage);
    oad_json_str(&j, "detail", detail);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

void oad_app_pair(oad_json_t *j, const char *key, double lo, double hi)
{
    double v[2];
    v[0] = lo;
    v[1] = hi;
    oad_json_nums(j, key, v, 2u);
}

char *oad_app_path(const char *wav, const char *csv)
{
    oad_json_t j = {0};
    char err[OAD_ERR_MAX];
    double low;
    if (oad_path_from_wav(wav, csv, &low, err) != 0) {
        return oad_app_failed("path", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_num(&j, "coherence", low);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_ear_level(const char *wav, const char *quiet, double full_scale_pa, const char *csv)
{
    oad_json_t j = {0};
    oad_ear_t e;
    char err[OAD_ERR_MAX];
    if (oad_ear_level(wav, quiet[0] != '\0' ? quiet : NULL, full_scale_pa, csv, &e, err) != 0) {
        return oad_app_failed("ear", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_num(&j, "peak", e.peak);
    oad_json_num(&j, "level_db", e.level_db);
    oad_json_num(&j, "margin_db", e.margin_db);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_ear_change(const char *off, const char *on)
{
    oad_json_t j = {0};
    oad_ear_change_t c;
    char err[OAD_ERR_MAX];
    uint32_t i;
    if (oad_ear_change(off, on, &c, err) != 0) {
        return oad_app_failed("ear", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_open(&j, "curve", '[');
    for (i = 0; i < c.n; i++) {
        oad_app_pair(&j, NULL, c.f[i], c.db[i]);
    }
    oad_json_close(&j, ']');
    oad_json_num(&j, "mean_db", c.mean_db);
    oad_json_num(&j, "boost_db", c.boost_db);
    oad_json_num(&j, "boost_hz", c.boost_hz);
    oad_json_num(&j, "peak", c.peak);
    oad_json_num(&j, "level_db", c.level_db);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_ear_tone(const char *wav)
{
    oad_json_t j = {0};
    char err[OAD_ERR_MAX];
    double rms;
    if (oad_ear_tone(wav, &rms, err) != 0) {
        return oad_app_failed("ear", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_num(&j, "rms", rms);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_look(const char *file, int meaning)
{
    static const char *const names[] = {"complex", "polar", "level"};
    oad_json_t j = {0};
    oad_import_t f;
    char err[OAD_ERR_MAX];
    if (oad_import_look(file, (oad_columns_t)meaning, &f, err) != 0) {
        return oad_app_failed("import", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_word(&j, "recording", f.recording ? "true" : "false");
    if (f.recording) {
        oad_json_num(&j, "rate_hz", f.rate_hz);
        oad_json_num(&j, "seconds", f.seconds);
        oad_json_num(&j, "coherence", f.coherence);
    } else {
        oad_json_num(&j, "columns", f.columns);
        oad_json_str(&j, "meaning", names[f.meaning]);
        oad_json_num(&j, "delay_us", f.delay_us);
    }
    oad_app_pair(&j, "covers_hz", f.lo_hz, f.hi_hz);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_import(const char *file, int meaning, const char *csv)
{
    oad_json_t j = {0};
    char err[OAD_ERR_MAX];
    if (oad_import(file, (oad_columns_t)meaning, csv, err) != 0) {
        return oad_app_failed("import", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_howl(const char *wav)
{
    oad_json_t j = {0};
    oad_howl_t h;
    char err[OAD_ERR_MAX];
    if (oad_howl_from_wav(wav, &h, err) != 0) {
        return oad_app_failed("howl", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_num(&j, "longest_ms", h.longest_ms);
    oad_json_num(&j, "falls_ms", h.falls_ms);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}
