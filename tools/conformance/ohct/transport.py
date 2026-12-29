# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""How link packets reach the device. PipeTransport runs a device simulation as a child process with
simulated time; ohct/ble.py talks to a real earphone."""
import subprocess


class Transport:
    simulated = False
    mtu = 23
    jitter_ms = 0           # how far arrival times may be off

    def connect(self):
        """Connects and subscribes to TX."""

    def disconnect(self):
        pass

    def dropped(self):
        """1 once when the device ended the link."""
        return False

    def info(self):
        """Value of the Info characteristic."""

    def write(self, pkt):
        """Writes one link packet to RX with response."""

    def poll(self, ms):
        """Lets up to ms pass; returns the packets notified on TX meanwhile, as soon as there are any."""

    def now(self):
        """Milliseconds."""

    def console(self, line):
        """Simulated devices only: a console command (the wearer's button, the phone call)."""

    def close(self):
        pass


class PipeTransport(Transport):
    """Line protocol of tools/ohacp-periph/pipe (its header describes the format)."""
    simulated = True

    def __init__(self, command, mtu=247, log=None, faults=None):
        self.mtu, self.log, self.faults = mtu, log, faults
        self._now, self._dropped, self._up = 0, False, False
        self._child = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)

    def _ask(self, line):
        """Sends a line; returns the packets of the answer."""
        try:
            self._child.stdin.write(line + "\n")
            self._child.stdin.flush()
        except BrokenPipeError:
            raise RuntimeError(f"the device simulation ended (exit code {self._child.wait()})") from None
        packets, self._info = [], None
        while True:
            got = self._child.stdout.readline()
            if not got:
                raise RuntimeError(f"the device simulation ended (exit code {self._child.wait()})")
            word, _, rest = got.rstrip("\n").partition(" ")
            if word == ".":
                self._now += int(rest or 0)
                return packets
            if word == "tx":
                packets.append(bytes.fromhex(rest))
            elif word == "info":
                self._info = bytes.fromhex(rest)
            elif word == "drop":
                self._dropped, self._up = True, False
            elif word == "log" and self.log:
                self.log(rest)

    def connect(self):
        self._ask(f"up {self.mtu}")
        self._up, self._dropped = True, False
        if self.faults:
            self.faults.connected()

    def disconnect(self):
        self._ask("down")
        self._up = False

    def dropped(self):
        d, self._dropped = self._dropped, False
        return d

    def info(self):
        self._ask("info")
        return self.faults.info(self._info) if self.faults else self._info

    def write(self, pkt):
        if self.faults:
            pkt = self.faults.write(pkt)
        if self._up and pkt is not None:
            self._ask("rx " + pkt.hex())

    def poll(self, ms):
        packets = self._ask(f"run {int(ms)}")
        return self.faults.filter(packets, self.mtu) if self.faults else packets

    def now(self):
        return self._now

    def console(self, line):
        self._ask("cmd " + line)

    def close(self):
        if self._child.poll() is None:
            self._child.stdin.close()
            self._child.wait(timeout=10)
        self._child.stdout.close()
