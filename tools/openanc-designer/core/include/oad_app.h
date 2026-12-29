/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * What the desktop app calls through FFI. Every function returns a JSON text (UTF-8) that the caller
 * gives back to oad_app_free(), or NULL when there is no memory:
 *   {"ok": true, ...}
 *   {"ok": false, "stage": "project" | "measurements" | "design" | "export" | "path" | "howl" | "key",
 *    "detail": "English text for a log"}
 * File names are UTF-8. Not reentrant: one call at a time.
 */
#ifndef OAD_APP_H
#define OAD_APP_H

#ifdef _WIN32
#define OAD_APP_API __declspec(dllexport)
#else
#define OAD_APP_API __attribute__((visibility("default")))
#endif

/* project.ini, checked: the names of its keys, "levels": [{"name", "ff", "fb"}], and "key": true when the
 * project has a design key. */
OAD_APP_API char *oad_app_project(const char *dir);

/* Designs the project from its measurements (seconds). With save != 0 also writes designs/<n>/ and returns
 * "design": n. Curves are arrays over "freq_hz", in dB:
 *   "ff": {"target", "fit", "error"}, "fb": {"loop": [per fitting], "error", "peak_db"},
 *   "music": {"target", "fit", "error"}, null for a path that is not used
 *   "levels": [{"total": [per fitting], "ff", "fb" (mean path), "phase_margin_deg", "gain_margin_db",
 *               "worst_fitting", "deviation_db", "sections": [ff, fb, music]}]
 *   "transparency": {"target": [per fitting], "total": [per fitting], "error_db", "deviation_db"} or null
 *   "mac_per_s": multiplications per second of level 1, by the filter count. */
OAD_APP_API char *oad_app_design(const char *dir, int save);

/* oad_path_from_wav(): "coherence" is the lowest between 100 Hz and 1 kHz. */
OAD_APP_API char *oad_app_path(const char *wav, const char *csv);

/* oad_howl_from_wav(): "longest_ms", "falls_ms". */
OAD_APP_API char *oad_app_howl(const char *wav);

/* oad_key_create(). */
OAD_APP_API char *oad_app_key(const char *dir);

OAD_APP_API void oad_app_free(char *json);

#endif /* OAD_APP_H */
