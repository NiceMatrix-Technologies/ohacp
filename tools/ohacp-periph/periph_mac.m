/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * ohacp-periph on macOS: a CoreBluetooth peripheral serving the OHACP GATT service (Info, RX, TX)
 * around the portable emulator core. Everything runs on the main queue, so the core is never
 * entered concurrently. Options, timer and console: periph_mac_main.m.
 */
#import "periph_mac.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "ohacp/ohacp_registry.h"

#define NEW_PRIMARY_MS 300

periph_t g_periph;
periph_pair_t g_pair;
BOOL g_paired;

periph_t *periph_mac_ear(void)
{
    return g_paired ? periph_pair_primary(&g_pair) : &g_periph;
}

uint32_t periph_mac_ear_ms(void)
{
    uint32_t now = periph_mac_now_ms();
    return g_paired ? periph_pair_clock(&g_pair, now) : now;
}

uint32_t periph_mac_now_ms(void)
{
    return (uint32_t)(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000u);
}

void periph_mac_random(void *user, uint8_t *out, size_t n)
{
    (void)user;
    arc4random_buf(out, n);
}

void periph_mac_log(void *user, const char *line)
{
    (void)user;
    printf("%s\n", line);
    fflush(stdout);
}

void periph_mac_tx_ready(void *user)
{
    [(__bridge Emulator *)user schedulePump];
}

@implementation Emulator

- (void)start
{
    self.manager = [[CBPeripheralManager alloc] initWithDelegate:self queue:dispatch_get_main_queue()];
}

- (void)peripheralManagerDidUpdateState:(CBPeripheralManager *)pm
{
    if (pm.state != CBManagerStatePoweredOn) {
        periph_mac_log(NULL, pm.state == CBManagerStateUnauthorized
                         ? "! Bluetooth permission denied (System Settings > Privacy > Bluetooth)"
                         : "* Bluetooth not available (off or resetting)");
        [self dropCentral];
        return;
    }
    [self publish];
}

- (void)roleSwitched
{
    self.central = nil;
    self.pending = nil;
    [self.manager stopAdvertising];
    [self.manager removeAllServices];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NEW_PRIMARY_MS * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
      if (self.manager.state == CBManagerStatePoweredOn) {
          [self publish];
      }
    });
}

- (void)publish
{
    CBPeripheralManager *pm = self.manager;
    CBAttributePermissions rp = self.encrypted ? CBAttributePermissionsReadEncryptionRequired
                                               : CBAttributePermissionsReadable;
    CBAttributePermissions wp = self.encrypted ? CBAttributePermissionsWriteEncryptionRequired
                                               : CBAttributePermissionsWriteable;
    self.info = [[CBMutableCharacteristic alloc]
        initWithType:[CBUUID UUIDWithString:@OHACP_UUID_INFO_STR]
          properties:CBCharacteristicPropertyRead value:nil permissions:rp];
    self.rx = [[CBMutableCharacteristic alloc]
        initWithType:[CBUUID UUIDWithString:@OHACP_UUID_RX_STR]
          properties:CBCharacteristicPropertyWrite | CBCharacteristicPropertyWriteWithoutResponse
               value:nil permissions:wp];
    self.tx = [[CBMutableCharacteristic alloc]
        initWithType:[CBUUID UUIDWithString:@OHACP_UUID_TX_STR]
          properties:self.encrypted ? CBCharacteristicPropertyNotifyEncryptionRequired
                                    : CBCharacteristicPropertyNotify
               value:nil permissions:rp];
    CBMutableService *svc =
        [[CBMutableService alloc] initWithType:[CBUUID UUIDWithString:@OHACP_UUID_SERVICE_STR]
                                       primary:YES];
    svc.characteristics = @[ self.info, self.rx, self.tx ];
    [pm removeAllServices];
    [pm addService:svc];
}

- (void)peripheralManager:(CBPeripheralManager *)pm didAddService:(CBService *)s error:(NSError *)e
{
    if (e != nil) {
        printf("! Cannot add the GATT service: %s\n", e.localizedDescription.UTF8String);
        exit(1);
    }
    [pm startAdvertising:@{
        CBAdvertisementDataLocalNameKey : self.name,
        CBAdvertisementDataServiceUUIDsKey : @[ s.UUID ]
    }];
    printf("* Advertising \"%s\" (%s), link encryption %s. Type 'help' for commands.\n",
           self.name.UTF8String, OHACP_UUID_SERVICE_STR, self.encrypted ? "required" : "off");
    fflush(stdout);
}

- (void)linkUp:(CBCentral *)c
{
    if (self.central != nil) {
        return;
    }
    self.central = c;
    periph_link_up(periph_mac_ear(), (uint16_t)(c.maximumUpdateValueLength + 3), periph_mac_ear_ms());
}

- (void)dropCentral
{
    self.central = nil;
    self.pending = nil;
    periph_link_down(periph_mac_ear(), periph_mac_ear_ms());
}

- (void)peripheralManager:(CBPeripheralManager *)pm
                       central:(CBCentral *)c
    didSubscribeToCharacteristic:(CBCharacteristic *)ch
{
    if (self.central != nil && ![self.central.identifier isEqual:c.identifier]) {
        periph_mac_log(NULL, "! A second central subscribed; the emulator serves one link at a time");
        return;
    }
    [self linkUp:c];
    [self pump];
}

- (void)peripheralManager:(CBPeripheralManager *)pm
                           central:(CBCentral *)c
    didUnsubscribeFromCharacteristic:(CBCharacteristic *)ch
{
    if ([self.central.identifier isEqual:c.identifier]) {
        [self dropCentral];
    }
}

- (void)peripheralManager:(CBPeripheralManager *)pm didReceiveReadRequest:(CBATTRequest *)req
{
    uint8_t info[OHACP_INFO_LEN];
    if (![req.characteristic.UUID isEqual:self.info.UUID]) {
        [pm respondToRequest:req withResult:CBATTErrorReadNotPermitted];
        return;
    }
    if (req.offset > OHACP_INFO_LEN) {
        [pm respondToRequest:req withResult:CBATTErrorInvalidOffset];
        return;
    }
    periph_info(periph_mac_ear(), info);
    req.value = [NSData dataWithBytes:info + req.offset length:OHACP_INFO_LEN - req.offset];
    [pm respondToRequest:req withResult:CBATTErrorSuccess];
}

- (void)peripheralManager:(CBPeripheralManager *)pm
    didReceiveWriteRequests:(NSArray<CBATTRequest *> *)reqs
{
    for (CBATTRequest *r in reqs) {
        if (![r.characteristic.UUID isEqual:self.rx.UUID] || r.offset != 0) {
            [pm respondToRequest:reqs.firstObject withResult:CBATTErrorWriteNotPermitted];
            return;
        }
    }
    for (CBATTRequest *r in reqs) {
        [self linkUp:r.central]; /* a write before the subscription also opens the link */
        if ([self.central.identifier isEqual:r.central.identifier]) {
            periph_rx(periph_mac_ear(), r.value.bytes, r.value.length, periph_mac_ear_ms());
        }
    }
    [pm respondToRequest:reqs.firstObject withResult:CBATTErrorSuccess];
    [self pump];
}

- (void)peripheralManagerIsReadyToUpdateSubscribers:(CBPeripheralManager *)pm
{
    [self pump];
}

- (void)schedulePump
{
    if (!self.pumpScheduled) {
        self.pumpScheduled = YES;
        dispatch_async(dispatch_get_main_queue(), ^{
          self.pumpScheduled = NO;
          [self pump];
        });
    }
}

/* Sends notifications until the stack's queue is full (resumed by ...ReadyToUpdateSubscribers). */
- (void)pump
{
    uint8_t pkt[600];
    while (self.central != nil) {
        if (self.pending == nil) {
            size_t n = periph_tx_next(periph_mac_ear(), pkt, sizeof pkt, periph_mac_ear_ms());
            if (n == 0) {
                return;
            }
            self.pending = [NSData dataWithBytes:pkt length:n];
        }
        if (![self.manager updateValue:self.pending forCharacteristic:self.tx
                     onSubscribedCentrals:@[ self.central ]]) {
            return;
        }
        self.pending = nil;
    }
}

@end
