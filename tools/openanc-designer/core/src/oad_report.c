/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* report.md of a design: what it was made from and what is predicted. */
#include <stdio.h>

#include "oad_io.h"
#include "oad_os.h"

#define BAND_LO 100.0
#define BAND_HI 1000.0

static double min_coherence(const oad_project_t *p, const oad_frd_t *h, double lo, double hi)
{
    double m = 1.0;
    uint32_t i;
    for (i = 0; i < p->grid.n; i++) {
        if (p->grid.f[i] >= lo && p->grid.f[i] <= hi && h->coh[i] < m) {
            m = h->coh[i];
        }
    }
    return m;
}

static void prediction_table(FILE *fp, const oad_project_t *p, const oad_result_t *r)
{
    uint32_t l, k;
    fprintf(fp, "| Level | Fitting | Mean %g Hz-%g Hz | Largest amplification |\n|---|---|---|---|\n", BAND_LO, BAND_HI);
    for (l = 0; l < p->levels; l++) {
        for (k = 0; k < p->fittings; k++) {
            oad_band_stats_t b;
            oad_band_stats(&p->grid, r->level[l].pred_db[k], BAND_LO, BAND_HI, &b);
            fprintf(fp, "| %u %s | %u | %.1f dB | +%.1f dB at %.0f Hz |\n", (unsigned)l + 1u, p->level[l].name,
                    (unsigned)k + 1u, b.mean_db, b.max_db, b.max_hz);
        }
    }
}

double oad_macs_per_s(const ohacp_anc_params_t *p, double rate_hz)
{
    return 7.0 * ((double)p->nff + p->nfb + p->nmus) * rate_hz;
}

/* What the project file says about the earphone. */
static void earphone(FILE *fp, const oad_project_t *p)
{
    if (p->side[0] != '\0') {
        fprintf(fp, "- Side: %s\n", p->side);
    }
    if (p->chip[0] != '\0') {
        fprintf(fp, "- Chip: %s\n", p->chip);
    }
    if (p->mics[0] != '\0') {
        fprintf(fp, "- Microphones: %s\n", p->mics);
    }
    fprintf(fp, "- To pass when measured: at least %g dB mean reduction %g Hz-%g Hz, at most %g dB amplification, at "
                "most %g dB(A) more noise\n\n", p->pass_reduction_db, BAND_LO, BAND_HI, p->pass_boost_db, p->pass_noise_dba);
}

int oad_export_report(const char *path, const oad_project_t *p, const oad_result_t *r, unsigned design)
{
    const ohacp_anc_params_t *e = &r->level[0].p;
    uint32_t i;
    int bad;
    FILE *fp = oad_fopen(path, "w");
    if (fp == NULL) {
        return -1;
    }
    fprintf(fp, "# %s, design %u\n\n**Everything below is predicted from the measurements. Nothing has been measured "
                "on the earphone with these parameters.**\n\n", p->name, design);
    earphone(fp, p);
    fprintf(fp, "## Predicted change at the error mic\n\n");
    prediction_table(fp, p, r);
    fprintf(fp, "\n## Filters\n\n| Filter | Sections | Fit error in its band |\n|---|---|---|\n");
    if (r->d.ff.n > 0u) {
        fprintf(fp, "| Feedforward, %g-%g Hz | %u | %.1f %% |\n", p->opts.ff_lo, p->opts.ff_hi, (unsigned)r->d.ff.n,
                100.0 * r->d.ff_fit_err);
    }
    if (r->d.fb.n > 0u) {
        fprintf(fp, "| Feedback, %g-%g Hz | %u | %.1f %% |\n", p->opts.fb_lo, p->opts.fb_hi, (unsigned)r->d.fb.n,
                100.0 * r->d.fb_fit_err);
    }
    if (r->d.mus.n > 0u) {
        fprintf(fp, "| Music model | %u | %.1f %% |\n", (unsigned)r->d.mus.n, 100.0 * r->d.mus_fit_err);
    }
    if (p->tr_sections > 0u) {
        fprintf(fp, "| Transparency, %g-%g Hz | %u | %.1f dB RMS |\n", p->tr_lo, p->tr_hi, (unsigned)r->tr.n,
                r->tr_err_db);
    }
    fprintf(fp, "\nGain outside the band of a filter (not the music model): at most %g dB above the gain inside, "
                "from 0.1 Hz up.\n", p->opts.outside_db);
    fprintf(fp, "\nLargest deviation by rounding to the engine format: %.4f dB. Output limit %g dBFS.\n"
                "Load at level 1, calculated from the filter count: %.1f million multiply-accumulates per second.\n",
            r->level[0].max_dev_db, p->out_limit_dbfs, oad_macs_per_s(e, p->grid.rate_hz) / 1e6);
    if (r->d.fb.n > 0u) {
        fprintf(fp, "\n## Stability of the feedback, worst fitting\n\nRequired: phase margin %g degrees, gain margin %g dB, "
                    "on every fitting.\n\n| Level | Phase margin | Gain margin | Fitting |\n|---|---|---|---|\n",
                p->opts.pm_min_deg, p->opts.gm_min_db);
        for (i = 0; i < p->levels; i++) {
            const oad_params_t *l = &r->level[i];
            if (l->p.fb_gain > 0) {
                fprintf(fp, "| %u %s | %.1f degrees | %.1f dB | %u |\n", (unsigned)i + 1u, p->level[i].name,
                        l->worst.phase_margin_deg, l->worst.gain_margin_db, (unsigned)l->worst_fitting + 1u);
            }
        }
    }
    fprintf(fp, "\n## Measurements\n\nSHA-256 of the list below: `%s`\n\n| File | Lowest coherence, %g Hz-%g Hz | SHA-256 |\n"
                "|---|---|---|\n", p->data_sha256, BAND_LO, BAND_HI);
    for (i = 0; i < p->files; i++) {
        if (i < 2u * p->fittings) {
            const oad_frd_t *h = i % 2u == 0u ? &p->r[i / 2u] : &p->s[i / 2u];
            fprintf(fp, "| %s | %.2f | `%s` |\n", p->file[i].name, min_coherence(p, h, BAND_LO, BAND_HI),
                    p->file[i].sha256);
        } else {
            fprintf(fp, "| %s | - | `%s` |\n", p->file[i].name, p->file[i].sha256);
        }
    }
    bad = ferror(fp);
    return fclose(fp) != 0 || bad ? -1 : 0;
}
