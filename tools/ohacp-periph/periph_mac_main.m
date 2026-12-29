/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ohacp-periph on macOS: options, the 10 ms tick and the console (stdin). */
#import "periph_mac.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void usage(void)
{
    printf("usage: ohacp-periph [--state FILE] [--spool-kib N] [--flash-kib N] [--call-kbps N] "
           "[--name NAME] [--tws] [--open]\n"
           "  --state FILE   bindings and identity (default ~/.ohacp-periph/state.bin)\n"
           "  --spool-kib N  RAM retention store in KiB, 0 = LIVE only (default 16, max 63)\n"
           "  --flash-kib N  simulated flash for offline recording (ARCHIVE), image FILE.flash\n"
           "                 next to the state file (default 0 = none)\n"
           "  --call-kbps N  LINK_BUDGET to declare (default 0 = not measured)\n"
           "  --name NAME    advertised name (default OHACP-EMU)\n"
           "  --tws          two earbuds: 'switch', 'lose' and 'return' on the console; the right\n"
           "                 one keeps its state in FILE.right\n"
           "  --open         no link encryption (debugging only; the spec requires it)\n");
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        static char state[1024];
        Emulator *emu = [Emulator new];
        periph_cfg_t cfg = {NULL, 16u * 1024u, 0, periph_mac_random, periph_mac_log, periph_mac_tx_ready, NULL, 0, NULL, 0, NULL};
        const char *home = getenv("HOME");
        emu.name = @"OHACP-EMU";
        emu.encrypted = YES;
        if (home != NULL) {
            snprintf(state, sizeof state, "%s/.ohacp-periph", home);
            mkdir(state, 0700);
            snprintf(state, sizeof state, "%s/.ohacp-periph/state.bin", home);
            cfg.state_path = state;
        }
        for (int i = 1; i < argc; i++) {
            const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
            if (strcmp(a, "--open") == 0) {
                emu.encrypted = NO;
            } else if (strcmp(a, "--tws") == 0) {
                g_paired = YES;
            } else if (strcmp(a, "--state") == 0 && v != NULL) {
                cfg.state_path = v, i++;
            } else if (strcmp(a, "--spool-kib") == 0 && v != NULL && atoi(v) >= 0 && atoi(v) <= 63) {
                cfg.spool_bytes = (uint16_t)(atoi(v) * 1024), i++;
            } else if (strcmp(a, "--call-kbps") == 0 && v != NULL && atoi(v) >= 0 && atoi(v) <= 65535) {
                cfg.call_kbps = (uint16_t)atoi(v), i++;
            } else if (strcmp(a, "--flash-kib") == 0 && v != NULL && atoi(v) >= 0 && atoi(v) <= 65536) {
                cfg.flash_kib = (uint32_t)atoi(v), i++;
            } else if (strcmp(a, "--name") == 0 && v != NULL) {
                emu.name = @(v), i++;
            } else {
                usage();
                return strcmp(a, "--help") == 0 ? 0 : 2;
            }
        }
        cfg.user = (__bridge void *)emu;
        if (cfg.flash_kib > 0u && cfg.state_path != NULL) {
            static char flash[1060];
            snprintf(flash, sizeof flash, "%s.flash", cfg.state_path);
            cfg.flash_path = flash;
        }
        if ((g_paired ? periph_pair_init(&g_pair, &cfg, periph_mac_now_ms())
                      : periph_init(&g_periph, &cfg, periph_mac_now_ms())) != 0) {
            return 1;
        }
        [emu start];

        dispatch_source_t timer =
            dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
        dispatch_source_set_timer(timer, DISPATCH_TIME_NOW, 10 * NSEC_PER_MSEC, NSEC_PER_MSEC);
        dispatch_source_set_event_handler(timer, ^{
          if (g_paired) {
              periph_pair_tick(&g_pair, periph_mac_now_ms());
              if (g_pair.dropped) {
                  g_pair.dropped = 0;
                  [emu roleSwitched];
              }
          } else {
              periph_tick(&g_periph, periph_mac_now_ms());
          }
          [emu pump];
        });
        dispatch_resume(timer);

        setvbuf(stdin, NULL, _IONBF, 0); /* lines that arrive together: one event each */
        dispatch_source_t input =
            dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, STDIN_FILENO, 0, dispatch_get_main_queue());
        dispatch_source_set_event_handler(input, ^{
          char line[PERIPH_LINE_MAX];
          if (fgets(line, sizeof line, stdin) == NULL) {
              dispatch_source_cancel(input); /* stdin closed: keep running without a console */
              return;
          }
          if (g_paired ? periph_pair_command(&g_pair, line, periph_mac_now_ms())
                       : periph_command(&g_periph, line, periph_mac_now_ms())) {
              exit(0);
          }
          [emu pump];
        });
        dispatch_resume(input);
        dispatch_main();
    }
}
