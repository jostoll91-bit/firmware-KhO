#!/usr/bin/env python3
r"""Capture the Meshtastic serial log for a fixed time, surviving board resets.

`pio device monitor` needs an interactive terminal, so it cannot be used from scripts.
Usage (PlatformIO's Python ships pyserial):
    ~/.platformio/penv/bin/python -I docs/custom-sensor/tools/serlog.py /dev/ttyACM0 120 /path/to/out.log
A 4th argument "stamp" prefixes each line with the PC time: [<unix seconds> <local time>].
Filter afterwards, e.g.:
    grep -a "TrapSensor" out.log | sed 's/\x1b\[[0-9;]*m//g'
"""
import re
import sys
import time

import serial

port, secs, out = sys.argv[1], float(sys.argv[2]), sys.argv[3]
stamp = len(sys.argv) > 4 and sys.argv[4] == "stamp"
end = time.time() + secs
line_start = True
held = b""  # colour code after a newline, belongs to the next line


def stamped(data):
    """Insert the receive time at every line start (accurate to about 0.5 s)."""
    global line_start, held
    data, held = held + data, b""
    now = time.time()
    prefix = ("[%.1f %s] " % (now, time.strftime("%H:%M:%S", time.localtime(now)))).encode()
    res = b""
    for part in data.splitlines(keepends=True):
        if line_start and re.fullmatch(rb"\x1b(\[[0-9;]*m?)?(\x1b\[[0-9;]*m)*", part):
            held += part  # only colour codes so far: stamp when the text arrives
            continue
        res += (prefix if line_start else b"") + part
        line_start = part.endswith(b"\n")
    return res


with open(out, "wb") as f:
    while time.time() < end:
        try:
            s = serial.Serial(port, 115200, timeout=0.5)
        except Exception:
            time.sleep(0.2)  # port gone (reset / USB re-enumeration), retry
            continue
        try:
            while time.time() < end:
                d = s.read(4096)
                if d:
                    f.write(stamped(d) if stamp else d)
                    f.flush()
        except Exception:
            f.write(b"\n--- port lost, reconnecting ---\n")
            f.flush()
        finally:
            try:
                s.close()
            except Exception:
                pass
