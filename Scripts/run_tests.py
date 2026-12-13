# LIVE FEED - runs all LiveFeed automation tests (found in the source) and prints the failures.
# Run: Scripts/lf_tool.sh py Scripts/run_tests.py
import glob
import re

import unreal

names = []
for f in sorted(glob.glob("C:/Dev/LiveFeed/Source/LiveFeed/*/Tests/*.cpp")):
    names += re.findall(r"IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\s*(\w+)", open(f, encoding="utf-8", errors="ignore").read())
unreal.SystemLibrary.execute_console_command(None, "lf.RunTests " + " ".join(names))
