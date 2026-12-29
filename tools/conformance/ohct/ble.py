# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""A real earphone over Bluetooth LE through the bleak package (macOS, Windows, Linux). The tests are
synchronous: bleak runs in an event loop of its own thread, notifications wait in a queue."""
import asyncio
import concurrent.futures
import queue
import sys
import threading
import time

from .registry import UUID
from .transport import Transport

TEXT = {
    "en": {"search": "Looking for an earphone that offers the OHACP service ...", "found": "Connected to {}, ATT MTU {}",
           "none": "No earphone with the OHACP service found. Is it on, out of its case and not connected to another OHACP app?",
           "pair": "Accept the pairing request of the operating system if one appears."},
    "zh": {"search": "正在寻找提供 OHACP 服务的耳机……", "found": "已连接 {}，ATT MTU {}",
           "none": "没有找到提供 OHACP 服务的耳机。请确认耳机已开机、已出盒，并且没有被其他 OHACP App 连接。",
           "pair": "如果系统弹出配对请求，请接受。"},
}
REQUIRED = {"INFO": {"read"}, "RX": {"write"}, "TX": {"notify"}}


def versions():
    """The version of bleak and the system's Bluetooth interface that it uses here."""
    from importlib.metadata import version

    from bleak.backends.client import get_platform_client_backend_type
    from bleak.backends.scanner import get_platform_scanner_backend_type
    get_platform_client_backend_type()
    return f"bleak {version('bleak')}, {get_platform_scanner_backend_type()[1]}"


class BleTransport(Transport):
    jitter_ms = 60

    def __init__(self, address=None, lang="en", bleak=None, say=print):
        if bleak is None:
            try:
                import bleak
            except ImportError:
                sys.exit("--ble needs the bleak package: python3 -m pip install bleak")
        self.bleak, self.address, self.text, self.say = bleak, address, TEXT[lang], say
        self.client = self.rx = None
        self.packets, self.lost = queue.Queue(), threading.Event()
        self.first, self.closing, self.start = True, False, time.monotonic()
        self.loop = asyncio.new_event_loop()
        self.thread = threading.Thread(target=self.loop.run_forever, daemon=True)
        self.thread.start()

    def _do(self, coroutine, seconds):
        """Runs a coroutine in the Bluetooth thread."""
        future = asyncio.run_coroutine_threadsafe(coroutine, self.loop)
        try:
            return future.result(seconds)
        except concurrent.futures.TimeoutError:
            future.cancel()
            raise RuntimeError(f"Bluetooth did not answer within {seconds} s") from None

    # ---- connection ----

    def connect(self):
        if self.first:
            self.say(self.text["search"])
        self._do(self._connect(60 if self.first else 40), 180)
        if self.first:
            self.say(self.text["found"].format(self.client.address, self.mtu))
        self.first = False

    async def _connect(self, seconds):
        scanner = self.bleak.BleakScanner
        service = UUID["SERVICE"]

        def wanted(device, advertisement):
            if self.address:
                return device.address.lower() == self.address.lower()
            return service in [u.lower() for u in advertisement.service_uuids]
        end = time.monotonic() + seconds
        while True:             # after a role switch or a restart the earphone needs a moment
            device = await scanner.find_device_by_filter(wanted, timeout=max(1, end - time.monotonic()), service_uuids=[service])
            if device is None:
                raise RuntimeError(self.text["none"])
            self.address = device.address
            while not self.packets.empty():
                self.packets.get_nowait()
            self.lost.clear()
            self.closing = False
            client = self.bleak.BleakClient(device, disconnected_callback=self._disconnected)
            try:
                await client.connect()
                await self._open(client)
                return
            except self.bleak.exc.BleakError:
                if time.monotonic() >= end:
                    raise
                await asyncio.sleep(1)

    async def _open(self, client):
        """Checks the service (spec 2.1), pairs and subscribes."""
        service = client.services.get_service(UUID["SERVICE"])
        found = {name: service and service.get_characteristic(UUID[name]) for name in REQUIRED}
        for name, properties in REQUIRED.items():
            if not found[name] or not properties <= set(found[name].properties):
                raise RuntimeError(f"characteristic {name} is missing or lacks {' / '.join(sorted(properties))} (spec 2.1)")
        if self.first:
            self.say(self.text["pair"])
            if sys.platform != "darwin":        # macOS pairs by itself on the first access
                await client.pair()
        self.value = bytes(await client.read_gatt_char(found["INFO"]))
        await client.start_notify(found["TX"], lambda sender, data: self.packets.put(bytes(data)))
        self.client, self.rx = client, found["RX"]

    def _disconnected(self, client):
        if not self.closing:
            self.lost.set()

    def disconnect(self):
        self.closing = True
        if self.client and self.client.is_connected:
            self._do(self.client.disconnect(), 30)

    def dropped(self):
        if self.lost.is_set() and self.packets.empty():
            self.lost.clear()
            return True
        return False

    @property
    def mtu(self):
        return max(23, self.rx.max_write_without_response_size + 3) if self.rx else 23

    # ---- data ----

    def info(self):
        async def read():
            return bytes(await self.client.read_gatt_char(UUID["INFO"]))
        if self.client.is_connected:
            self.value = self._do(read(), 10)
        return self.value

    def write(self, pkt):
        if not self.client.is_connected:
            return                              # dropped() reports it
        try:
            self._do(self.client.write_gatt_char(self.rx, pkt, response=True), 10)
        except self.bleak.exc.BleakError:
            if self.client.is_connected:        # refused by the device, for example an empty packet
                self.say(f"    write of {len(pkt)} bytes refused")

    def poll(self, ms):
        out = []
        try:
            out.append(self.packets.get(timeout=ms / 1000) if ms else self.packets.get_nowait())
            while True:
                out.append(self.packets.get_nowait())
        except queue.Empty:
            return out

    def now(self):
        return int((time.monotonic() - self.start) * 1000)

    def close(self):
        try:
            self.disconnect()
        finally:
            self.loop.call_soon_threadsafe(self.loop.stop)
            self.thread.join(5)
            self.loop.close()
