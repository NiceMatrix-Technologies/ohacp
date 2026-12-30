/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Pieces of the answers to the desktop app (oad_app.h). */
#ifndef OAD_APP_JSON_H
#define OAD_APP_JSON_H

#include "oad_json.h"

/* The whole answer when something went wrong. */
char *oad_app_failed(const char *stage, const char *detail);
/* Two numbers as a list. */
void oad_app_pair(oad_json_t *j, const char *key, double lo, double hi);

#endif /* OAD_APP_JSON_H */
