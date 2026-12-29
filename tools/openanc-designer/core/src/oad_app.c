/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "oad_app.h"

#include <stdlib.h>
#include <string.h>

#include "oad_io.h"
#include "oad_json.h"

static char *failed(const char *stage, const char *detail)
{
    oad_json_t j = {0};
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "false");
    oad_json_str(&j, "stage", stage);
    oad_json_str(&j, "detail", detail);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

void oad_app_free(char *json)
{
    free(json);
}

static void pair(oad_json_t *j, const char *key, double lo, double hi)
{
    double v[2];
    v[0] = lo;
    v[1] = hi;
    oad_json_nums(j, key, v, 2u);
}

char *oad_app_project(const char *dir)
{
    static oad_project_t p;
    oad_json_t j = {0};
    uint8_t key[16];
    char err[OAD_ERR_MAX];
    uint32_t i;
    int has_key;
    if (oad_project_load(dir, &p, err) != 0) {
        return failed("project", err);
    }
    if ((has_key = oad_key_load(dir, key, err)) < 0) {
        return failed("key", err);
    }
    memset(key, 0, sizeof key);
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_str(&j, "name", p.name);
    oad_json_str(&j, "id", p.id);
    oad_json_str(&j, "side", p.side);
    oad_json_str(&j, "chip", p.chip);
    oad_json_str(&j, "mics", p.mics);
    oad_json_num(&j, "rate_hz", p.grid.rate_hz);
    pair(&j, "grid_hz", p.grid.f[0], p.grid.f[p.grid.n - 1u]);
    oad_json_num(&j, "ff_sections", p.opts.ff_sections);
    pair(&j, "ff_band_hz", p.opts.ff_lo, p.opts.ff_hi);
    oad_json_num(&j, "fb_sections", p.opts.fb_sections);
    pair(&j, "fb_band_hz", p.opts.fb_lo, p.opts.fb_hi);
    oad_json_num(&j, "music_sections", p.opts.mus_sections);
    oad_json_num(&j, "transparency_sections", p.tr_sections);
    pair(&j, "transparency_band_hz", p.tr_lo, p.tr_hi);
    oad_json_num(&j, "phase_margin_deg", p.opts.pm_min_deg);
    oad_json_num(&j, "gain_margin_db", p.opts.gm_min_db);
    oad_json_num(&j, "outside_gain_db", p.opts.outside_db);
    oad_json_num(&j, "out_limit_dbfs", p.out_limit_dbfs);
    oad_json_num(&j, "pass_reduction_db", p.pass_reduction_db);
    oad_json_num(&j, "pass_boost_db", p.pass_boost_db);
    oad_json_num(&j, "pass_noise_dba", p.pass_noise_dba);
    oad_json_open(&j, "levels", '[');
    for (i = 0; i < p.levels; i++) {
        oad_json_open(&j, NULL, '{');
        oad_json_str(&j, "name", p.level[i].name);
        oad_json_num(&j, "ff", p.level[i].ff_gain);
        oad_json_num(&j, "fb", p.level[i].fb_gain);
        oad_json_close(&j, '}');
    }
    oad_json_close(&j, ']');
    oad_json_word(&j, "key", has_key ? "true" : "false");
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

/* ---- design ---- */

static void response(oad_json_t *j, const char *key, const oad_frd_t *h)
{
    double db[OAD_MAX_BINS];
    uint32_t i;
    for (i = 0; i < h->n; i++) {
        db[i] = oad_db(h->h[i]);
    }
    oad_json_nums(j, key, db, h->n);
}

static void fit(oad_json_t *j, const char *key, const oad_project_t *p, const oad_frd_t *target, const oad_cascade_t *c,
                double error)
{
    static oad_frd_t h;
    oad_json_open(j, key, '{');
    response(j, "target", target);
    oad_cascade_frd(c, &p->grid, &h);
    response(j, "fit", &h);
    oad_json_num(j, "error", error);
    oad_json_close(j, '}');
}

static void per_fitting(oad_json_t *j, const char *key, const oad_project_t *p, double (*db)[OAD_MAX_BINS])
{
    uint32_t k;
    oad_json_open(j, key, '[');
    for (k = 0; k < p->fittings; k++) {
        oad_json_nums(j, NULL, db[k], p->grid.n);
    }
    oad_json_close(j, ']');
}

static void filters(oad_json_t *j, const oad_project_t *p, const oad_result_t *r, const oad_frd_t *rm, const oad_frd_t *sm)
{
    static oad_frd_t t;
    uint32_t i, k;
    if (r->d.ff.n == 0u) {
        oad_json_word(j, "ff", "null");
    } else {
        t = *rm;
        for (i = 0; i < t.n; i++) {
            t.h[i] = oad_cdiv(rm->h[i], sm->h[i]);
        }
        fit(j, "ff", p, &t, &r->d.ff, r->d.ff_fit_err);
    }
    if (r->d.fb.n == 0u) {
        oad_json_word(j, "fb", "null");
    } else {
        oad_json_open(j, "fb", '{');
        oad_json_open(j, "loop", '[');
        for (k = 0; k < p->fittings; k++) {
            oad_loop_gain(&p->grid, &p->s[k], &r->d.fb, 1.0, &t);
            response(j, NULL, &t);
        }
        oad_json_close(j, ']');
        oad_json_num(j, "error", r->d.fb_fit_err);
        oad_json_num(j, "peak_db", r->d.fb_loop_peak_db);
        oad_json_close(j, '}');
    }
    if (r->d.mus.n == 0u) {
        oad_json_word(j, "music", "null");
    } else {
        fit(j, "music", p, sm, &r->d.mus, r->d.mus_fit_err);
    }
}

static void level(oad_json_t *j, const oad_project_t *p, oad_result_t *r, uint32_t l, const oad_frd_t *rm,
                  const oad_frd_t *sm)
{
    oad_params_t *e = &r->level[l];
    const double sections[3] = {(double)e->p.nff, (double)e->p.nfb, (double)e->p.nmus};
    double db[OAD_MAX_BINS];
    oad_json_open(j, NULL, '{');
    per_fitting(j, "total", p, e->pred_db);
    if (e->p.ff_gain > 0 && r->d.ff.n > 0u) {
        oad_predict(&p->grid, rm, sm, &r->d.ff, p->level[l].ff_gain, NULL, 0.0, db);
        oad_json_nums(j, "ff", db, p->grid.n);
    } else {
        oad_json_word(j, "ff", "null");
    }
    if (e->p.fb_gain > 0 && r->d.fb.n > 0u) {
        oad_predict(&p->grid, rm, sm, NULL, 0.0, &r->d.fb, p->level[l].fb_gain, db);
        oad_json_nums(j, "fb", db, p->grid.n);
        oad_json_num(j, "phase_margin_deg", e->worst.phase_margin_deg);
        oad_json_num(j, "gain_margin_db", e->worst.gain_margin_db);
        oad_json_num(j, "worst_fitting", (double)e->worst_fitting + 1.0);
    } else {
        oad_json_word(j, "fb", "null");
    }
    oad_json_num(j, "deviation_db", e->max_dev_db);
    oad_json_nums(j, "sections", sections, 3u);
    oad_json_close(j, '}');
}

char *oad_app_design(const char *dir, int save)
{
    static oad_project_t p;
    static oad_result_t r;
    static oad_frd_t rm, sm;
    const ohacp_anc_params_t *e = &r.level[0].p;
    oad_json_t j = {0};
    char err[OAD_ERR_MAX];
    uint32_t i;
    int n = 0;
    if (oad_project_load(dir, &p, err) != 0) {
        return failed("project", err);
    }
    if (oad_project_measurements(dir, &p, err) != 0) {
        return failed("measurements", err);
    }
    if (oad_run(&p, &r, err) != 0) {
        return failed("design", err);
    }
    if (save && (n = oad_export(dir, &p, &r, err)) < 0) {
        return failed("export", err);
    }
    oad_mean_path(p.r, p.fittings, &rm);
    oad_mean_path(p.s, p.fittings, &sm);
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    if (save) {
        oad_json_num(&j, "design", n);
    }
    oad_json_num(&j, "fittings", p.fittings);
    oad_json_str(&j, "data_sha256", p.data_sha256);
    oad_json_nums(&j, "freq_hz", p.grid.f, p.grid.n);
    filters(&j, &p, &r, &rm, &sm);
    oad_json_open(&j, "levels", '[');
    for (i = 0; i < p.levels; i++) {
        level(&j, &p, &r, i, &rm, &sm);
    }
    oad_json_close(&j, ']');
    if (p.tr_sections == 0u) {
        oad_json_word(&j, "transparency", "null");
    } else {
        oad_json_open(&j, "transparency", '{');
        per_fitting(&j, "target", &p, p.tr_gain_db);
        per_fitting(&j, "total", &p, r.transparency.pred_db);
        oad_json_num(&j, "error_db", r.tr_err_db);
        oad_json_num(&j, "deviation_db", r.transparency.max_dev_db);
        oad_json_close(&j, '}');
    }
    oad_json_num(&j, "mac_per_s", oad_macs_per_s(e, p.grid.rate_hz));
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_path(const char *wav, const char *csv)
{
    oad_json_t j = {0};
    char err[OAD_ERR_MAX];
    double low;
    if (oad_path_from_wav(wav, csv, &low, err) != 0) {
        return failed("path", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_num(&j, "coherence", low);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_howl(const char *wav)
{
    oad_json_t j = {0};
    oad_howl_t h;
    char err[OAD_ERR_MAX];
    if (oad_howl_from_wav(wav, &h, err) != 0) {
        return failed("howl", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_num(&j, "longest_ms", h.longest_ms);
    oad_json_num(&j, "falls_ms", h.falls_ms);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

char *oad_app_key(const char *dir)
{
    oad_json_t j = {0};
    char err[OAD_ERR_MAX];
    if (oad_key_create(dir, err) != 0) {
        return failed("key", err);
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}
