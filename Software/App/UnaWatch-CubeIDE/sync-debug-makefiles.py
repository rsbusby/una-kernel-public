#!/usr/bin/env python3
"""Bring the generated, gitignored Debug-STM32U5A5 makefiles up to date.

CubeIDE writes one subdir.mk per source directory, naming every source file,
plus objects.list. When a kernel upgrade adds a .c/.cpp file those lists are
stale until CubeIDE regenerates them, and a command-line `make` then fails to
link. This script does the two edits that are otherwise done by hand:

  * add every source file added since a git ref to its directory's subdir.mk
    (CPP_SRCS/C_SRCS, OBJS, *_DEPS, and a copy of a sibling's build rule) and
    to objects.list;
  * set the BUILD_VERSION define in every subdir.mk.

Usage (from anywhere):
  sync-debug-makefiles.py --since v1.9.0 --version 1.10.0 [--dry-run]

--since   a ref (tag/commit) the makefiles were last in step with. Only files
          *added* after it are touched, so files CubeIDE deliberately excludes
          are not pulled in.
--version replace BUILD_VERSION="..." everywhere. Optional.

Safe to run twice: a file already listed is skipped.
"""
import argparse
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEBUG = os.environ.get("UNA_DEBUG_DIR") or os.path.join(HERE, "Debug-STM32U5A5")
REPO = subprocess.check_output(["git", "-C", HERE, "rev-parse", "--show-toplevel"], text=True).strip()


def added_sources(since):
    out = subprocess.check_output(
        ["git", "-C", REPO, "diff", "--name-only", "--diff-filter=A", since, "HEAD", "--", "Software"],
        text=True,
    )
    return [os.path.join(REPO, p) for p in out.split() if p.endswith((".c", ".cpp"))]


def find_subdir_mk(src):
    """The subdir.mk whose rules name files in the same directory as src."""
    want = os.path.dirname(src)
    for root, _, files in os.walk(DEBUG):
        if "subdir.mk" not in files:
            continue
        path = os.path.join(root, "subdir.mk")
        with open(path) as f:
            text = f.read()
        for m in re.finditer(r"^\S+\.o: (\S+)/[^/\s]+\.(?:c|cpp) ", text, re.M):
            if os.path.realpath(m.group(1)) == os.path.realpath(want):
                return path, text
    return None, None


def add_to_subdir(path, text, src, rel_dir):
    base, ext = os.path.splitext(os.path.basename(src))
    kind = "CPP" if ext == ".cpp" else "C"
    obj = f"./{rel_dir}/{base}.o"
    if f"{obj} " in text or f"{obj}\n" in text:
        return text, None

    # Sibling rule of the same language to copy the compile command from.
    rule_re = re.compile(rf"^{re.escape(rel_dir)}/(\S+)\.o: (\S+/)\1{re.escape(ext)} [^\n]*\n\t[^\n]*\n", re.M)
    sib = rule_re.search(text)
    if not sib:
        raise RuntimeError(f"{path}: no {ext} rule to copy")
    rule = sib.group(0)
    rule = rule.replace(f"{rel_dir}/{sib.group(1)}.o", f"{rel_dir}/{base}.o")
    rule = rule.replace(f"{sib.group(2)}{sib.group(1)}{ext}", f"{sib.group(2)}{base}{ext}")

    def add_line(t, var, line):
        pat = re.compile(rf"^{var} \+= \\\n(?:.*\\\n)*.*$", re.M)
        m = pat.search(t)
        if not m:
            raise RuntimeError(f"{path}: no {var} block")
        block = m.group(0)
        # The block's last line ends without a backslash; give it one.
        lines = block.split("\n")
        lines[-1] = lines[-1].rstrip() + " \\"
        lines.append(line + " ")
        return t[: m.start()] + "\n".join(lines) + t[m.end():]

    src_line = src
    text = add_line(text, f"{kind}_SRCS", src_line)
    text = add_line(text, "OBJS", obj)
    text = add_line(text, f"{kind}_DEPS", f"./{rel_dir}/{base}.d")
    # Rules sit before the trailing "clean:" line.
    idx = text.index("\nclean: ")
    text = text[:idx] + "\n" + rule.rstrip("\n") + text[idx:]
    # And the clean rule, so `make clean` removes the new object too.
    m = re.search(r"^\t-\$\(RM\) [^\n]*$", text, re.M)
    if m:
        extra = " ".join(f"./{rel_dir}/{base}{e}" for e in (".cyclo", ".d", ".o", ".su"))
        text = text[: m.end()] + " " + extra + text[m.end():]
    return text, obj


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--since")
    ap.add_argument("--version")
    ap.add_argument("--dry-run", action="store_true")
    a = ap.parse_args()
    if not a.since and not a.version:
        ap.error("give --since and/or --version")
    if not os.path.isdir(DEBUG):
        sys.exit(f"{DEBUG} does not exist: nothing to sync (CubeIDE has not generated it)")

    new_objs = []
    if a.since:
        for src in added_sources(a.since):
            path, text = find_subdir_mk(src)
            if not path:
                print(f"skip   {os.path.relpath(src, REPO)} (no subdir.mk for its directory; not part of this build)")
                continue
            rel_dir = os.path.relpath(os.path.dirname(path), DEBUG)
            new_text, obj = add_to_subdir(path, text, src, rel_dir)
            if obj is None:
                print(f"have   {os.path.relpath(src, REPO)}")
                continue
            print(f"add    {os.path.relpath(src, REPO)} -> {os.path.relpath(path, DEBUG)}")
            new_objs.append(obj)
            if not a.dry_run:
                with open(path, "w") as f:
                    f.write(new_text)

        objlist = os.path.join(DEBUG, "objects.list")
        with open(objlist) as f:
            content = f.read()
        add = [o for o in new_objs if f'"{o}"' not in content]
        if add and not a.dry_run:
            with open(objlist, "a") as f:
                if not content.endswith("\n"):
                    f.write("\n")
                for o in add:
                    f.write(f'"{o}"\n')

    if a.version:
        count = 0
        pat = re.compile(r"'-DBUILD_VERSION=\"[^\"]*\"'")
        new = f"'-DBUILD_VERSION=\"{a.version}\"'"
        for root, _, files in os.walk(DEBUG):
            if "subdir.mk" in files:
                p = os.path.join(root, "subdir.mk")
                with open(p) as f:
                    t = f.read()
                t2 = pat.sub(new, t)
                if t2 != t:
                    count += 1
                    if not a.dry_run:
                        with open(p, "w") as f:
                            f.write(t2)
        print(f"BUILD_VERSION -> {a.version} in {count} subdir.mk files")

    if a.dry_run:
        print("(dry run: nothing written)")


if __name__ == "__main__":
    main()
