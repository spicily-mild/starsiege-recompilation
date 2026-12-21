#!/usr/bin/env python3
"""Compile a probe unit with the project's flags and include path and print its virtual code segments in
object order, one line per block (a run of one class's members), with the members of each block.

usage: python3 reference/image/probes/blocks.py FILE.cpp [--all] [--asm]
  --all: every virtual segment, not only CODE ones (type descriptors, vtables)
  -D...: passed to bcc32 (several allowed)"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
from ssm import asm, bcc, config, omf  # noqa


def cls(name):
    n = asm.demangle(name)
    m = re.match(r"(.*?)::[^:]*$", n.split("(")[0])
    return m.group(1) if m else n


def main():
    src = os.path.abspath(sys.argv[1])
    defs = [a for a in sys.argv[2:] if a.startswith("-D")]
    cfg = config.Config()
    prefix = bcc.prefix_up(cfg, 41)
    out = os.path.join(cfg.work, "probe-blocks", os.path.splitext(os.path.basename(src))[0] + ".obj")
    extra = list(bcc.PLAIN) + defs
    obj, log, _ = bcc.compile_one(cfg, src, prefix, extra=extra, out=out)
    if log:
        print(log)
    if not obj:
        return
    prev = None
    for o in omf.load(obj):
        for s in o.sections:
            if not s.virtual or not s.size:
                continue
            if s.cls != "CODE" and "--all" not in sys.argv:
                continue
            c = cls(s.name) if s.cls == "CODE" else asm.demangle(s.name)
            if c != prev:
                print("BLOCK", c)
                prev = c
            print("   ", s.size, asm.demangle(s.name))


main()
