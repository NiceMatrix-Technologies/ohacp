/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* A table of numbers from another program, as it was written. */
#ifndef OAD_TABLE_H
#define OAD_TABLE_H

#include <stddef.h>

#include "oad_io.h"

typedef struct {
    size_t n;
    unsigned columns;   /* 2 to 4; further ones are left out */
    double *v;          /* four per line: frequency in Hz, rising, and the others */
    char heading[512];  /* what stands before the numbers, in lower case */
} oad_table_t;

/* Returns 0, or -1 with err: a file that can only be read in part is refused. */
int oad_table_load(const char *file, oad_table_t *t, char err[OAD_ERR_MAX]);
void oad_table_free(oad_table_t *t);

#endif /* OAD_TABLE_H */
