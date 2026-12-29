/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* What differs between Windows and the others. File names are UTF-8 everywhere. */
#ifndef OAD_OS_H
#define OAD_OS_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

FILE *oad_fopen(const char *path, const char *mode);
/* Returns 0, or -1 with errno (EEXIST when it is there already). */
int oad_mkdir(const char *path);
/* A new file that only its owner can read (Windows: whoever may read the folder); NULL with errno when
 * it exists already. */
FILE *oad_create_private(const char *path);
/* Random bytes for keys. Returns 0 or -1. */
int oad_random(uint8_t *out, size_t n);

#endif /* OAD_OS_H */
