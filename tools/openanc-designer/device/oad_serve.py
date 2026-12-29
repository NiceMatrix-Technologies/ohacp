# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""oad_device.py serve: holds the connection for the desktop app. One JSON object per line.

Events (standard output):
  {"event": "searching"}                          looking for an earphone
  {"event": "found", "model", "firmware", "chip"}
  {"event": "binding"}                            the wearer may have to confirm on the earphone
  {"event": "connected", "rate_hz", "battery"}    battery in percent, or null
  {"event": "battery", "battery"}
  {"event": "progress", "id", "part": "record" | "fetch", "done": 0..1}
  {"event": "done", "id", ...}                    the result of a command
  {"event": "error", "id", "code", "detail"}      id null: the connection is over and the program ends; detail is
                                                  English text for a log, the app words the code itself
Commands (standard input); one at a time, the end of the input ends the program:
  {"id", "cmd": "noise", "fitting", "seconds"}                               -> "wav", "csv" (the csv is still to be made)
  {"id", "cmd": "sweep", "fitting", "seconds", "repeats", "level_dbfs"}      -> "wav", "csv"
  {"id", "cmd": "load", "design", "what"}                                    -> "listen", "level"
  {"id", "cmd": "off"}
  {"id", "cmd": "check", "design", "what", "fitting", "quiet", "seconds"}    outside noise: "curve" [[hz, db], ...],
                                                  "mean_db", "boost_db", "boost_hz"; quiet: "noise_dba";
                                                  both: "outer_db", the level at the outer microphone
  {"id", "cmd": "protect", "design", "what", "test", "seconds"}              -> "wav", "stopped"; loads the design itself
  {"id", "cmd": "console", "line"}                                           simulated earphones only, for tests
  {"cmd": "stop"}                                 ends the running measurement, which answers with code "cancelled"
"""
import json
import queue
import sys
import threading
import time

import oad_practice
import oad_work as work
from oad_earphone import Earphone, Stop
from oad_sound import level_db, save_wav
from ohct import wire
from ohct.client import NoAnswer
from ohct.registry import LISTEN, TLV

BATTERY_S = 60


class Server:
    def __init__(self, options, out, lines):
        self.options, self.project, self.out = options, options.project, out
        self.jobs, self.stop, self.id = queue.Queue(), threading.Event(), None
        self.loaded = None          # (design, what) that this program has put into the earphone
        self.last = None            # the last progress sent
        threading.Thread(target=self.read, args=(lines,), daemon=True).start()

    def emit(self, event, **values):
        self.out.write(json.dumps({"event": event, **values}, ensure_ascii=False) + "\n")
        self.out.flush()

    def read(self, lines):
        for line in lines:
            if not line.strip():
                continue
            job = json.loads(line)
            if job["cmd"] == "stop":
                self.stop.set()
            else:
                self.jobs.put(job)
        self.jobs.put(None)
        self.stop.set()

    def progress(self, part, done):
        now = (part, round(done, 2))
        if now != self.last:
            self.last = now
            self.emit("progress", id=self.id, part=part, done=now[1])

    # ---- connection ----

    def connect(self, transport):
        self.transport = transport
        ear = self.ear = Earphone(transport, say=lambda text: None)
        ear.connect()
        self.emit("found", model=ear.text(TLV.MODEL), firmware=ear.text(TLV.FW_VERSION), chip=ear.text(TLV.CHIP))
        if not work.binding_file(self.project).is_file():
            self.emit("binding")
            work.bind(ear, self.project)
        work.login(ear, self.project)
        for line in self.options.console:
            transport.console(line)
        ear.progress, ear.cancelled = self.progress, self.stop.is_set
        self.battery = ear.battery()
        self.emit("connected", rate_hz=ear.rate(), battery=self.battery)

    def idle(self):
        """Keeps the connection alive until there is something to do."""
        asked = time.monotonic()
        while True:
            try:
                return self.jobs.get(timeout=0.02)
            except queue.Empty:
                pass
            self.ear.phone.run(50)
            if not self.ear.phone.connected:
                raise Stop("the connection was lost", "lost")
            if time.monotonic() - asked >= BATTERY_S:
                asked, level = time.monotonic(), self.ear.battery()
                if level != self.battery:
                    self.battery = level
                    self.emit("battery", battery=level)

    def run(self):
        while (job := self.idle()) is not None:
            self.id, self.last = job.get("id"), None
            self.stop.clear()
            if self.options.practice:
                for line in oad_practice.before(job):
                    self.transport.console(line)
            try:
                self.emit("done", id=self.id, **getattr(self, "do_" + job["cmd"])(job))
            except Stop as e:
                if not self.ear.phone.connected:
                    raise Stop("the connection was lost", "lost") from None
                self.emit("error", id=self.id, code=e.code, detail=str(e))
            if self.ear.problems:
                raise Stop("; ".join(self.ear.problems[:3]), "protocol")

    # ---- commands ----

    def do_noise(self, job):
        return self.names(work.noise(self.ear, self.project, job["fitting"], job["seconds"], self.log))

    def do_sweep(self, job):
        return self.names(work.play(self.ear, self.project, job["fitting"], job["seconds"], job["repeats"], 20, 20000,
                                    job["level_dbfs"], self.log))

    def do_load(self, job):
        self.loaded = None
        state = work.load(self.ear, self.project, job["design"], job["what"])
        self.loaded = job["design"], job["what"]
        return {"listen": LISTEN.name(state.listen), "level": state.level}

    def do_off(self, job):
        self.ear.listen(LISTEN.OFF)
        self.loaded = None
        return {}

    def do_check(self, job):
        if self.loaded != (job["design"], job["what"]):
            raise Stop("this design is not in the earphone: load it first", "not_loaded")
        base = work.verification(self.project, job["design"], job["what"], job["fitting"], "quiet" if job["quiet"] else "noise")
        names = [base.with_name(f"{base.name}{end}") for end in ("-off.wav", "-on.wav", ".json")]
        for name in names:
            work.new_file(name)
        rate, (off, on) = work.off_and_on(self.ear, job["seconds"])
        for (outer, inner), name in ((off, "off"), (on, "on")):
            work.check_level(f"outer, {name}", outer, self.log)
            work.check_level(f"inner, {name}", inner, self.log)
        if job["quiet"]:
            result = {"noise_dba": work.added_noise(rate, off, on)}
        else:
            curve = [(round(f, 1), round(db, 2)) for f, db in work.Comparison(rate, off, on).curve()]
            result = {"curve": curve, **work.summary(curve)}
        result["outer_db"] = round(level_db(off[0]), 2)
        save_wav(names[0], rate, *off)
        save_wav(names[1], rate, *on)
        names[2].write_text(json.dumps(result) + "\n", encoding="utf-8")
        return result

    def do_protect(self, job):
        self.loaded = None
        wav, stopped = work.protection(self.ear, self.project, job["design"], job["what"], job["test"], job["seconds"])
        self.loaded = job["design"], job["what"]
        return {"wav": str(wav), "stopped": stopped}

    def do_console(self, job):
        self.transport.console(job["line"])         # a real earphone has none: nothing happens
        return {}

    @staticmethod
    def names(files):
        return {"wav": str(files[0]), "csv": str(files[1])}

    @staticmethod
    def log(text):
        print(text, file=sys.stderr)


def serve(options, connect):
    for stream in (sys.stdin, sys.stdout):
        if hasattr(stream, "reconfigure"):          # Windows would use its own code page
            stream.reconfigure(encoding="utf-8")
    out, sys.stdout = sys.stdout, sys.stderr        # nothing else may print between the events
    server = Server(options, out, sys.stdin)
    transport, searching = None, True
    try:
        server.emit("searching")
        transport = connect(options, say=lambda text: None)
        server.connect(transport)
        searching = False
        server.run()
        return 0
    except Stop as e:
        server.emit("error", id=None, code=e.code, detail=str(e))
    except NoAnswer as e:
        server.emit("error", id=None, code="no_answer", detail=str(e))
    except wire.Malformed as e:
        server.emit("error", id=None, code="protocol", detail=str(e))
    except SystemExit as e:                         # ohct.ble without bleak
        server.emit("error", id=None, code="no_bluetooth", detail=str(e.code))
    except (OSError, RuntimeError, ValueError) as e:
        server.emit("error", id=None, code="not_found" if searching else "lost", detail=str(e))
    except Exception as e:                          # bleak has its own classes
        server.emit("error", id=None, code="bluetooth", detail=f"{type(e).__name__}: {e}")
    finally:
        sys.stdout = out
        if transport is not None:
            transport.close()
    return 1
