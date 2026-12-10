#!/usr/bin/env python3
"""
Audit and upgrade dows' headers against a wine source tree.

Walks the transitive #include graph starting from every compiled source file
in the dows tree, resolving each include the way the build does:

  1. relative to the including file's directory, walking up to the repo root
     (CMake adds each module's source dir + include/ + idl/ as -I paths)
  2. /dows/<name> VFS-overlay names (win.yaml) -> include/ or idl/
  3. <wine>/include/            (case-insensitive; <wine/xyz.h> and bare xyz.h)

Everything is matched case-insensitively (dows sources use mixed case like
"Aclapi.h", wine uses lowercase). Only headers actually reachable from the
compiled sources are considered (the "needed" set).

--upgrade replaces EXISTING local headers (wine 11 era) with their wine-12
versions. It never adds new files and never touches the deliberate dows
stubs listed in STUB_HEADERS.

Usage:
  scripts/pull_wine_headers.py                 # audit report (dry run)
  scripts/pull_wine_headers.py --upgrade       # show diffstat of replacing existing headers with wine 12
  scripts/pull_wine_headers.py --upgrade --apply        # overwrite existing headers (no new files!)
  scripts/pull_wine_headers.py --list-missing  # also list wine headers dows does NOT need
"""

import argparse
import difflib
import os
import re
import shutil
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SOURCE_EXTS = {".c", ".h", ".cc", ".cpp", ".cxx", ".hpp", ".hxx", ".rc", ".def", ".idl"}
# roots scanned for source files; matches CMakeLists add_subdirectory()
SCAN_ROOTS = ["src", "tools", "idl"]
# roots indexed for header resolution (everything a -I path can point at)
INDEX_ROOTS = ["src", "tools", "idl", "include"]
COPY_EXTS = {".h", ".rh", ".hpp", ".hxx"}

INCLUDE_RE = re.compile(rb'^\s*#\s*include\s*[<"]([^">\n]+)[">]', re.MULTILINE)

# Headers that are deliberate dows stubs. --upgrade never touches these,
# even though wine 12 has full versions (upgrading would pull in content
# dows intentionally stripped: empty mmreg/msacm, _ASSERTE-only crtdbg,
# slimmed locale/dde/wstdio, ...).
STUB_HEADERS = {
    "include/mmreg.h",
    "include/msacm.h",
    "include/msvcrt/crtdbg.h",
    "include/msvcrt/locale.h",
    "include/msvcrt/corecrt_wstdio.h",
    "include/dde.h",
}


def build_index(root, base=None):
    """Map lowercased path (relative to base) -> real path (relative to base)."""
    index = {}
    root = root if os.path.isabs(root) else os.path.join(REPO, root)
    base = base or root
    for dirpath, _dirnames, filenames in os.walk(root):
        for fn in filenames:
            p = os.path.join(dirpath, fn)
            rel = os.path.relpath(p, base).replace(os.sep, "/")
            index[rel.lower()] = rel
    return index


def extract_includes(path):
    with open(path, "rb") as f:
        data = f.read()
    return [m.group(1).decode("utf-8", "replace") for m in INCLUDE_RE.finditer(data)]


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--wine-dir", default=os.path.join(REPO, "wine-12.0-rc1"),
                    help="wine source tree (default: %(default)s)")
    ap.add_argument("--upgrade", action="store_true",
                    help="replace EXISTING local headers with their wine-12 versions (never adds new files)")
    ap.add_argument("--apply", action="store_true",
                    help="with --upgrade: actually write the files (default: dry run with diffstat)")
    ap.add_argument("--list-missing", action="store_true",
                    help="also print wine headers that dows does not need at all")
    args = ap.parse_args()

    wine_inc = os.path.join(args.wine_dir, "include")
    if not os.path.isdir(wine_inc):
        sys.exit(f"error: no wine include tree at {wine_inc}")

    repo_idx = {}
    for r in INDEX_ROOTS:
        repo_idx.update(build_index(r, base=REPO))
    wine_idx = build_index(wine_inc)  # keys are wine-include-relative
    # wine headers include each other as <wine/xyz.h>; allow bare "xyz.h" for wine/ files
    wine_sub = {l[len("wine/"):]: rel for l, rel in wine_idx.items() if l.startswith("wine/")}

    def resolve(name, includer_rel):
        """Resolve an include name. Returns repo-relative real path or None.
        Wine-tree hits are returned as 'wine:<rel>'."""
        name = name.strip().replace("\\", "/")
        if name.startswith("/dows/"):  # VFS overlay (win.yaml)
            base = os.path.basename(name)
            for rel in repo_idx.values():
                if os.path.basename(rel).lower() == base.lower() and \
                        (rel.startswith("include/") or rel.startswith("idl/")):
                    return rel
            return None

        # walk up from the including file's dir to the repo root
        d = os.path.dirname(includer_rel)
        while True:
            cand = os.path.normpath(os.path.join(d, name)) if d else name
            hit = repo_idx.get(cand.lower())
            if hit:
                return hit
            if d in ("", ".", REPO):
                break
            parent = os.path.dirname(d)
            if not parent or parent == d:
                break
            d = parent

        # bare name against include/, idl/ and include/atl/ ( atl targets add include/atl to -I )
        for prefix in ("include/", "idl/", "include/atl/"):
            hit = repo_idx.get(prefix + name.lower())
            if hit:
                return hit

        # wine tree
        hit = wine_idx.get(name.lower())
        if hit:
            return "wine:" + hit
        if name.lower().startswith("wine/"):
            hit = wine_sub.get(name.lower()[len("wine/"):])
            if hit:
                return "wine:" + hit
        return None

    # ---- collect root includes from dows sources ----
    queue = []  # (include_name, path_of_including_file, repo-relative)
    for root_dir in SCAN_ROOTS:
        for dirpath, _d, files in os.walk(os.path.join(REPO, root_dir)):
            for fn in files:
                if os.path.splitext(fn)[1].lower() not in SOURCE_EXTS:
                    continue
                p = os.path.join(dirpath, fn)
                rel = os.path.relpath(p, REPO)
                for inc in extract_includes(p):
                    queue.append((inc, p, rel))

    # ---- BFS the include graph ----
    need_wine = {}     # wine relpath (real case) -> needed & available in wine
    local_seen = set() # repo-relative paths of local headers traversed (needed)
    seen = set()       # real path (repo-relative or wine:rel)
    unresolved = {}    # include name -> set of repo-relative includers

    while queue:
        inc, path, rel = queue.pop()
        hit = resolve(inc, rel)
        if hit is None:
            unresolved.setdefault(inc, set()).add(rel)
            continue
        if hit in seen:
            continue
        seen.add(hit)
        if hit.startswith("wine:"):
            wrel = hit[len("wine:"):]
            need_wine[wrel.lower()] = wrel
            path = os.path.join(wine_inc, wrel)
            origin = os.path.relpath(path, REPO).replace(os.sep, "/")
        else:
            path = os.path.join(REPO, hit)
            origin = hit
            local_seen.add(hit)
        if os.path.splitext(path)[1].lower() not in SOURCE_EXTS:
            continue
        try:
            for inc2 in extract_includes(path):
                queue.append((inc2, path, origin))
        except OSError as e:
            print(f"warning: cannot read {path}: {e}", file=sys.stderr)

    # ---- classify ----
    available = sorted(need_wine.values())          # needed & present in wine 12

    # includes from wine headers that dows' build would have to provide itself
    missing = sorted(inc for inc, whos in unresolved.items()
                     if any(w.startswith("wine-") for w in whos)
                     and os.path.splitext(inc)[1].lower() in {".h", ".hpp", ".hxx", ".rh", ".idl"})
    other_missing = sorted(inc for inc, whos in unresolved.items()
                           if inc not in missing
                           and os.path.splitext(inc)[1].lower() in {".h", ".hpp", ".hxx", ".rh"})
    system_ = sorted(set(unresolved) - set(missing) - set(other_missing))

    print("== dows -> wine-12.0 header audit ==")
    print(f"source scan roots : {', '.join(SCAN_ROOTS)}")
    print(f"wine include tree : {wine_inc}")
    print()
    print(f"-- NEEDED headers only found in wine 12 (not in dows): {len(available)} --")
    for h in available:
        tag = "non-header" if os.path.splitext(h)[1].lower() not in COPY_EXTS else "not in dows"
        print(f"  [{tag:>10s}] {h}")
    print()
    print(f"-- needed by wine headers but MISSING from dows & wine include ({len(missing)}) --")
    for h in missing:
        print(f"  {h}   (from: {', '.join(sorted(w for w in unresolved[h] if w.startswith('wine-')))})")
    print()
    print(f"-- unresolved project-style includes elsewhere ({len(other_missing)}) --")
    for h in other_missing:
        print(f"  {h}   (from: {', '.join(sorted(unresolved[h]))})")
    print()
    print(f"-- unresolved includes treated as system/external: {len(system_)} --")
    for h in system_:
        print(f"  {h}")

    if args.list_missing:
        unneeded = sorted(rel for lower, rel in wine_idx.items()
                          if lower not in need_wine and os.path.splitext(rel)[1].lower() in COPY_EXTS)
        print()
        print(f"-- wine 12 headers NOT needed by dows: {len(unneeded)} --")
        for h in unneeded:
            print(f"  {h}")

    # ---- upgrade: replace existing local headers with wine-12 versions ----
    if args.upgrade:
        # local headers are repo-relative ("include/winnt.h"); wine index keys
        # are relative to wine's include dir ("winnt.h")
        upgrades = sorted(hit for hit in local_seen
                          if hit.lower().removeprefix("include/") in wine_idx)
        print()
        print(f"-- UPGRADE: needed headers that exist locally AND in wine 12: {len(upgrades)} --")
        plan = []   # (local_rel, wine_rel, added, removed)
        for hit in upgrades:
            if hit in STUB_HEADERS:
                print(f"  [stub-skip  ] {hit}   (deliberate dows stub, kept as-is)")
                continue
            wrel = wine_idx[hit.lower().removeprefix("include/")]
            lpath = os.path.join(REPO, hit)
            wpath = os.path.join(wine_inc, wrel)
            lt = open(lpath, "rb").read().decode("utf-8", "replace").splitlines()
            wt = open(wpath, "rb").read().decode("utf-8", "replace").splitlines()
            if lt == wt:
                print(f"  [identical ] {hit}")
                continue
            added = removed = 0
            for line in difflib.unified_diff(lt, wt, lineterm="", n=0):
                if line.startswith("+++") or line.startswith("---"):
                    continue
                if line.startswith("+"):
                    added += 1
                elif line.startswith("-"):
                    removed += 1
            plan.append((hit, wrel, added, removed))
            print(f"  [update    ] {hit:30s} +{added:<5d} -{removed:<5d} "
                  f"({len(lt)} -> {len(wt)} lines)")
        if plan:
            print(f"  total: +{sum(a for _, _, a, _ in plan)} -{sum(r for _, _, _, r in plan)} "
                  f"across {len(plan)} files")
        if args.apply:
            print()
            print("-- applying --")
            for hit, wrel, _, _ in plan:
                shutil.copy2(os.path.join(wine_inc, wrel), os.path.join(REPO, hit))
                print(f"  replaced: {hit}")
            print(f"replaced {len(plan)} headers")
        else:
            print("\n(dry run - re-run with --upgrade --apply to replace)")


if __name__ == "__main__":
    main()
