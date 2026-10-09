#!/usr/bin/env python3
"""Repository checks on Linux: native tests in Debug and Release (JUnit
results under build/), then the level-calibration derivation check. With
--firmware (from an ESP-IDF shell) also the production and level-calibration
firmware: any compiler warning fails, and the size summary is printed.

  python3 tools/check.py
  python3 tools/check.py --firmware
"""
import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NATIVE = ROOT / "tests" / "native"
FIRMWARE = {
    "p4": [],
    "level-cal": ["-D", "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.level-cal"],
}


def run(*command, cwd=ROOT):
    subprocess.run(command, cwd=cwd, check=True)


def native():
    if sys.platform != "linux":
        raise SystemExit("Native tests require Linux (Ubuntu or WSL2).")
    for preset in ("native-debug", "native-release"):
        run("cmake", "--preset", preset, cwd=NATIVE)
        run("cmake", "--build", "--preset", preset, cwd=NATIVE)
        run("ctest", "--preset", preset, "--output-junit", str(ROOT / "build" / preset / "results.xml"), cwd=NATIVE)
    run(sys.executable, str(ROOT / "tools" / "level_calibration_check.py"))


def firmware():
    if shutil.which("idf.py") is None:
        raise SystemExit("--firmware needs an ESP-IDF shell (. $IDF_PATH/export.sh).")
    for name, options in FIRMWARE.items():
        build = ROOT / "build" / name
        log = subprocess.run(["idf.py", "-B", str(build), *options, "build"], cwd=ROOT,
                             capture_output=True, text=True)
        output = log.stdout + log.stderr
        (ROOT / "build" / f"{name}-build.log").write_text(output)
        if log.returncode != 0:
            print(output[-4000:])
            raise SystemExit(f"FAIL: {name} firmware build")
        warnings = sorted(set(line for line in output.splitlines() if "warning:" in line))
        if warnings:
            print("\n".join(warnings))
            raise SystemExit(f"FAIL: {name} firmware has {len(warnings)} warning(s)")
    size = subprocess.run(["idf.py", "-B", str(ROOT / "build" / "p4"), "size"], cwd=ROOT,
                          capture_output=True, text=True, check=True).stdout
    for line in size.splitlines():
        if re.search(r"Flash  |DIRAM  |\.bss|\.data |Total image", line):
            print(line)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--firmware", action="store_true", help="also build both firmware images")
    args = parser.parse_args()
    native()
    if args.firmware:
        firmware()
        print("PASS: native tests (Debug, Release), level calibration check, firmware builds without warnings")
    else:
        print("PASS: native tests (Debug, Release) and level calibration check")


if __name__ == "__main__":
    main()
