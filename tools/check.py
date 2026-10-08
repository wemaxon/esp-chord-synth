#!/usr/bin/env python3
"""Repository checks on Linux: native tests in Debug and Release (JUnit
results under build/), then the level-calibration derivation check.

  python3 tools/check.py
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NATIVE = ROOT / "tests" / "native"


def run(*command, cwd=ROOT):
    subprocess.run(command, cwd=cwd, check=True)


def main():
    if sys.platform != "linux":
        raise SystemExit("Native tests require Linux (Ubuntu or WSL2).")
    for preset in ("native-debug", "native-release"):
        run("cmake", "--preset", preset, cwd=NATIVE)
        run("cmake", "--build", "--preset", preset, cwd=NATIVE)
        run("ctest", "--preset", preset, "--output-junit", str(ROOT / "build" / preset / "results.xml"), cwd=NATIVE)
    run(sys.executable, str(ROOT / "tools" / "level_calibration_check.py"))
    print("PASS: native tests (Debug, Release) and level calibration check")


if __name__ == "__main__":
    main()
