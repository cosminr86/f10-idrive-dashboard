# SPDX-License-Identifier: GPL-3.0-only
"""Run the tests on a PC: the C++ tests of the page and the reader (compiled with the ziglang package) and the installer
against a fake head unit and the layout tools. No BMW files and no QNX are needed.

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
        arguments = []
        if name == "test_car_plan":   # it reads the plan of the current layout
            made = subprocess.run([sys.executable, "-B", str(ROOT / "apps/car-f10/make_layout.py"), "--out", str(Path(tmp) / "layout")])
            arguments = [str(Path(tmp) / "layout/plan.cfg")]
            if made.returncode:
                failed.append("make_layout")
        if build.returncode or subprocess.run([str(program), *arguments], cwd=tmp).returncode:
            failed.append(name)
for name in ("test_installer", "test_layouts"):
    print(f"== {name}", flush=True)
    if subprocess.run([sys.executable, "-B", str(TESTS / (name + ".py"))]).returncode:
        failed.append(name)
print("\nFAILED: " + ", ".join(failed) if failed else "\nall tests passed")
sys.exit(bool(failed))
