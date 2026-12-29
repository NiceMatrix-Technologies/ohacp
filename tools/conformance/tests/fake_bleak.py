# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""The part of the bleak package that ohct/ble.py uses, in front of the emulated earphone, in real time."""
import asyncio
import threading
import time
import types

from ohct.registry import UUID
from ohct.transport import PipeTransport


class BleakError(Exception):
    pass


class Characteristic:
    max_write_without_response_size = 182

    def __init__(self, name, *properties):
        self.name, self.properties = name, list(properties)


CHARACTERISTICS = {UUID["INFO"]: Characteristic("INFO", "read"), UUID["TX"]: Characteristic("TX", "notify"),
                   UUID["RX"]: Characteristic("RX", "write", "write-without-response")}


def make(command):
    """A module look-alike; .device is the PipeTransport, for the console of the emulator."""
    device = PipeTransport(command, 185)
    ask, one_at_a_time = device._ask, threading.Lock()

    def in_turn(line):
        """The console is used from the thread of the tests, everything else from the one of bleak."""
        with one_at_a_time:
            return ask(line)
    device._ask = in_turn
    last = [time.monotonic()]       # the device clock follows real time, also without a connection

    def catch_up():
        """Lets the time pass that went by; returns what the device sent."""
        passed, out = int((time.monotonic() - last[0]) * 1000), []
        last[0] += passed / 1000
        end = device.now() + passed
        while device.now() < end:
            out += device.poll(end - device.now())
        return out

    class BleakScanner:
        @staticmethod
        async def find_device_by_filter(wanted, timeout=10.0, service_uuids=None):
            found = types.SimpleNamespace(address="AA:BB", name="emulator")
            return found if wanted(found, types.SimpleNamespace(service_uuids=[UUID["SERVICE"].upper()])) else None

    class BleakClient:
        def __init__(self, found, disconnected_callback=None):
            self.address, self.gone, self.is_connected = found.address, disconnected_callback, False
            self.services = types.SimpleNamespace(get_service=lambda u: types.SimpleNamespace(
                get_characteristic=CHARACTERISTICS.get) if u == UUID["SERVICE"] else None)

        async def connect(self):
            catch_up()
            device.connect()
            self.is_connected = True

        async def pair(self):
            pass

        async def disconnect(self):
            self.is_connected = False
            self.task.cancel()
            device.disconnect()
            self.gone(self)

        async def read_gatt_char(self, characteristic):
            return bytearray(device.info())

        async def write_gatt_char(self, characteristic, data, response=False):
            assert characteristic.name == "RX" and response and len(data) <= 182
            if not data:
                raise BleakError("empty value")
            device.write(bytes(data))

        async def start_notify(self, characteristic, callback):
            assert characteristic.name == "TX"
            self.task = asyncio.create_task(self._run(callback))

        async def _run(self, callback):
            while True:
                await asyncio.sleep(0.01)
                for p in catch_up():
                    callback(characteristic_tx, bytearray(p))
    characteristic_tx = CHARACTERISTICS[UUID["TX"]]
    return types.SimpleNamespace(BleakScanner=BleakScanner, BleakClient=BleakClient, device=device,
                                 exc=types.SimpleNamespace(BleakError=BleakError))
