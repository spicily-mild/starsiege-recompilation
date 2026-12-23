#!/usr/bin/env python3
"""Compile a probe unit with the project's flags and include path and print every segment-relative (ABS) fixup of
its segments in record order with its target as the object names it: an external (EXTDEF: a symbol, one group of
its own in the linked relocation table) or one of the unit's own segments (one group per segment).

usage: python3 reference/image/probes/fixups.py FILE.cpp [-DNAME ..]"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, ROOT)
from ssm import bcc, config, omf  # noqa


def main():
    src = os.path.abspath(sys.argv[1])
    defs = [a for a in sys.argv[2:] if a.startswith("-D")]
    cfg = config.Config()
    prefix = bcc.prefix_up(cfg, 41)
    out = os.path.join(cfg.work, "probe-fixups", os.path.splitext(os.path.basename(src))[0] + ".obj")
    obj, log, _ = bcc.compile_one(cfg, src, prefix, extra=list(bcc.PLAIN) + defs, out=out)
    if log:
        print(log)
    if not obj:
        return
    for o in omf.load(obj):
        procs = sorted((s.name, off, name) for s, off, ln, name in o.procs)
        for s in o.sections:
            for f in s.records:
                if f[1] != omf.ABS:
                    continue
                t = f[2]
                where = max((p for p in procs if p[0] == s.name and p[1] <= f[0]), default=(None, None, "?"), key=lambda p: p[1])[2]
                kind = ("external %s" % t) if isinstance(t, str) else ("virtual segment %s" % t.name if t.virtual
                                                                       else "own segment %s +0x%x" % (t.name, f[3]))
                print("%-8s +0x%04x  %-28s %s" % (s.name, f[0], where[:28], kind))


main()
