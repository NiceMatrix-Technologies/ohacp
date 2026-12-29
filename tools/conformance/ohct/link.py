# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Link packets (spec 2.4): fragmentation with a sender TAG, reassembly with the LSEQ check."""

S, E = 0x80, 0x40


def fragment(msg, channel, tag, size):
    """Link packets of at most size bytes."""
    data = size - 1
    parts = [msg[i:i + data] for i in range(0, len(msg), data)] or [b""]
    return [bytes([(S if i == 0 else 0) | (E if i == len(parts) - 1 else 0) | channel << 4 | tag]) + p
            for i, p in enumerate(parts)]


class Reassembler:
    """Device -> client. Every deviation from the specification is reported through problem(rule, text)."""

    def __init__(self, problem, max_msg=1024):
        self.problem = problem
        self.max_msg = max_msg
        self.reset()

    def reset(self):
        self.lseq = None
        self.open = {}
        self.packets = 0

    def feed(self, pkt, att_payload):
        """Returns (channel, message) when pkt completes one, else None."""
        self.packets += 1
        if len(pkt) < 2:
            self.problem("2.4-size", f"link packet of {len(pkt)} byte(s): header and at least 1 byte of data required")
            return None
        if len(pkt) > att_payload:
            self.problem("2.4-size", f"link packet of {len(pkt)} bytes, usable ATT length is {att_payload}")
        head, data = pkt[0], pkt[1:]
        channel, lseq = head >> 4 & 3, head & 15
        if self.lseq is not None and lseq != (self.lseq + 1) % 16:
            self.problem("2.4-lseq", f"LSEQ {lseq} after {self.lseq}")
            self.open.clear()
        self.lseq = lseq
        if channel == 3:
            self.problem("2.5-channel", "message on reserved channel 3")
            return None
        if head & S:
            if channel in self.open:
                self.problem("2.4-fragments", f"new message on channel {channel} while one is unfinished")
            self.open[channel] = b""
        elif channel not in self.open:
            self.problem("2.4-fragments", f"continuation on channel {channel} without a first fragment")
            return None
        self.open[channel] += data
        if len(self.open[channel]) > self.max_msg:
            self.problem("2.4-length", f"message on channel {channel} longer than {self.max_msg} bytes")
            del self.open[channel]
            return None
        return (channel, self.open.pop(channel)) if head & E else None
