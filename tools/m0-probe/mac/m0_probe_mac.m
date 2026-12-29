/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * m0-probe-mac: the M0 probe module (fw/) behind a CoreBluetooth peripheral, so the phone test
 * apps' "M0 throughput" screen can be tried with a Mac before any earphone runs the probe.
 * Throughput numbers from a Mac say nothing about an earphone. No Flash test (T5) here.
 * Usage: m0-probe-mac [--name NAME]; Ctrl-C to quit.
 */
#import <CoreBluetooth/CoreBluetooth.h>
#import <Foundation/Foundation.h>

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "m0_probe.h"

static m0_probe_t g_probe;

@interface ProbePeripheral : NSObject <CBPeripheralManagerDelegate>
@property(nonatomic, strong) CBPeripheralManager *manager;
@property(nonatomic, strong) CBMutableCharacteristic *data, *ctrl, *stat;
@property(nonatomic, strong) CBCentral *central;
@property(nonatomic, copy) NSString *name;
@end

static ProbePeripheral *g_self;

static uint64_t now_us(void *user)
{
    (void)user;
    return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000u;
}

static int notify(void *user, const uint8_t *d, size_t len)
{
    (void)user;
    if (g_self.central == nil) {
        return -1;
    }
    return [g_self.manager updateValue:[NSData dataWithBytes:d length:len]
                     forCharacteristic:g_self.data
                  onSubscribedCentrals:@[ g_self.central ]] ? 0 : -1;
}

@implementation ProbePeripheral

- (void)peripheralManagerDidUpdateState:(CBPeripheralManager *)pm
{
    if (pm.state != CBManagerStatePoweredOn) {
        printf("* Bluetooth not available\n");
        return;
    }
    CBUUID *svc = [CBUUID UUIDWithString:@"37dea0a0-2c6c-4ff2-9173-48e0abd0ea78"];
    self.data = [[CBMutableCharacteristic alloc]
        initWithType:[CBUUID UUIDWithString:@"37dea0a1-2c6c-4ff2-9173-48e0abd0ea78"]
          properties:CBCharacteristicPropertyNotify value:nil permissions:CBAttributePermissionsReadable];
    self.ctrl = [[CBMutableCharacteristic alloc]
        initWithType:[CBUUID UUIDWithString:@"37dea0a2-2c6c-4ff2-9173-48e0abd0ea78"]
          properties:CBCharacteristicPropertyWrite value:nil permissions:CBAttributePermissionsWriteable];
    self.stat = [[CBMutableCharacteristic alloc]
        initWithType:[CBUUID UUIDWithString:@"37dea0a3-2c6c-4ff2-9173-48e0abd0ea78"]
          properties:CBCharacteristicPropertyRead value:nil permissions:CBAttributePermissionsReadable];
    CBMutableService *s = [[CBMutableService alloc] initWithType:svc primary:YES];
    s.characteristics = @[ self.data, self.ctrl, self.stat ];
    [pm addService:s];
    [pm startAdvertising:@{CBAdvertisementDataServiceUUIDsKey : @[ svc ],
                           CBAdvertisementDataLocalNameKey : self.name}];
    printf("* Advertising %s\n", self.name.UTF8String);
}

- (void)peripheralManager:(CBPeripheralManager *)pm central:(CBCentral *)c
    didSubscribeToCharacteristic:(CBCharacteristic *)ch
{
    self.central = c;
    m0_probe_connected(&g_probe, (uint16_t)(c.maximumUpdateValueLength + 3));
    printf("* Connected, ATT MTU %lu\n", (unsigned long)c.maximumUpdateValueLength + 3);
}

- (void)peripheralManager:(CBPeripheralManager *)pm central:(CBCentral *)c
    didUnsubscribeFromCharacteristic:(CBCharacteristic *)ch
{
    self.central = nil;
    m0_probe_disconnected(&g_probe);
    printf("* Disconnected\n");
}

- (void)peripheralManager:(CBPeripheralManager *)pm didReceiveWriteRequests:(NSArray<CBATTRequest *> *)reqs
{
    for (CBATTRequest *r in reqs) {
        int rc = m0_probe_ctrl(&g_probe, r.value.bytes, r.value.length);
        printf("> CTRL %02x%s\n", r.value.length ? ((const uint8_t *)r.value.bytes)[0] : 0,
               rc == 0 ? "" : " (rejected)");
    }
    [pm respondToRequest:reqs.firstObject withResult:CBATTErrorSuccess];
}

- (void)peripheralManager:(CBPeripheralManager *)pm didReceiveReadRequest:(CBATTRequest *)r
{
    uint8_t v[M0_PROBE_STAT_LEN];
    m0_probe_stats(&g_probe, v);
    r.value = [NSData dataWithBytes:v + r.offset length:sizeof v - r.offset];
    [pm respondToRequest:r withResult:CBATTErrorSuccess];
}

- (void)peripheralManagerIsReadyToUpdateSubscribers:(CBPeripheralManager *)pm
{
    m0_probe_poll(&g_probe);
}

@end

int main(int argc, char **argv)
{
    @autoreleasepool {
        static const m0_probe_port_t port = {notify, now_us, NULL, NULL, 0, 0, 0, NULL, NULL};
        g_self = [ProbePeripheral new];
        g_self.name = argc >= 3 && strcmp(argv[1], "--name") == 0 ? @(argv[2]) : @"M0-PROBE-MAC";
        m0_probe_init(&g_probe, &port);
        g_self.manager = [[CBPeripheralManager alloc] initWithDelegate:g_self queue:dispatch_get_main_queue()];
        dispatch_source_t t = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_main_queue());
        dispatch_source_set_timer(t, DISPATCH_TIME_NOW, 2 * NSEC_PER_MSEC, NSEC_PER_MSEC);
        dispatch_source_set_event_handler(t, ^{ m0_probe_poll(&g_probe); });
        dispatch_resume(t);
        [[NSRunLoop mainRunLoop] run];
    }
    return 0;
}
