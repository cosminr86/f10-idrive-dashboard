# SPDX-License-Identifier: GPL-3.0-only
"""Run the tests on a PC: the C++ tests of the page and the reader (compiled with the ziglang package) and the installer
against a fake head unit. No BMW files and no QNX are needed.

usage: python tests/run_tests.py
"""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests"
failed = []
with tempfile.TemporaryDirectory() as tmp:   # the page test makes files in its working directory
    for name in ("test_car_page", "test_car_plan", "test_car_reader"):
        print(f"== {name}", flush=True)
        program = Path(tmp) / (name + ".exe")
        build = subprocess.run([sys.executable, "-m", "ziglang", "c++", "-std=c++11", "-include", str(TESTS / "host-stub.h"),
                                "-I", str(ROOT), "-I", str(TESTS), str(TESTS / (name + ".cpp")), "-o", str(program)], cwd=tmp)
        if build.returncode or subprocess.run([str(program)], cwd=tmp).returncode:
            failed.append(name)
print("== test_installer", flush=True)
if subprocess.run([sys.executable, "-B", str(TESTS / "test_installer.py")]).returncode:
    failed.append("test_installer")
print("\nFAILED: " + ", ".join(failed) if failed else "\nall tests passed")
sys.exit(bool(failed))
