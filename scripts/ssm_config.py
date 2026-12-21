#!/usr/bin/env python3
"""Write an ssm config for one build variant beside ./ssm.json, from the machine's tool paths.

    python3 scripts/ssm_config.py VARIANT --bc DIR --wine-template DIR [--tasm DIR] [--work DIR] [--out FILE]

VARIANT is one of VARIANTS: the originals to compare with and the flags that build them.  The variants
differ in one file's flags (`file_flags`), so every other object is the same and the object cache
serves both.  One config serves every release the tree builds: `exe` is the variant's 1.003, and each
entry of ssm.json's `builds` (`bin/ssm --build 1004`, or SSM_BUILD=1004) gets the variant's original of
that release.  The config is written in the repository's root (ssm takes the root from the config's
directory; ssm.*.json is ignored by git), ssm.<VARIANT>.json unless --out says otherwise; point
SSM_CONFIG at it.  It also downloads the prebuilt engine libraries the link needs
(scripts/fetch_libs.py).  Used by the CI workflow and the Dockerfile's ssm-config.
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fetch_libs  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# variant: {file under src: flags}; its originals are reference/exe/Starsiege_<release>_<variant>.exe
# (reference/exe/README.md)
VARIANTS = {
    "ssp": {},
    "dynamix": {"engine/Dgfx/code/glLoader.cpp": "-DSTARSIEGE_DYNAMIX"},
}
DEFAULT_RELEASE = "1003"                 # the build ssm.json's own keys describe


def original(release, variant):
    return "reference/exe/Starsiege_%s_%s.exe" % (release, variant)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("variant", choices=sorted(VARIANTS))
    ap.add_argument("--bc", required=True, help="Borland C++ 5.02's directory")
    ap.add_argument("--wine-template", required=True, help="the wine prefix ssm copies from")
    ap.add_argument("--tasm", help="Turbo Assembler's directory (default: TASM beside --bc)")
    ap.add_argument("--work", help="ssm's scratch (default: /dev/shm/ssm-<uid>/<checkout>)")
    ap.add_argument("--out", help="the config to write (default: ssm.VARIANT.json in the root)")
    a = ap.parse_args()

    exe, file_flags = original(DEFAULT_RELEASE, a.variant), VARIANTS[a.variant]
    bc = os.path.abspath(a.bc)
    with open(os.path.join(ROOT, "ssm.json")) as f:
        c = json.load(f)
    c["exe"] = exe
    for release, b in c.get("builds", {}).items():
        b["exe"] = original(release, a.variant)
    c["bc"] = bc
    c["libs"] = [p.replace("/path/to/BC5", bc) for p in c["libs"]]
    fetch_libs.fetch()
    c["wine_template"] = os.path.abspath(a.wine_template)
    if a.tasm:
        c["tasm"] = os.path.abspath(a.tasm)
    if a.work:
        c["work"] = a.work
    if file_flags:
        c["file_flags"] = dict(c.get("file_flags", {}), **file_flags)
    c.pop("kuna", None)
    out = a.out or os.path.join(ROOT, "ssm.%s.json" % a.variant)
    if os.path.dirname(os.path.abspath(out)) != ROOT:
        sys.exit("ssm_config: %s must be in the repository's root (%s)" % (out, ROOT))
    with open(out, "w") as f:
        json.dump(c, f, indent=1)
    print("ssm_config: %s (%s) -> %s" % (a.variant, ", ".join(
        [exe] + [b["exe"] for _, b in sorted(c.get("builds", {}).items())]), out))


if __name__ == "__main__":
    main()
