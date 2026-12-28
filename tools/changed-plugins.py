#!/usr/bin/env python3
"""Prints a JSON list of the plugins to build, for the Build All workflow.
Usage: changed-plugins.py <base-sha or ''> [all]
Plugins = every include() line of CMakeLists.txt. With a base sha, only plugins whose
folder changed since then; a change to shared code (Common/, build workflows, JUCE settings, or a CMakeLists.txt
edit that is more than adding or removing a plugin's include line) rebuilds all; a CMakeLists.txt edit that only adds
plugins, or a Common/descriptions.cmake edit that only touches a plugin's own description line, builds just those; retired/ (engines Farcall borrows) rebuilds it, and retired/Canopy rebuilds Upmix71 and Conflagration (they include its engine)."""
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

shared = ("Common/", ".github/workflows/build-plugin.yml", "cmake/", "JUCE")
hit = set()

def descriptions_plugins():
    """The plugins whose SUMMONER_DESC_<Name> line a Common/descriptions.cmake edit adds, changes or removes, or None for any other edit."""
    d = subprocess.check_output(["git", "diff", "-U0", base, "HEAD", "--", "Common/descriptions.cmake"], text=True, cwd=root)
    names = set()
    for line in d.splitlines():
        if line.startswith(("+++", "---", "@@", "diff ", "index ")) or line[:1] not in "+-": continue
        body = line[1:].strip()
        if body == "" or body.startswith("#"): continue
        m = re.match(r"set\(SUMMONER_DESC_(\w+)\s", body)
        if not m: return None
        names.add(m.group(1))
    return names

def cmake_added_plugins():
    """The plugins whose include() line a CMakeLists.txt edit adds, or None when the edit is anything else (then it is shared code)."""
    d = subprocess.check_output(["git", "diff", "-U0", base, "HEAD", "--", "CMakeLists.txt"], text=True, cwd=root)
    added = set()
    for line in d.splitlines():
        if line.startswith(("+++", "---", "@@", "diff ", "index ")) or line[:1] not in "+-": continue
        body = line[1:].strip()
        if body == "" or body.startswith("#"): continue          # blank lines and comments (the group lists) do not build anything
        m = re.search(r"include\(.*plugins/[^/]+/([^/]+)/plugin\.cmake\)", body)
        if not m: return None
        if line[0] == "+": added.add(m.group(1))
    return added

for f in files:
    if f == "CMakeLists.txt":
        added = cmake_added_plugins()
        if added is None: out(plugins)
        hit |= added & set(plugins)
        continue
    if f == "Common/descriptions.cmake":
        names = descriptions_plugins()
        if names is None: out(plugins)
        hit |= names & set(plugins)
        continue
    if f.startswith(shared) or f == "tools/changed-plugins.py":
        out(plugins)
    m = re.match(r"plugins/[^/]+/([^/]+)/", f)
    if m and m.group(1) in plugins: hit.add(m.group(1))
    if f.startswith("plugins/instruments/Ashes/"): hit |= {"AshesFX"} & set(plugins)   # one source, two plugins
    if f.startswith(tuple("plugins/%s/Source/" % d for d in ("instruments/Forged", "instruments/Gurdy", "instruments/Testudo", "instruments/Caltrop", "instruments/Palisade", "instruments/Springald", "instruments/Deadfall",
                                                               "cantrips/Gnomicide", "cantrips3/Reaver", "cantrips/Crema", "console/Anvil", "console2/Vault", "console2/Warden"))): hit |= {"Cabal"} & set(plugins)   # Cabal plays their code
    if f.startswith("retired/"): hit |= {"Farcall"} & set(plugins)
    if f.startswith("retired/Hailstone/"): hit |= {"Cabal"} & set(plugins)
    if f.startswith("retired/Canopy/"): hit |= {"Upmix71", "Conflagration"} & set(plugins)
out([p for p in plugins if p in hit])
