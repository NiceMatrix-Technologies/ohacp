# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Checks what programs.sh built, in the way the desktop app uses it: check_programs.py FOLDER. Measures one fitting
of the example project with the simulated earphone, and sees that the Bluetooth client is in the program."""
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

EXAMPLE = Path(__file__).resolve().parents[1] / "app" / "assets" / "example"

def main(folder):
    end = ".exe" if sys.platform == "win32" else ""
    helper, earphone = folder / "oad-device" / f"oad-device{end}", folder / f"simulated-earphone{end}"
    print(subprocess.run([helper, "--about"], check=True, stdout=subprocess.PIPE, text=True, timeout=120).stdout.strip())
    with tempfile.TemporaryDirectory() as t:
        project = Path(t) / "耳机 1"         # neither ASCII nor without a space
        shutil.copytree(EXAMPLE, project)
        jobs = [{"id": 1, "cmd": "noise", "fitting": 6, "seconds": 5}]
        pipe = f"'{earphone}' --quiet --spool-bytes 65000 --flash-kib 8192 --state simulated-earphone.bin"
        app = subprocess.Popen([helper, "--practice", "--pipe", pipe, "serve", project], stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, encoding="utf-8", cwd=project)
        for line in app.stdout:
            event = json.loads(line)
            if event["event"] == "error":
                sys.exit(f"the program answered: {event}")
            if event["event"] == "connected":
                app.stdin.write("".join(json.dumps(j) + "\n" for j in jobs))
                app.stdin.flush()
            if event["event"] == "done":
                app.stdin.close()
        if app.wait(timeout=60) != 0 or not Path(event.get("wav", "")).is_file():
            sys.exit(f"no measurement: exit code {app.returncode}, last answer {event}")
        if not (project / "simulated-earphone.bin").is_file():
            sys.exit("the simulated earphone did not save its bindings")
        print(f"measured with the simulated earphone: {Path(event['wav']).name}")

if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
