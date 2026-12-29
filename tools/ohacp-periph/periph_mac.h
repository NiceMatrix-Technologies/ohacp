/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ohacp-periph on macOS: the CoreBluetooth peripheral around the emulator core (periph_mac.m). */
#import <CoreBluetooth/CoreBluetooth.h>
#import <Foundation/Foundation.h>

#include "periph_pair.h"

/* The emulator core, one earphone or two earbuds (--tws); used only on the main queue. */
extern periph_t g_periph;
extern periph_pair_t g_pair;
extern BOOL g_paired;
/* What the phone is connected to, and the time on its clock. */
periph_t *periph_mac_ear(void);
uint32_t periph_mac_ear_ms(void);

uint32_t periph_mac_now_ms(void);
void periph_mac_random(void *user, uint8_t *out, size_t n);
void periph_mac_log(void *user, const char *line);
/* periph_cfg_t.tx_ready for an Emulator passed as user. */
void periph_mac_tx_ready(void *user);

@interface Emulator : NSObject <CBPeripheralManagerDelegate>
@property(nonatomic, strong) CBPeripheralManager *manager;
@property(nonatomic, strong) CBMutableCharacteristic *info;
@property(nonatomic, strong) CBMutableCharacteristic *rx;
@property(nonatomic, strong) CBMutableCharacteristic *tx;
@property(nonatomic, strong) CBCentral *central;
@property(nonatomic, strong) NSData *pending;
@property(nonatomic, copy) NSString *name;
@property(nonatomic) BOOL encrypted;
@property(nonatomic) BOOL pumpScheduled;
- (void)start;
- (void)pump;
- (void)schedulePump;
/* An earbud role switch ended the phone's link; the new primary appears a moment later. macOS cannot
 * drop a central, so the service goes away and comes back: the phone sets it up from the start. */
- (void)roleSwitched;
@end
