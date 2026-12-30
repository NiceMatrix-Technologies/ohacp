/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Files of the Designer: hashes, recordings, project.ini, measurements, design folders. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "oad_io.h"
#include "ohacp_test.h"
#include "plant.h"

#define DIR "oad_test_files"

static oad_project_t p;
static char err[OAD_ERR_MAX];

static void put(const char *path, const void *data, size_t n)
{
    FILE *fp = fopen(path, "wb");
    CHECK(fp != NULL);
    if (fp != NULL) {
        CHECK(fwrite(data, 1u, n, fp) == n);
        CHECK(fclose(fp) == 0);
    }
}

static void test_sha256(void)
{
    static char a[1000];
    oad_sha256_t s;
    char hex[65];
    unsigned i;
    oad_sha256_init(&s);
    oad_sha256_hex(&s, hex);
    CHECK(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0);
    oad_sha256_init(&s);
    oad_sha256_add(&s, "abc", 3u);
    oad_sha256_hex(&s, hex);
    CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
    oad_sha256_init(&s); /* 56 bytes: the length needs a block of its own */
    oad_sha256_add(&s, "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56u);
    oad_sha256_hex(&s, hex);
    CHECK(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0);
    memset(a, 'a', sizeof a);
    oad_sha256_init(&s);
    for (i = 0; i < 1000u; i++) {
        oad_sha256_add(&s, a, sizeof a);
    }
    oad_sha256_hex(&s, hex);
    CHECK(strcmp(hex, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0);
    CHECK(oad_sha256_file(DIR "/none", hex) != 0);
}

/* A WAV file of two frames: (0.5, -0.5), (-1.0, 0.25). */
static size_t wav(uint8_t *o, unsigned bits, unsigned channels, unsigned tag)
{
    static const double v[4] = {0.5, -0.5, -1.0, 0.25};
    unsigned bytes = bits / 8u, i, b;
    uint32_t data = 4u * bytes;
    size_t n = 0;
    memset(o, 0, 128);
    memcpy(o, "RIFF....WAVELIST", 16);
    o[16] = 3u; /* an odd chunk before the format: padded to even */
    n = 20u + 4u;
    memcpy(o + n, "fmt ", 4);
    o[n + 4u] = 16u;
    o[n + 8u] = (uint8_t)tag;
    o[n + 10u] = (uint8_t)channels;
    o[n + 12u] = 0x80u; /* 48000 */
    o[n + 13u] = 0xBBu;
    o[n + 20u] = (uint8_t)(channels * bytes);
    o[n + 22u] = (uint8_t)bits;
    n += 24u;
    memcpy(o + n, "data", 4);
    o[n + 4u] = (uint8_t)data;
    n += 8u;
    for (i = 0; i < 4u; i++) {
        int32_t s = (int32_t)(v[i] * 2147483648.0);
        for (b = 0; b < bytes; b++) {
            o[n++] = (uint8_t)((uint32_t)s >> (32u - bits + 8u * b));
        }
    }
    return n;
}

static void test_wav(void)
{
    static const unsigned bits[3] = {16u, 24u, 32u};
    uint8_t f[128];
    double *x, *y;
    size_t n, len;
    uint32_t rate = 0;
    unsigned i;
    for (i = 0; i < 3u; i++) {
        len = wav(f, bits[i], 2u, 1u);
        put(DIR "/a.wav", f, len);
        CHECK(oad_wav_load(DIR "/a.wav", &x, &y, &n, &rate, err) == 0);
        CHECK(n == 2u && rate == 48000u);
        if (n == 2u) {
            CHECK(x[0] == 0.5 && y[0] == -0.5 && x[1] == -1.0 && y[1] == 0.25);
        }
        free(x);
        free(y);
        put(DIR "/a.wav", f, len - 1u); /* cut off */
        CHECK(oad_wav_load(DIR "/a.wav", &x, &y, &n, &rate, err) != 0 && x == NULL && y == NULL);
    }
    len = wav(f, 16u, 1u, 1u);
    put(DIR "/a.wav", f, len);
    CHECK(oad_wav_load(DIR "/a.wav", &x, &y, &n, &rate, err) != 0); /* one channel */
    CHECK(oad_wav_load_mono(DIR "/a.wav", &x, &n, &rate, err) == 0 && n == 4u && x[1] == -0.5 && x[3] == 0.25);
    free(x);
    len = wav(f, 24u, 2u, 3u);
    put(DIR "/a.wav", f, len);
    CHECK(oad_wav_load(DIR "/a.wav", &x, &y, &n, &rate, err) != 0); /* floating point has 32 bits */
    put(DIR "/a.wav", "RIFF", 4u);
    CHECK(oad_wav_load(DIR "/a.wav", &x, &y, &n, &rate, err) != 0);
    CHECK(remove(DIR "/a.wav") == 0);
}

static int project(const char *text)
{
    put(DIR "/project.ini", text, strlen(text));
    return oad_project_load(DIR, &p, err);
}

static void test_project(void)
{
    static const char *const bad[] = {
        "rate_hz = 48000\n",                                    /* no name */
        "name = A\n",                                           /* no rate */
        "name = A\nrate_hz = 48000\nff_section = 6\n",          /* unknown key */
        "name = A\nrate_hz = 48000\nrate_hz = 48000\n",         /* twice */
        "name = A\nrate_hz = 48000 Hz\n",                       /* text after the number */
        "name = A\nrate_hz = nan\n",
        "name = A\nrate_hz = 48000\nff_sections = 7\n",
        "name = A\nrate_hz = 48000\nff_sections = 2.5\n",
        "name = A\nrate_hz = 48000\nff_band_hz = 100\n",        /* one number */
        "name = A\nrate_hz = 48000\nff_band_hz = 900 100\n",    /* empty band */
        "name = A\nrate_hz = 16000\n",                          /* grid above the Nyquist limit */
        "name = A\nrate_hz = 48000\nff_sections = 0\n",         /* nothing to design */
        "name = A\nrate_hz = 48000\nmusic_sections = 2\n",      /* music without feedback */
        "name = A\nrate_hz = 48000\nphase_margin_deg = 20\n",   /* below the safe minimum */
        "name = A\nrate_hz = 48000\ngain_margin_db = 3\n",
        "name = A\nrate_hz = 48000\nlevel = a 1.1 1\n",
        "name = A\nrate_hz = 48000\nlevel = a 0 0\n",
        "name = A\nrate_hz = 48000\nlevel = a 1\n",
        "name = A */ int x; /*\nrate_hz = 48000\n",             /* would end the comment of the header */
        "name = A\nid = a-b\nrate_hz = 48000\n",
        "name = \xe8\x80\xb3\xe6\x9c\xba\nrate_hz = 48000\n",   /* no latin letter: needs an id */
        "name = A\nrate_hz = 48000\nside = l\n",
        "name = A\nrate_hz = 48000\nchip = a|b\n",             /* would break the table of the report */
        "name = A\nrate_hz = 48000\nside = left\nside = left\n",
        "name = A\nrate_hz = 48000\npass_boost_db = -1\n",
        "name\n"};
    size_t i;
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        err[0] = '\0';
        CHECK(project(bad[i]) != 0);
        CHECK(err[0] != '\0');
    }
    CHECK(project("# comment\n\n  name = NM-Buds (L) \r\nrate_hz = 48000\r\n") == 0);
    CHECK(strcmp(p.name, "NM-Buds (L)") == 0 && strcmp(p.id, "nm_buds_l") == 0);
    CHECK(p.levels == 1u && p.level[0].ff_gain == 1.0 && p.opts.ff_sections == 6u && p.opts.fb_sections == 0u);
    CHECK(project("name = \xe8\x80\xb3\xe6\x9c\xba\nid = ear_1\nrate_hz = 48000\nlevel = a 1 0.5\nlevel = b 0 1") == 0);
    CHECK(strcmp(p.id, "ear_1") == 0 && p.levels == 2u && p.level[1].fb_gain == 1.0);
    CHECK(p.pass_reduction_db == 15.0 && p.pass_boost_db == 3.0 && p.pass_noise_dba == 2.0 && p.side[0] == '\0');
    CHECK(project("name = A\nrate_hz = 48000\nside = left\nchip = X1 rev 2\nmics =\npass_reduction_db = 20\n") == 0);
    CHECK(strcmp(p.side, "left") == 0 && strcmp(p.chip, "X1 rev 2") == 0 && p.mics[0] == '\0' && p.pass_reduction_db == 20.0);
}

/* The example of README.md, comments included. */
static void test_readme_example(void)
{
    static const char ini[] =
        "name = NM-Buds L            # 型号；头文件里的标识符由它生成，也可以另写 id = nm_buds_l\n"
        "rate_hz = 48000             # 低延迟通路的采样率\n"
        "ff_sections = 6             # 前馈级数，0–6\n"
        "ff_band_hz = 80 2000\n"
        "fb_sections = 4             # 反馈级数，0 = 不用反馈（默认）\n"
        "fb_band_hz = 80 800\n"
        "music_sections = 3          # 音乐补偿级数，需要反馈\n"
        "transparency_sections = 5   # 通透级数，0 = 不做（默认）\n"
        "transparency_band_hz = 100 6000\n"
        "phase_margin_deg = 30       # 每次佩戴都要满足；不能低于 30 度和 6 dB\n"
        "gain_margin_db = 6\n"
        "outside_gain_db = 6         # 频段外的增益最多比频段内高多少\n"
        "out_limit_dbfs = -6\n"
        "level = strong 1.0 1.0      # 档位：名称、前馈增益、反馈增益；第一行是 1 档（默认档）\n"
        "level = medium 0.6 0.6\n";
    CHECK(project(ini) == 0);
    CHECK(strcmp(p.name, "NM-Buds L") == 0 && strcmp(p.id, "nm_buds_l") == 0);
    CHECK(p.opts.ff_sections == 6u && p.opts.ff_lo == 80.0 && p.opts.ff_hi == 2000.0);
    CHECK(p.opts.fb_sections == 4u && p.opts.mus_sections == 3u && p.tr_sections == 5u && p.tr_hi == 6000.0);
    CHECK(p.opts.outside_db == 6.0 && p.out_limit_dbfs == -6.0 && p.levels == 2u);
    CHECK(strcmp(p.level[1].name, "medium") == 0 && p.level[1].ff_gain == 0.6);
}

static void save_path(const char *name, const oad_frd_t *h, const oad_grid_t *g)
{
    char path[64];
    (void)snprintf(path, sizeof path, DIR "/measurements/%s", name);
    CHECK(oad_frd_save_csv(path, g, h) == 0);
}

static void test_measurements(void)
{
    static const char head[] = "freq_hz,re,im\n20,1,0\n";
    static oad_grid_t g, narrow;
    static oad_frd_t h, n;
    path_t pr, pe, ps;
    char before[65], after[65];
    CHECK(project("name = A\nrate_hz = 48000\n") == 0);
    CHECK(oad_project_measurements(DIR, &p, err) != 0); /* nothing measured */
    CHECK(oad_grid_init(&g, PLANT_RATE, 20.0, 20000.0, 384u) == 0);
    CHECK(oad_grid_init(&narrow, PLANT_RATE, 100.0, 5000.0, 384u) == 0);
    plant_fitting(0u, &pr, &pe, &ps);
    plant_frd(&ps, &g, &h);
    plant_frd(&ps, &narrow, &n);
    save_path("R1.csv", &h, &g);
    CHECK(oad_project_measurements(DIR, &p, err) != 0); /* no S1 */
    save_path("S1.csv", &h, &g);
    CHECK(oad_project_measurements(DIR, &p, err) == 0 && p.fittings == 1u && p.files == 2u);
    memcpy(before, p.data_sha256, sizeof before);
    save_path("R3.csv", &h, &g);
    save_path("S3.csv", &h, &g);
    CHECK(oad_project_measurements(DIR, &p, err) != 0); /* fitting 2 is missing */
    CHECK(remove(DIR "/measurements/R3.csv") == 0 && remove(DIR "/measurements/S3.csv") == 0);
    save_path("S1.csv", &n, &narrow);
    CHECK(oad_project_measurements(DIR, &p, err) != 0); /* does not cover the grid */
    put(DIR "/measurements/S1.csv", "freq_hz,re,im\n10,1,0\n30,1\n30000,1,0\n", 37u);
    CHECK(oad_project_measurements(DIR, &p, err) != 0); /* a damaged line */
    put(DIR "/measurements/S1.csv", "freq_hz,re,im\n10,1,0\n30,nan,0\n30000,1,0\n", 41u);
    CHECK(oad_project_measurements(DIR, &p, err) != 0);
    put(DIR "/measurements/S1.csv", head, sizeof head - 1u);
    CHECK(oad_project_measurements(DIR, &p, err) != 0);
    put(DIR "/measurements/S1.csv", "10,1,0\n30,1,0\n30000,1,0\n", 25u);
    CHECK(oad_project_measurements(DIR, &p, err) == 0);
    memcpy(after, p.data_sha256, sizeof after);
    CHECK(strcmp(before, after) != 0); /* other data, other hash */
}

static int there(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

static void test_design_folders(void)
{
    static oad_result_t r;
    CHECK(project("name = A\nrate_hz = 48000\n") == 0);
    CHECK(oad_project_measurements(DIR, &p, err) == 0);
    memset(&r, 0, sizeof r);
    CHECK(oad_export(DIR, &p, &r, err) == 1);
    CHECK(oad_export(DIR, &p, &r, err) == 2);
    CHECK(there(DIR "/designs/2/anc_a.h") && there(DIR "/designs/2/report.md") &&
          there(DIR "/designs/2/prediction.csv") && there(DIR "/designs/2/project.ini"));
    CHECK(system("rm -rf " DIR "/designs/1") == 0);
    CHECK(oad_export(DIR, &p, &r, err) == 3); /* a number is not used again */
}

static void test_params(void)
{
    static oad_grid_t g;
    static oad_frd_t r, s;
    static oad_params_t out;
    oad_design_opts_t o = {6u, 0u, 0u, 100.0, 1500.0, 80.0, 800.0, 30.0, 6.0, 20.0, 6.0, 3.0};
    oad_level_t full = {"full", 1.0, 1.0}, half = {"half", 1.0, 0.25};
    oad_cascade_t fb;
    path_t pr, pe, ps;
    CHECK(oad_grid_init(&g, PLANT_RATE, 20.0, 20000.0, 384u) == 0);
    plant_fitting(0u, &pr, &pe, &ps);
    plant_frd(&pe, &g, &r);
    plant_frd(&ps, &g, &s);
    memset(&fb, 0, sizeof fb);
    fb.n = 1u;
    fb.s[0] = plant_lp(2000.0, 0.7071);
    fb.s[0].b0 *= -1.5; /* too much feedback: misses the margins at full gain, keeps them at a quarter */
    fb.s[0].b1 *= -1.5;
    fb.s[0].b2 *= -1.5;
    CHECK(oad_params_build(&g, &r, &s, 1u, NULL, &fb, NULL, &full, 32767, &o, &out) != 0);
    CHECK(oad_params_build(&g, &r, &s, 1u, NULL, &fb, NULL, &half, 32767, &o, &out) == 0);
    CHECK(out.p.nfb == 1u && out.p.fb_gain == 8192 && out.worst.gain_margin_db >= 6.0);
    CHECK(oad_params_build(&g, &r, &s, 1u, NULL, NULL, NULL, &full, 32767, &o, &out) != 0); /* no filter */
    CHECK(oad_params_build(&g, &r, &s, 1u, NULL, &fb, NULL, &half, 0, &o, &out) != 0);      /* no limit */
}

int main(void)
{
    CHECK(system("rm -rf " DIR) == 0);
    CHECK(mkdir(DIR, 0777) == 0 && mkdir(DIR "/measurements", 0777) == 0);
    test_sha256();
    test_wav();
    test_project();
    test_readme_example();
    test_measurements();
    test_design_folders();
    test_params();
    CHECK(system("rm -rf " DIR) == 0);
    return ohacp_test_report("openanc-designer files");
}
