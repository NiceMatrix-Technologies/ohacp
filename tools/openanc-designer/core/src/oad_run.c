/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* From a loaded project to checked engine parameters for every level. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oad_io.h"

static int fail(char err[OAD_ERR_MAX], const char *what, const char *level)
{
    (void)snprintf(err, OAD_ERR_MAX, "%s%s%s", level, level[0] != '\0' ? ": " : "", what);
    return -1;
}

int oad_run(const oad_project_t *p, oad_result_t *out, char err[OAD_ERR_MAX])
{
    static const oad_level_t full = {"transparency", 1.0, 0.0};
    int16_t limit = (int16_t)floor(32767.0 * pow(10.0, p->out_limit_dbfs / 20.0));
    uint32_t i;
    memset(out, 0, sizeof *out);
    if (oad_design(&p->grid, p->r, p->s, p->fittings, &p->opts, &out->d) != 0) {
        return fail(err, "no filter keeps the stability margins on every fitting and the gain limit outside "
                         "the band; narrow the bands or change the number of sections", "");
    }
    for (i = 0; i < p->levels; i++) {
        if (oad_params_build(&p->grid, p->r, p->s, p->fittings, &out->d.ff, &out->d.fb, &out->d.mus,
                             &p->level[i], limit, &p->opts, &out->level[i]) != 0) {
            return fail(err, "the filters do not fit the engine format or miss a stability margin",
                        p->level[i].name);
        }
    }
    if (p->tr_sections > 0u) {
        out->tr_err_db = oad_design_transparency(&p->grid, p->r, p->s, p->tr_gain_db, p->fittings,
                                                 p->tr_sections, p->tr_lo, p->tr_hi, p->opts.outside_db,
                                                 &out->tr);
        if (out->tr_err_db < 0.0) {
            return fail(err, "no filter keeps the gain limit outside the band; narrow the band or change the "
                             "number of sections", full.name);
        }
        if (oad_params_build(&p->grid, p->r, p->s, p->fittings, &out->tr, NULL, NULL, &full, limit, &p->opts,
                             &out->transparency) != 0) {
            return fail(err, "the filter does not fit the engine format", full.name);
        }
    }
    return 0;
}
