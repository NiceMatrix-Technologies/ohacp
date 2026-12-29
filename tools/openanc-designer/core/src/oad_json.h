/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Writes JSON into memory that grows. Commas come by themselves. */
#ifndef OAD_JSON_H
#define OAD_JSON_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    char *text;
    size_t len, size;
    int failed;    /* no memory */
    int separate;  /* the next value needs a comma */
} oad_json_t;

/* key may be NULL inside an array. */
void oad_json_open(oad_json_t *j, const char *key, char bracket);  /* '{' or '[' */
void oad_json_close(oad_json_t *j, char bracket);                  /* '}' or ']' */
void oad_json_num(oad_json_t *j, const char *key, double v);       /* null when not finite */
void oad_json_nums(oad_json_t *j, const char *key, const double *v, uint32_t n);
void oad_json_str(oad_json_t *j, const char *key, const char *s);
void oad_json_word(oad_json_t *j, const char *key, const char *word); /* true, false, null */
/* The finished text, or NULL when there was no memory. */
char *oad_json_done(oad_json_t *j);

#endif /* OAD_JSON_H */
