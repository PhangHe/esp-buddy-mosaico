#!/usr/bin/env python3
"""Compile and run the hardware-free IMU orientation estimator tests."""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT / "build-sim" / "orientation_logic"
EXE = OUT_DIR / "orientation_logic_test.exe"


def find_compiler() -> str:
    for name in ("gcc", "cc"):
        found = shutil.which(name)
        if found:
            return found
    fallback = Path(r"D:\tools\w64devkit\w64devkit\bin\gcc.exe")
    if fallback.exists():
        return str(fallback)
    raise SystemExit("gcc not found; add it to PATH or install w64devkit")


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    compiler = find_compiler()
    sources = [
        ROOT / "components" / "app_orientation" / "app_orientation_logic.c",
        ROOT / "tests" / "orientation_logic_test.c",
    ]
    command = [
        compiler,
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-O2",
        "-I",
        str(ROOT / "components" / "app_orientation" / "include"),
        "-o",
        str(EXE),
        *(str(source) for source in sources),
        "-lm",
    ]
    print(" ".join(command))
    subprocess.run(command, check=True)
    return subprocess.run([str(EXE)], check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
