#!/usr/bin/env python3
"""Prints a JSON list of the plugins to build, for the Build All workflow.
Usage: changed-plugins.py <base-sha or ''> [all]
Plugins = every include() line of CMakeLists.txt. With a base sha, only plugins whose
folder changed since then; a change to shared code (Common/, CMakeLists.txt, build
workflows, JUCE settings) rebuilds all; retired/ (engines Farcall and Conjure borrow) rebuilds those two."""
import json, re, subprocess, sys, pathlib

root = pathlib.Path(__file__).resolve().parent.parent
cm = (root / "CMakeLists.txt").read_text()
plugins = re.findall(r"plugins/[^/]+/([^/]+)/plugin\.cmake", cm)
base = sys.argv[1] if len(sys.argv) > 1 else ""
force = len(sys.argv) > 2 and sys.argv[2] == "all"

def out(lst): print(json.dumps(lst)); sys.exit(0)
if force or not base: out(plugins)
try:
    files = subprocess.check_output(["git", "diff", "--name-only", base, "HEAD"], text=True, cwd=root).split()
except subprocess.CalledProcessError:
    out(plugins)            # base commit not in this clone: build everything

shared = ("Common/", "CMakeLists.txt", ".github/workflows/build-plugin.yml", "cmake/", "JUCE")
hit = set()
for f in files:
    if f.startswith(shared) or f == "tools/changed-plugins.py":
        out(plugins)
    m = re.match(r"plugins/[^/]+/([^/]+)/", f)
    if m and m.group(1) in plugins: hit.add(m.group(1))
    if f.startswith("retired/"): hit |= {"Farcall", "Conjure"} & set(plugins)
out([p for p in plugins if p in hit])
