/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#ifdef _WIN32

#define _CRT_RAND_S /* rand_s(): random numbers of the operating system */
#include <direct.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "oad_os.h"

#define WIDE_MAX 1200

static int widen(const char *s, wchar_t out[WIDE_MAX])
{
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, out, WIDE_MAX) > 0) {
        return 0;
    }
    errno = EINVAL;
    return -1;
}

FILE *oad_fopen(const char *path, const char *mode)
{
    wchar_t p[WIDE_MAX], m[WIDE_MAX];
    if (widen(path, p) != 0 || widen(mode, m) != 0) {
        return NULL;
    }
    if (mode[0] == 'w' && strchr(mode, 'b') == NULL) { /* the same bytes on every system: \n stays \n */
        size_t n = wcslen(m);
        m[n] = L'b';
        m[n + 1u] = L'\0';
    }
    return _wfopen(p, m);
}

int oad_mkdir(const char *path)
{
    wchar_t p[WIDE_MAX];
    return widen(path, p) != 0 ? -1 : _wmkdir(p);
}

FILE *oad_create_private(const char *path)
{
    return oad_fopen(path, "wx");
}

int oad_random(uint8_t *out, size_t n)
{
    size_t i;
    for (i = 0; i < n; i++) {
        unsigned v;
        if (rand_s(&v) != 0) {
            return -1;
        }
        out[i] = (uint8_t)(v >> 8);
    }
    return 0;
}

#else

#define _POSIX_C_SOURCE 200809L /* fdopen */
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "oad_os.h"

FILE *oad_fopen(const char *path, const char *mode)
{
    return fopen(path, mode);
}

int oad_mkdir(const char *path)
{
    return mkdir(path, 0777);
}

FILE *oad_create_private(const char *path)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR);
    FILE *fp = fd < 0 ? NULL : fdopen(fd, "w");
    if (fp == NULL && fd >= 0) {
        (void)close(fd);
    }
    return fp;
}

int oad_random(uint8_t *out, size_t n)
{
    FILE *fp = fopen("/dev/urandom", "rb");
    size_t got = fp != NULL ? fread(out, 1u, n, fp) : 0u;
    if (fp != NULL) {
        fclose(fp);
    }
    return got == n ? 0 : -1;
}

#endif
