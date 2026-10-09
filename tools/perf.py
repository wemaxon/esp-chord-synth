#!/usr/bin/env python3
"""Audio-task timing under load, from the firmware perf log.

Needs the hardware-test firmware on the board (python3 tools/hil.py flashes
it). Reboots, selects a DX7 sound, starts a drum loop, records a loop while
playing chords for 30 s, then summarises the periodic 'perf' log lines. Run it
on main and on a branch to compare; lower render/mixer times, slow=0 and more
free stack are better.

  python3 tools/perf.py [--port /dev/ttyACM0]
"""
import argparse
import os
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests" / "hil"))
from device import Device  # noqa: E402

FIELDS = {
    "render_avg": r"render_us avg=(\d+)",
    "render_max": r"render_us avg=\d+ max=(\d+)",
    "amy_avg": r"amy_us avg=(\d+)",
    "amy_max": r"amy_us avg=\d+ max=(\d+)",
    "mixer_avg": r"mixer_us avg=(\d+)",
    "mixer_max": r"mixer_us avg=\d+ max=(\d+)",
    "cycle_max": r"cycle_us avg=\d+ max=(\d+)",
    "slow": r"slow=(\d+)",
    "over": r" over=(\d+)",
    "rejected": r"rejected=(\d+)",
    "skipped": r"snapshot_skipped=(\d+)",
    "internal": r"internal=(\d+)",
    "heap_min": r" min=(\d+) largest",
    "stack_words": r"audio_stack_free_words=(\d+)",
}


def select_mode(device, name):
    device.press("M")
    for _ in range(20):
        if device.state()["mode"] == name:
            break
        device.flick(0.9, 0.0)
    device.release("M")
    time.sleep(0.2)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", default=os.environ.get("HIL_PORT", "/dev/ttyACM0"))
    args = parser.parse_args()
    os.environ["HIL_PORT"] = args.port

    device = Device()
    device.reboot()
    time.sleep(1.0)
    device.press("S")  # Sound menu: four steps right is FM E.PIANO (DX7)
    for _ in range(4):
        device.flick(0.9, 0.0)
    device.release("S")
    time.sleep(0.4)
    select_mode(device, "DRUM LOOP")
    device.tap("1")
    select_mode(device, "PLAY ONESHOT")
    for _ in range(3):  # looper: open, arm, start (count-in)
        device.tap("J")
    device.log.clear()
    end = time.monotonic() + 30.0
    chords = ["1", "4", "5", "6"]
    i = 0
    while time.monotonic() < end:
        button = chords[i % len(chords)]
        device.press(button)
        time.sleep(0.45)
        device.release(button)
        time.sleep(0.05)
        i += 1
        device.state()  # pumps the log
    rows = []
    # The first window still covers setup; only whole windows under load count.
    for line in [line for line in device.log if " perf blocks=" in line][1:]:
        row = {}
        for key, pattern in FIELDS.items():
            match = re.search(pattern, line)
            row[key] = int(match.group(1)) if match else None
        rows.append(row)
    device.close()
    print(f"perf lines: {len(rows)}")
    for key in FIELDS:
        values = [row[key] for row in rows if row[key] is not None]
        if values:
            print(f"{key:12s} min={min(values)} max={max(values)} mean={sum(values) / len(values):.0f}")
    return 0 if rows else 1


if __name__ == "__main__":
    sys.exit(main())
