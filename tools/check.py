#!/usr/bin/env python3
"""Run portable controller tests and source checks; never operate hardware."""
from pathlib import Path
import ast
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / ".build"
BUILD.mkdir(exist_ok=True)
subprocess.run(["python3", str(ROOT / "tools/embed_web.py"), "--check"], check=True)
for source in list((ROOT / "tools").glob("*.py")) + list((ROOT / "tests").glob("*.py")):
    ast.parse(source.read_text(), filename=str(source))
compiler = shutil.which("g++")
if not compiler:
    raise SystemExit("Install a C++17 compiler (g++) to run the control tests")
binary = BUILD / "control-tests"
subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic", str(ROOT / "tests/control_core_test.cpp"), "-o", str(binary)], check=True)
subprocess.run([str(binary)], check=True)
node = shutil.which("node")
if not node:
    raise SystemExit("Install Node.js to run the dashboard JavaScript syntax check")
html = (ROOT / "web/index.html").read_text()
script = html.split("<script>")[1].split("</script>")[0]
js = BUILD / "dashboard.js"
js.write_text(script)
subprocess.run([node, "--check", str(js)], check=True)
print("Portable controller and source checks passed")
