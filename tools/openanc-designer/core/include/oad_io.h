/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * OpenANC Designer files (ADR-0014): the project folder, measurement files and the exports. Used by
 * the command line and, through FFI, by the desktop app.
 *
 * Project folder:
 *   project.ini               model, rate, design options, levels (oad_project_load())
 *   measurements/R<k>.csv     fitting k = 1..8: error mic / reference mic, outside noise
 *   measurements/S<k>.csv     fitting k: error mic / speaker drive
 *   measurements/P<k>.csv     transparency only: eardrum level with the earphone worn, ANC off
 *   measurements/O.csv        transparency only: eardrum level of the open ear
 *   designs/<n>/              one folder per design, never changed afterwards
 *   design.key, design_key.h  the key that signs parameters for ANC_LOAD, made once (oad_key_create())
 * The tool never writes to project.ini, and only adds new files to measurements/.
 */
#ifndef OAD_IO_H
#define OAD_IO_H

#include <stddef.h>
#include <stdint.h>

#include "oad.h"

#define OAD_PATH_MAX 1024u
#define OAD_ERR_MAX  256u

/* ---- SHA-256, FIPS 180-4 (oad_sha256.c) ---- */
typedef struct {
    uint32_t h[8];
    uint64_t len;
    uint8_t buf[64];
} oad_sha256_t;
void oad_sha256_init(oad_sha256_t *s);
void oad_sha256_add(oad_sha256_t *s, const void *data, size_t n);
void oad_sha256_hex(oad_sha256_t *s, char hex[65]);
int oad_sha256_file(const char *path, char hex[65]); /* 0, or -1 if unreadable */

/* ---- recordings (oad_wav.c) ---- */
/* Reads a two-channel WAV (16, 24 or 32 bit PCM, 32 bit float), full scale = 1.0. *x and *y are allocated,
 * free() them. Returns 0, or -1 with err: other formats and files shorter than they say are refused. */
int oad_wav_load(const char *path, double **x, double **y, size_t *n, uint32_t *rate_hz, char err[OAD_ERR_MAX]);
/* The same with one channel. */
int oad_wav_load_mono(const char *path, double **x, size_t *n, uint32_t *rate_hz, char err[OAD_ERR_MAX]);

/* Estimates the path from channel 1 to channel 2 of a recording and writes it as a measurement file,
 * never over an existing one. *low = lowest coherence between 100 Hz and 1 kHz. Returns 0, or -1 with
 * err (oad_path.c). */
int oad_path_from_wav(const char *wav, const char *csv, double *low, char err[OAD_ERR_MAX]);

/* Looks for howling in a recording of the outer (channel 1) and inner microphone (channel 2) while the noise
 * cancellation runs: the longest tone above 200 Hz that the inner microphone hears much louder than the outer
 * one. Zero when there is none. Returns 0, or -1 with err (oad_howl.c). */
typedef struct {
    double longest_ms; /* how long it stays within 20 dB of its loudest */
    double falls_ms;   /* from its beginning until it gets quieter: the protection fades the output out */
} oad_howl_t;
int oad_howl_from_wav(const char *wav, oad_howl_t *out, char err[OAD_ERR_MAX]);

/* ---- the ear simulator (oad_ear.c): recordings of its microphone, one channel ---- */
typedef struct {
    double peak;      /* largest sample; 1 = full scale */
    double level_db;  /* whole recording, 20 Hz to 20 kHz: dB SPL when calibrated, else dB full scale */
    double margin_db; /* how much louder than the silence, in the octave where it is least (125 Hz to 4 kHz) */
} oad_ear_t;
/* Writes the levels in bands a sixth of an octave wide as a measurement file, never over an existing one.
 * quiet: a recording of the same microphone in silence, or NULL (margin_db is then 99). full_scale_pa: sound
 * pressure of a full scale sample, 0 when not calibrated. The first line of the file tells the unit: levels
 * are only compared within one (oad_measure.c). Returns 0, or -1 with err. */
int oad_ear_level(const char *wav, const char *quiet, double full_scale_pa, const char *csv, oad_ear_t *out,
                  char err[OAD_ERR_MAX]);

#define OAD_EAR_BANDS 47u /* centres 50 Hz to 10 kHz, a sixth of an octave apart */
typedef struct {
    uint32_t n;
    double f[OAD_EAR_BANDS], db[OAD_EAR_BANDS];
    double mean_db;            /* 100 Hz to 1 kHz */
    double boost_db, boost_hz; /* largest amplification, 0 if none */
    double peak;               /* largest sample of both; 1 = full scale */
    double level_db;           /* the first one, dB full scale */
} oad_ear_change_t;
/* What the noise cancellation changes in the ear: two recordings of the same outside noise. */
int oad_ear_change(const char *off, const char *on, oad_ear_change_t *out, char err[OAD_ERR_MAX]);

/* Level of the 1 kHz tone of a sound calibrator, RMS relative to full scale. -1 with err when the recording
 * does not consist of it mostly. */
int oad_ear_tone(const char *wav, double *rms, char err[OAD_ERR_MAX]);

/* ---- files of other measuring software (oad_import.c) ---- */
typedef enum {
    OAD_COLUMNS_GUESS = -1,
    OAD_COLUMNS_COMPLEX, /* frequency, real part, imaginary part[, coherence] */
    OAD_COLUMNS_POLAR,   /* frequency, dB, degrees[, coherence] */
    OAD_COLUMNS_LEVEL    /* frequency, dB */
} oad_columns_t;

typedef struct {
    int recording;            /* a two-channel WAV file, else a table */
    uint32_t rate_hz;         /* recording */
    double seconds;           /* recording */
    double coherence;         /* recording: lowest between 100 Hz and 1 kHz */
    uint32_t columns;         /* table */
    oad_columns_t meaning;    /* table: as asked, or guessed from the heading and the numbers */
    double lo_hz, hi_hz;      /* frequencies covered */
    double delay_us;          /* 200 Hz to 5 kHz; negative: the phase runs the wrong way. 0 without phase */
} oad_import_t;
/* What a file holds. Tables may use commas, semicolons, tabs or spaces, a decimal comma, comment lines and a
 * heading. Returns 0, or -1 with err. */
int oad_import_look(const char *file, oad_columns_t meaning, oad_import_t *out, char err[OAD_ERR_MAX]);
/* Writes it as a measurement file, never over an existing one. */
int oad_import(const char *file, oad_columns_t meaning, const char *csv, char err[OAD_ERR_MAX]);

/* ---- project (oad_project.c) ---- */
typedef struct {
    char name[64];                  /* model, free text */
    char id[40];                    /* C identifier part: from name, or given */
    char side[8], chip[64], mics[128]; /* notes for the report: left or right, chip, microphone positions */
    oad_grid_t grid;
    oad_design_opts_t opts;
    double out_limit_dbfs;
    uint32_t tr_sections;           /* 0 = no transparency */
    double tr_lo, tr_hi;            /* transparency band, Hz */
    /* what counts as passed when a design is measured on the earphone: mean reduction 100 Hz-1 kHz at
     * least, largest amplification and added noise at most */
    double pass_reduction_db, pass_boost_db, pass_noise_dba;
    uint32_t levels;
    oad_level_t level[OAD_MAX_LEVELS]; /* level 1 (the default of the earphone) first */
    /* measurements */
    uint32_t fittings;
    oad_frd_t r[OAD_MAX_FITTINGS], s[OAD_MAX_FITTINGS];
    double tr_gain_db[OAD_MAX_FITTINGS][OAD_MAX_BINS]; /* open ear relative to worn, dB */
    uint32_t files;
    struct {
        char name[16];
        char sha256[65];
    } file[3u * OAD_MAX_FITTINGS + 1u];
    char data_sha256[65];           /* over "<sha256>  <name>\n" of every file above, in order */
} oad_project_t;

/* Reads project.ini of the folder. Unknown or repeated keys and values out of range are errors, so a
 * typing mistake never turns into a silent default. Returns 0, or -1 with err. */
int oad_project_load(const char *dir, oad_project_t *p, char err[OAD_ERR_MAX]);
/* Reads the measurements onto the grid of the project (oad_measure.c). Returns 0, or -1 with err. */
int oad_project_measurements(const char *dir, oad_project_t *p, char err[OAD_ERR_MAX]);

/* ---- design run (oad_run.c) ---- */
typedef struct {
    oad_design_t d;                       /* filters at full gain */
    oad_params_t level[OAD_MAX_LEVELS];   /* project levels, in order */
    oad_cascade_t tr;                     /* transparency, if asked for */
    double tr_err_db;                     /* RMS level error in its band */
    oad_params_t transparency;
} oad_result_t;

/* Designs everything the project asks for from its measurements. Returns 0, or -1 with err (nothing
 * usable: a margin missed at any level fails the whole run). */
int oad_run(const oad_project_t *p, oad_result_t *out, char err[OAD_ERR_MAX]);

/* ---- exports (oad_export.c, oad_report.c) ---- */
/* Creates designs/<n>/ (n = highest so far + 1) and writes project.ini (a copy), anc_<id>.h,
 * prediction.csv and report.md into it. Nothing here has been measured on the earphone, so the header
 * only compiles into development firmware (OHACP_CFG_DEV_MODE=1). With a design key also a signed block
 * per level, level<l>.anc, and transparency.anc: ANC_LOAD takes them (spec 3.13). Returns n, or -1 with
 * err. */
int oad_export(const char *dir, const oad_project_t *p, const oad_result_t *r, char err[OAD_ERR_MAX]);
/* The parts, each returning 0 or -1 if the file cannot be written. */
int oad_export_header(const char *path, const oad_project_t *p, const oad_result_t *r, unsigned design);
int oad_export_prediction(const char *path, const oad_project_t *p, const oad_result_t *r);
int oad_export_report(const char *path, const oad_project_t *p, const oad_result_t *r, unsigned design);
/* Load of the engine by the filter count: multiply-accumulates per second (oad_report.c). */
double oad_macs_per_s(const ohacp_anc_params_t *p, double rate_hz);

/* ---- design key (oad_key.c) ---- */
/* Makes design.key and design_key.h (for the firmware) in the project folder; never replaces one.
 * Returns 0, or -1 with err. */
int oad_key_create(const char *dir, char err[OAD_ERR_MAX]);
/* 1 with the key, 0 if the project has none, -1 with err. */
int oad_key_load(const char *dir, uint8_t key[16], char err[OAD_ERR_MAX]);
/* Writes the signed blocks of a design into its folder; 0, or -1 if a file cannot be written. */
int oad_export_blocks(const char *folder, const oad_project_t *p, const oad_result_t *r, unsigned design,
                      const uint8_t key[16]);

#endif /* OAD_IO_H */
