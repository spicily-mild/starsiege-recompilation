"""Where our source stands on the lines the studio's 1999 tool builds name.

    python3 reference/TexTable/lines.py [FILE.cpp ...]        # from the repository's root

TexTable.exe and RemapArt.exe were built with asserts on, so each assert site carries its source file, its
line and its message (asserts.tsv here and in ../RemapArt).  For every such site this finds the assert with
that message in src/ and prints our line beside the tool's, our `//@` marker lines not counted.  +0 means the
text up to there has the 1999 file's line count; a step between two sites means lines were added (+) or are
missing (-) between them.  With no FILE: one line per file; with FILEs: every site of those files.
"""
import collections, glob, os, re, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
files = collections.defaultdict(list)
for p in glob.glob(os.path.join(ROOT, "src", "**", "*"), recursive=True):
    if os.path.isfile(p):
        files[os.path.basename(p).lower()].append(p)
sites = collections.defaultdict(set)
for tsv, tag in (("reference/TexTable/asserts.tsv", "TexTable"), ("reference/RemapArt/asserts.tsv", "RemapArt")):
    for l in open(os.path.join(ROOT, tsv), errors="replace").read().split("\n")[1:]:
        p = l.split("\t")
        if len(p) >= 4 and p[2].strip().isdigit():
            sites[p[1].replace("\\", "/").split("/")[-1].lower()].add((int(p[2]), tag, p[3]))
want = [w.lower() for w in sys.argv[1:]]
for base in sorted(sites):
    if want and base not in want:
        continue
    if len(files.get(base, [])) != 1:
        print("%-18s %s" % (base, "not in src/" if not files.get(base) else "several files of that name"))
        continue
    path = files[base][0]
    t = open(path, errors="replace").read().split("\n")
    mark = [1 if re.match(r"\s*//@", x) else 0 for x in t]
    ours, i = [], 0                       # every assert of ours: (the line its invocation ends on, its text)
    while i < len(t):
        if re.search(r"\bAssert(Fatal|Warn|ISV|Message)\s*\(", t[i]) and not t[i].lstrip().startswith("#define"):
            e = i
            while e < len(t) - 1 and ");" not in t[e]:
                e += 1
            ours.append((e + 1, re.sub(r'"\s*"', "", " ".join(x.strip() for x in t[i:e + 1]))))
            i = e + 1
        else:
            i += 1
    rows = []
    for line, tag, msg in sorted(sites[base]):
        c = [e for e, x in ours if msg[:60] in x]
        if not c:
            rows.append((line, tag, None, None, msg))
            continue
        e = min(c, key=lambda e: abs(e - sum(mark[:e]) - line))
        rows.append((line, tag, e, e - sum(mark[:e]) - line, msg))
    ds = [d for _, _, _, d, _ in rows]
    print("%-18s %3d sites  %s" % (base, len(rows), "every site on the 1999 line" if all(d == 0 for d in ds) else
                                   "differs: " + " ".join("?" if d is None else "%+d" % d for d in ds)))
    if want:
        for line, tag, e, d, msg in rows:
            print("   %-8s line %5d  ours %s  %s" % (tag, line, "not found      " if e is None else "%5d (%+d)" % (e, d), msg[:70]))
