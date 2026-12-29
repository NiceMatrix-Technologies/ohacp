# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Wrong devices: changes what the emulated earphone sends, to prove that the conformance tests notice.
Each fault names the case or rule that has to fail."""
from collections import namedtuple

from ohct import link, wire
from ohct.registry import CALL, CH, EV, KIND, META, OP, RECREASON, ROUTE, ST, TLV

# change(channel, message, memory) -> [(channel, message)]; write(packet, memory) -> packet or None: what
# the device takes from a packet the client wrote; info(value) -> value of the Info characteristic
Fault = namedtuple("Fault", "name expect change write info", defaults=(None, None))
FAULTS = []


def unchanged(ch, msg, memory):
    return [(ch, msg)]


def fault(name, *expect):
    def register(change):
        FAULTS.append(Fault(name, expect, change))
        return change
    return register


def misreads(name, *expect):
    """A device that takes something else from the packets it receives."""
    def register(write):
        FAULTS.append(Fault(name, expect, unchanged, write))
        return write
    return register


class Injector:
    """Between the device and the client: reassembles, applies the fault, sends in packets of its own."""

    def __init__(self, fault):
        self.fault, self.memory = fault, {}
        self.connected()

    def connected(self):
        self.parts, self.lseq = {}, 0

    def write(self, pkt):
        return self.fault.write(pkt, self.memory) if self.fault.write else pkt

    def info(self, value):
        return self.fault.info(value) if self.fault.info else value

    def filter(self, packets, mtu):
        out = []
        for p in packets:
            channel = p[0] >> 4 & 3
            self.parts[channel] = (b"" if p[0] & link.S else self.parts.get(channel, b"")) + p[1:]
            if p[0] & link.E:
                for ch, msg in self.fault.change(channel, self.parts.pop(channel), self.memory):
                    packets_ = link.fragment(msg, ch, 0, self.memory.get("size", mtu - 3))
                    if self.memory.pop("cut", False) and len(packets_) > 1:
                        packets_.pop()
                    for q in packets_:
                        out.append(bytes([q[0] | self.lseq]) + q[1:])
                        self.lseq = (self.lseq + self.memory.get("lseq", 1)) % 16
        return out


def response(channel, msg, *ops):
    return channel == CH.CONTROL and msg[0] in ops


def patched(msg, at, value):
    return msg[:at] + bytes([value]) + msg[at + 1:]


def patches(name, expect, applies, at, value):
    """A fault that changes one byte of the messages for which applies(channel, msg) holds."""
    @fault(name, *expect)
    def change(ch, msg, memory):
        if applies(ch, msg) and len(msg) > at:
            msg = patched(msg, at, value(msg[at]) if callable(value) else value)
        return [(ch, msg)]


def drops(name, expect, applies):
    @fault(name, *expect)
    def change(ch, msg, memory):
        return [] if applies(ch, msg) else [(ch, msg)]


def status(name, expect, old, new, *ops):
    """Responses to ops answer new instead of old."""
    patches(name, expect, lambda ch, m: response(ch, m, *(ops or OP.values())) and m[4] == old, 4, new)


def event(code):
    return lambda ch, m: ch == CH.CONTROL and m[0] == code


def live(kind, n=None):
    return lambda ch, m: ch == CH.LIVE and m[0] >> 6 == kind and (n is None or m[0] & 15 == n)


# ---- link packets and message format ----

@fault("LSEQ stands still", "2.4-lseq")
def lseq_stuck(ch, msg, memory):
    memory["lseq"] = 0
    return [(ch, msg)]


@fault("packets longer than the MTU allows", "2.4-size")
def long_packets(ch, msg, memory):
    memory["size"] = 300
    return [(ch, msg)]


@fault("data on the reserved channel", "2.5-channel")
def channel3(ch, msg, memory):
    return [(ch, msg), (3, b"x")]


@fault("messages longer than dev_tx_max", "2.4-length")
def long_messages(ch, msg, memory):
    return [(ch, msg + bytes(1100) if response(ch, msg, OP.GET_STATUS) else msg)]


@fault("last fragments are missing", "2.4-fragments")
def unfinished(ch, msg, memory):
    memory["cut"] = ch == CH.LIVE
    return [(ch, msg)]


@misreads("the logical channel is ignored", "2.5-1")
def any_channel(pkt, memory):
    return bytes([pkt[0] & 0xCF]) + pkt[1:] if pkt else pkt


@misreads("the sender TAG is ignored", "2.4-2", "2.4-5")
def no_tag(pkt, memory):
    return bytes([pkt[0] & 0xF0 | 1]) + pkt[1:] if pkt else pkt


@misreads("very short packets are lost", "2.4-1")
def short_lost(pkt, memory):
    return None if len(pkt) == 2 else pkt


@misreads("dead after an empty packet", "2.4-3")
def dies(pkt, memory):
    memory["dead"] = memory.get("dead") or not pkt
    return None if memory["dead"] else pkt


@misreads("too long messages are cut and executed", "2.4-4")
def cuts(pkt, memory):
    return bytes([pkt[0] & 0x3F | link.S | link.E]) + pkt[1:10] if len(pkt) > 130 else pkt


FAULTS.append(Fault("rx_max_msg below 64", ["2.3-1"], unchanged, info=lambda v: patched(v, 4, 10)))
FAULTS.append(Fault("another rx_max_msg on every connection", ["2.3-2"], unchanged,
                    info=lambda v, seen=[]: patched(v, 5, seen.append(0) or len(seen))))
patches("response with another sequence number", ["3.1-response"], lambda ch, m: response(ch, m, OP.GET_STATUS), 2, lambda b: b ^ 1)
patches("reserved feature bits set", ["3.4-1"], lambda ch, m: response(ch, m, OP.HELLO) and m[4] == 0, 16, 0x80)
patches("reserved call state", ["1.4-format"], event(EV.CALL_STATE), 2, 9)
patches("call state for one session only", ["3.1-event"], event(EV.CALL_STATE), 1, 1)
patches("event code that is not assigned", ["3.1-event"], event(EV.CONTROL_CHANGED), 0, 0xA0)
patches("rx_max differs from Info", ["3.4-1"], lambda ch, m: response(ch, m, OP.HELLO) and m[4] == 0, 7, 0)

# ---- control ----

status("unknown critical TLV accepted", ["3.2-1", "6.5-4"], ST.UNSUPPORTED, ST.OK, OP.HELLO, OP.GET_STATUS)
status("other versions accepted", ["3.4-2"], ST.UNSUPPORTED_VERSION, ST.OK)
status("cut requests accepted", ["3.1-1", "5.1-4", "5.9-1"], ST.INVALID_PARAM, ST.OK, OP.HELLO, OP.AUTH_PROVE, OP.TIME_SYNC,
       OP.START_RECORDING)
status("no session needed", ["3.3-1", "6.4-6"], ST.NOT_AUTHENTICATED, ST.OK)
patches("unknown opcodes reported as unsupported", ["3.9-1", "3.8-1"],
        lambda ch, m: ch == CH.CONTROL and m[0] < 0x80 and m[4] == ST.UNKNOWN_OPCODE, 4, ST.UNSUPPORTED)
status("BUSY as an internal error", ["3.9-2", "6.3-1", "6.4-4"], ST.BUSY, ST.INTERNAL_ERROR)
drops("no answer to GET_NOISE_CONTROL", ["3.9-3", "3.10-1"], lambda ch, m: response(ch, m, OP.GET_NOISE_CONTROL))
status("production firmware with ANC debugging", ["3.13-1"], ST.UNKNOWN_OPCODE, ST.UNSUPPORTED, OP.ANC_LOAD)
patches("a measurement ends as if a client had stopped it", ["3.13-2"],
        lambda ch, m: event(EV.RECORDING_STATE)(ch, m) and m[8] == RECREASON.DEVICE_LOCAL, 8, RECREASON.CLIENT)
status("measurements with any values", ["3.13-3"], ST.INVALID_PARAM, ST.BUSY, OP.ANC_MEASURE)
patches("a call does not show as the reason", ["3.13-4"],
        lambda ch, m: event(EV.RECORDING_STATE)(ch, m) and m[8] == RECREASON.CALL_START, 8, RECREASON.ERROR)
status("parameters without a signature", ["3.13-5"], ST.NOT_PERMITTED, ST.INVALID_PARAM, OP.ANC_LOAD)
drops("noise changes are not reported", ["3.10-2"], event(EV.NOISE_STATE))


@fault("GET_STATUS without BATTERY", "3.6-1")
def no_battery(ch, msg, memory):
    if response(ch, msg, OP.GET_STATUS) and msg[4] == ST.OK:
        kept = [wire.tlv(k, v) for k, v in wire.Reader(msg[5:]).tlvs() if k != TLV.BATTERY]
        msg = msg[:5] + b"".join(kept)
    return [(ch, msg)]


@fault("no codec in the capabilities", "3.5-1")
def no_codec(ch, msg, memory):
    if response(ch, msg, OP.GET_CAPABILITIES) and msg[4] == ST.OK:
        r = wire.Reader(msg[7:])
        msg = msg[:7] + b"".join(wire.tlv(k, v) for k, v in r.tlvs() if k != 0x07)
    return [(ch, msg)]


# ---- binding and authentication ----

@fault("binding without a confirmation", "6.3-1")
def bind_at_once(ch, msg, memory):
    if response(ch, msg, OP.BIND_REQUEST) and msg[4] == ST.ACCEPTED:
        return [(ch, msg), (ch, bytes([EV.BIND_RESULT, 0, 1, 0, 15]))]
    return [(ch, msg)]


patches("refused bindings reported as done", ["6.3-2", "6.3-3"], event(EV.BIND_RESULT), 3, ST.OK)
status("permissions are not checked", ["6.7-1"], ST.NOT_PERMITTED, ST.OK)
drops("the end of a session is not reported", ["6.7-2", "6.7-3", "6.4-5", "6.4-6", "6.5-4"], event(EV.SESSION_ENDED))
status("wrong keys and tags accepted", ["6.4-3", "6.5-1", "6.5-2", "6.5-4"], ST.AUTH_FAILED, ST.OK)
status("requests far ahead are refused", ["6.5-3"], ST.OK, ST.AUTH_FAILED, OP.GET_STATUS)
patches("mac_d is wrong", ["6.4-1"], lambda ch, m: response(ch, m, OP.AUTH_CHALLENGE), 13, lambda b: b ^ 1)
status("old proofs accepted", ["6.4-2"], ST.BAD_STATE, ST.OK, OP.AUTH_PROVE)

# ---- live audio ----

patches("tracks declared as not encrypted", ["6.6-encrypted"], event(EV.SEGMENT_STARTED), 20, lambda b: b & ~1)
patches("a wrong key for the audio", ["6.6-frames"], live(KIND.FRAMES), 6, lambda b: b ^ 0x5A)
drops("lost audio is not reported", ["4.7-continuity", "5.8-1"], live(KIND.GAP))
drops("POSITION is missing", ["4.5-position"], live(KIND.META, META.POSITION))
patches("time anchors 16 s off", ["4.8-anchor"], live(KIND.META, META.TIME_ANCHOR), 6, lambda b: b ^ 1)
patches("gap with a reason for catch-up only", ["4.7-gap"], live(KIND.GAP), 0, lambda b: b & 0xF0 | 9)
patches("wrong frame_bytes", ["4.4-track"], event(EV.SEGMENT_STARTED), 18, lambda b: b ^ 1)
patches("the reserved codec LC3", ["4.3-lc3"], event(EV.SEGMENT_STARTED), 13, 7)
patches("first_seq skips frames", ["4.5-first-seq"], lambda ch, m: event(EV.SEGMENT_STARTED)(ch, m) and m[6] > 0, 21,
        lambda b: b ^ 4)
patches("wrong end_seq", ["5.1-1", "5.1-2", "5.1-3", "4.3-1", "4.4-1", "5.3-1"], event(EV.SEGMENT_ENDED), 11,
        lambda b: b + 1)
patches("more frames than time", ["4.5-media-time"], event(EV.SEGMENT_ENDED), 11, lambda b: b ^ 0x80)
patches("segment numbers go back", ["4.4-segment"], event(EV.SEGMENT_STARTED), 6, 0)
drops("control changes are not reported", ["5.7-1", "5.1-1"], event(EV.CONTROL_CHANGED))
patches("a stopped recording is reported as running", ["5.1-2", "5.1-3", "1.4-1"],
        lambda ch, m: event(EV.RECORDING_STATE)(ch, m), 6, lambda b: 0 if b == 2 else 2)


@fault("audio before SEGMENT_STARTED", "2.5-order")
def late_segment(ch, msg, memory):
    if event(EV.SEGMENT_STARTED)(ch, msg):
        memory["held"] = msg
        return []
    if ch == CH.LIVE and msg[0] >> 6 == KIND.FRAMES and "held" in memory:
        return [(ch, msg), (CH.CONTROL, memory.pop("held"))]
    return [(ch, msg)]


@fault("the recording ends without its controller", "5.8-2", "5.8-1", "5.8-3")
def no_recording(ch, msg, memory):
    if response(ch, msg, OP.GET_STATUS) and msg[4] == ST.OK:
        r = wire.Reader(msg[5:])
        msg = msg[:5] + b"".join(wire.tlv(k, v) for k, v in r.tlvs() if k != 0x11)
    return [(ch, msg)]


@fault("BUFFER_STATE twice", "5.10-buffer-rate")
def buffer_twice(ch, msg, memory):
    state = bytes([EV.BUFFER_STATE, 0, 60]) + bytes(5)
    return [(ch, msg), (ch, state), (ch, state)] if event(EV.CALL_STATE)(ch, msg) else [(ch, msg)]


# ---- retained recordings ----

drops("FETCH_DONE is missing", ["5.4-1", "5.6-3", "5.6-4", "5.6-5", "5.5-1", "5.4-2"], event(EV.FETCH_DONE))
patches("catch-up audio differs", ["6.6-same-frame"], lambda ch, m: ch == CH.BULK and m[0] >> 6 == KIND.FRAMES, 11,
        lambda b: b ^ 1)
patches("catch-up for an unknown handle", ["5.6-message"], lambda ch, m: ch == CH.BULK, 1, lambda b: b ^ 0x40)
drops("catch-up loses gaps and a message", ["5.4-1"], lambda ch, m: ch == CH.BULK and m[2] < 90)
status("recordings of others are readable", ["6.9-1", "5.6-2", "5.6-6"], ST.NOT_FOUND, ST.OK)
patches("one recording more in the list", ["5.6-1"], lambda ch, m: response(ch, m, OP.LIST_RECORDINGS) and m[4] == 0, 5,
        lambda b: b + 1 if b else 0)
status("a removed key still works", ["6.9-2", "6.7-2", "3.12-3"], ST.AUTH_FAILED, ST.OK, OP.AUTH_PROVE)
@fault("recording_id used again after a reset", "6.9-2")
def same_id(ch, msg, memory):
    if response(ch, msg, OP.START_RECORDING) and msg[4] == ST.OK:
        msg = msg[:5] + memory.setdefault("id", msg[5:9]) + msg[9:]
    return [(ch, msg)]


drops("changed settings are not reported", ["3.11-1", "3.11-3"], event(EV.SETTING_CHANGED))
patches("another value takes effect", ["3.11-1"], lambda ch, m: response(ch, m, OP.SET_SETTING) and m[4] == ST.OK, 7, lambda b: b ^ 1)
status("the link to the phone changes during a call", ["3.11-2"], ST.BAD_STATE, ST.OK, OP.SET_SETTING)
drops("the state of the earbuds is not reported", ["3.12-1"], event(EV.DEVICE_STATE))
status("a worn earbud beeps", ["3.12-2"], ST.BAD_STATE, ST.OK, OP.DEVICE_ACTION)
drops("a change of the automatic recording is not reported", ["5.9-2"], event(EV.CAPTURE_POLICY))
patches("the automatic recording has another reason", ["5.9-2"], event(EV.RECORDING_STATE), 8, 0)
@fault("another automatic recording after the user stopped one", "5.9-3")
def starts_again(ch, msg, memory):
    out = [(ch, msg)]
    if event(EV.RECORDING_STATE)(ch, msg) and msg[8] == RECREASON.AUTO_POLICY:
        memory["auto"] = msg
    memory["stopped"] = memory.get("stopped", False) or response(ch, msg, OP.STOP_RECORDING)
    if event(EV.CALL_STATE)(ch, msg) and msg[2:4] == bytes([CALL.ACTIVE, ROUTE.DEVICE]) and "auto" in memory and memory["stopped"]:
        out.append((ch, memory.pop("auto")))
    return out


patches("a notice with a wrong CRC accepted", ["5.11-1"],
        lambda ch, m: response(ch, m, OP.WRITE_NOTICE_AUDIO) and m[4] == ST.INVALID_PARAM, 4, ST.OK)
patches("the notice did not play", ["5.11-2"], event(EV.NOTICE_STATE), 6, 3)
@fault("the number of the other party is not encrypted", "5.12-1")
def plain_number(ch, msg, memory):
    return [(ch, msg[:7] + b"+17805550123" if event(EV.CALL_NUMBER)(ch, msg) else msg)]


patches("the switch is not a TWS_SWITCH segment", ["5.8-3"], event(EV.SEGMENT_STARTED), 8, 1)
