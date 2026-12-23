#!/usr/bin/env python3
"""Checks for `ssm alloc` (ssm/alloc.py): the allocator's table read out of bcc32 under winedbg's gdb.

Skips (exit 0) when winedbg or gdb is missing.  Run from the checkout: python3 scripts/test_alloc.py"""
import os
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
os.chdir(ROOT)

from ssm import alloc, config  # noqa: E402

FILE = "src/game/code/ssMountableTypes.cpp"
WHAT = "ssDescribeSingleMountedType"     # MATCH at 0x0041a5a4: i EDX, slot EAX, matchingBitCount and descriptionTag EBX
# (two loops, four named candidates, no stand-in; registerOrReplaceEntry served until its `(void) manager;` went)
# a variant that breaks the match: descriptionTag declared (and zeroed) at the top, live across the first loop
BREAK = (("   Int32 matchingBitCount = 0;", "   Int32 descriptionTag = 0;\n   Int32 matchingBitCount = 0;"),
         ("   Int32 descriptionTag = 0;\n   for(", "   for("))


# functions appended to FILE's text for the counting rule (m is mentioned only where each case puts it)
PROBES = r'''
void probeG( int );
int probeH( int );

int probeBreakElse( int *p, int n, int k, int m )
{
   int s = 0;
   while( n > 0 )
   {
      n--;
      if( p[ n ] == k )
      {
         s = probeH( s );
         break;
      }
      else
      {
         probeG( m ); probeG( m ); probeG( m );
      }
   }
   return s;
}

int probePlainElse( int *p, int n, int k, int m )
{
   int s = 0;
   while( n > 0 )
   {
      n--;
      if( p[ n ] == k )
         s = probeH( s );
      else
      {
         probeG( m ); probeG( m ); probeG( m );
      }
   }
   return s;
}

int probeThenReturn( int k, int m )
{
   int s = probeH( k );
   if( s == k )
   {
      probeG( m ); probeG( m ); probeG( m );
      return s;
   }
   return probeH( s );
}

int probeCaseSink( int *p, int n, int k, int m )
{
   int s = 0;
   while( n > 0 )
   {
      n--;
      switch( p[ n ] )
      {
         case 5:
            if( p[ n - 1 ] == k )
               continue;
         case 1:
         case 2:
            probeG( m ); probeG( m ); probeG( m );
            break;
         default:
            continue;
      }
   }
   return s;
}

int probeTernAnd( int c, int k, int m )
{
   int s = probeH( c );
   s = s ? probeH( m ) + probeH( m ) : probeH( k );
   if( s == k && probeH( m ) == m )
      probeG( s );
   return s + ( c && m );
}

struct ProbeS4 { int v; };
ProbeS4 *probeSrc( int k );
void probeUseS( ProbeS4 s );
int *probeFind( int k );
void probeUse5( int *a, int *b, int *c, int *d, int *e );

int probeStructLocal( int k )
{
   ProbeS4 sw = *probeSrc( k );
   probeUseS( sw );
   probeUseS( sw );
   return k;
}

void probeNoStackParam( int k, int j )
{
   int *a = probeFind( k ); int *b = probeFind( j ); int *c = probeFind( k + 1 ); int *d = probeFind( j + 1 );
   int *e = probeFind( 7 );
   probeUse5( a, b, c, d, e ); probeUse5( a, b, c, d, e );
}

int probeConst()
{
   return 3;
}

void probeStackParam( int k, int j, int m, int n )
{
   int *a = probeFind( k ); int *b = probeFind( j ); int *c = probeFind( m ); int *d = probeFind( n );
   int *e = probeFind( 7 );
   probeUse5( a, b, c, d, e ); probeUse5( a, b, c, d, e );
}
'''


def check(ok, what):
    print("%s  %s" % ("ok  " if ok else "FAIL", what))
    return bool(ok)                                  # a truthy offset ANDed into good could give 0


def _table(n):
    return alloc.parse(["SORTED"] + ["T %d %d 0 0 0 0 %x 00 09 01 02 4 v%d" % (k, (100 - k) * 256, 0x1000 + k, k)
                                     for k in range(n)])


def section_table_fast():
    """--table/--rewrite/--ranges without a compiler: creation order, the tie group at the cut, SPEC parsing (heads,
    @P, outs, pad@P), the colouring model's reasons, live-range spans, the ranges log."""
    good = True
    # 40 entries: c0..c1 made in the loop pass (not on the record list), then the list in order; w falls, a tie of
    # 4 at the cut (#29..#32), one address-taken entry below the cut
    rows = []
    for k in range(40):
        w = (100 - k) * 256 if k < 29 else 70 * 256 if k < 33 else (60 - k) * 256
        flags = 0x29 if k == 36 else 0x09
        rows.append("T %d %d 0 0 0 0 %x 00 %02x 01 02 4 v%d" % (k, w, 0x1000 + k, flags, k))
    srt = alloc.parse(["SORTED"] + rows)["SORTED"]
    counted = [srt[30], srt[2]] + [e for k, e in enumerate(srt) if k not in (30, 2)]
    cnt = alloc.parse(["COUNTED"] + ["T %d %d 0 0 0 0 %x 00 %02x 01 02 4 %s" % (i, e.w, e.rec, e.flags, e.name)
                                     for i, e in enumerate(counted)])["COUNTED"]
    recs = [["%x" % e.rec, "00", "09", "01", "02", "00", "05/4", e.name] for e in srt]          # the list: declaration order
    t = {"dump": {"SORTED": srt, "COUNTED": cnt, "R": recs}}
    made = alloc.creation(t)
    good &= check(made[srt[30].rec] == (0, "loop pass") and made[srt[2].rec] == (1, "loop pass")
                  and made[srt[0].rec] == (2, "list"), "creation: the loop-pass entries first, then the list (%s)"
                  % [made[srt[k].rec] for k in (30, 2, 0)])
    ties = alloc.cut_ties(srt, made)
    good &= check([k for _, k in ties] == [30, 29, 31, 32], "the tie at the cut in creation order: v30 (c0) first (%s)"
                  % [k for _, k in ties])
    order, outs, pads, words = alloc.rewrite_order("v5,c0", srt, made)
    good &= check(order[:3] == [5, 30, 0] and sorted(order) == list(range(40)), "SPEC: names and cN are the new head (%s)" % order[:4])
    order, outs, pads, words = alloc.rewrite_order("v35@3,-v1", srt, made)
    good &= check(order[3] == 35 and order[31] == 1 and order[:3] == [0, 2, 3], "SPEC: @P places, -x goes just below the "
                  "cut (%s)" % order[:5])
    order, outs, pads, words = alloc.rewrite_order("pad@10", srt, made)
    good &= check(order == list(range(40)) and pads[10] is None and pads[:10] == list(range(10)) and pads[11] == 10
                  and len(pads) == 41 and any("v30 #30 -> #31: below the cut" in w for w in words),
                  "SPEC: pad@10 is one entry more at 10, no record borrowed: the real order as it was, v10.. one place "
                  "down, v30 pushed below the cut (%s; %s)" % (pads[8:12], words))
    order, outs, pads, words = alloc.rewrite_order("pad@20,pad@20,v35@3", srt, made)
    good &= check(pads[20] is None and pads[21] is None and order[3] == 35 and pads[3] == 3,
                  "SPEC: two pads at one place sit at 20 and 21; positions are the final table's (%s)" % pads[18:23])
    try:
        alloc.rewrite_order("pad@31", srt, made)
        good &= check(False, "SPEC: a pad below the cut is refused (it changes nothing)")
    except SystemExit as x:
        good &= check("below the cut" in str(x), "SPEC: a pad below the cut is refused (it changes nothing)")
    gdb = alloc.pad_script(pads)
    good &= check("set *(int*)0x%x = 31" % alloc.COUNT in gdb and "set *(int*)0x4a0174 = -1" in gdb and "set $edi = $pedi" in gdb
                  and "set *(unsigned char*)($px29 + 5) = 31" in gdb and "set *(unsigned char*)($px30 + 5) = 31" in gdb,
                  "pad_script: the count, the mask, the parameter mask, the entries pushed past the cut get index 31")
    short = alloc.pad_script([0, None, 1, 2])
    good &= check("set *(int*)0x%x = 4" % alloc.COUNT in short and "set *(int*)0x4a0174 = 15" in short
                  and "= -1\nset *(int*)(0x%x) = 0x%x" % (alloc.TABLE + 24, alloc.PAD_BASE) in short,
                  "pad_script: a table under 31 grows by the pad (count 4, mask 15), the pad weighs -1 and has a "
                  "synthetic record")
    # --propose's single uses: the original stores an inline's parameter to a slot and loads it once (buildMapObjectList's
    # `add eax,0x48; mov [esp+S],eax; mov edx,[esp+S]; mov ecx,[edx]`), ours keeps it in EAX
    from ssm import live
    theirs = ["mov eax,DWORD PTR [ecx+esi*4]", "add eax,0x48", "mov DWORD PTR [esp+0x10],eax",
              "mov edx,DWORD PTR [esp+0x10]", "mov ecx,DWORD PTR [edx]", "mov DWORD PTR [esp+0x14],ecx",
              "push DWORD PTR [esp+0x14]", "push DWORD PTR [esp+0x18]"]
    ours = ["mov eax,DWORD PTR [ecx+esi*4]", "add eax,0x48", "mov edx,DWORD PTR [eax]"]
    pt = [live._parse(x) for x in theirs]
    po = [live._parse(x) for x in ours]
    fr = live._Frame(pt)
    st = []
    for k, (mn, ops) in enumerate(pt):
        st.append([fr.slot(o) for o in ops])
        fr.step(k, mn, ops, pt[k + 1] if k + 1 < len(pt) else None)
    once = alloc.written_once(pt, st)
    good &= check(once.get(0x10) == (2, [3]) and alloc.single_uses(pt, st) == {0x10: (2, 3)} and once.get(0x14, (0, []))[1] == [6, 7],
                  "--propose: a slot stored once and loaded once is a single use; one loaded twice is not (%s)" % once)
    b, r = alloc._counterpart_reg(pt, po, {0: 0, 1: 1, 4: 2}, 3, lambda k, i: st[k][i] == 0x10)
    good &= check((b, r) == (2, "EAX"), "--propose: the load followed to the instruction that uses it: ours has EAX "
                  "there (%s, %s)" % (b, r))
    spec, how = alloc.propose_spec([], [28, 29, 30], srt, made)
    good &= check(spec == "pad@28,pad@28,pad@28" and "pads going in" in how,
                  "--propose: outs that are the last three above the cut are three pads going in (%s)" % spec)
    spec, how = alloc.propose_spec([], [26], srt, made)
    good &= check(spec == "-c%d" % made[srt[26].rec][0] and "entries going out" in how,
                  "--propose: an out that is not the last above the cut goes out (%s; %s)" % (spec, how))
    full = {"dump": {"COUNTED": [None] * alloc.TABLE_MAX}}
    good &= check(alloc.pad_honesty(pads, full) and not alloc.pad_honesty(pads, t) and not alloc.pad_honesty(None, full),
                  "a pad in a full table says what it cannot simulate (the last-made record's entry)")
    from ssm import cli
    j = cli.join_dash_values(["alloc", "f", "x", "--rewrite", "-c41,-c42", "--show", "1", "--rewrite", "c1@3",
                              "--rewrite", "-con", "--layout"])
    good &= check(j == ["alloc", "f", "x", "--rewrite=-c41,-c42", "--show", "1", "--rewrite", "c1@3", "--rewrite=-con",
                        "--layout"], "--rewrite -c41,-c42: a SPEC that starts with `-` is taken, at any position (%s)" % j)
    perm = alloc.rewrite_perm(*alloc.rewrite_order("-v1", srt[:5], {e.rec: (k, "list") for k, e in enumerate(srt[:5])})[:2],
                              srt[:5])
    good &= check(any(b == 1 and w == -1 for a, b, w in perm), "SPEC: out of a table under 31 entries: no candidate (%s)" % perm)
    good &= check(alloc._spans([5, 3, 4, 9, 0]) == "3-5, 9", "live lines as spans")
    # a file-static function: the table's proc name is mangled (`@name$q..`), the object's unit plain
    # (ssRunCallbackOverSetMembers, 0x004adb90: --solve and --rewrite scored nothing, "the debugged compile failed")

    class U:
        def __init__(self, name, va):
            self.name, self.va, self.is_code = name, va, True
    units = [U("ssRunCallbackOverSet", 0x4ad910), U("ssRunCallbackOverSetMembers", 0x4adb90),
             U("@Vehicle@reorderChildrenAndNotify$qqrp13SSObjectEvent", 0x4adcbc)]
    res = {"units": units}
    hit = alloc.unit_hit(res, None, None, "@ssRunCallbackOverSetMembers$qqrp7Vehiclep13SSObjectEvent")
    good &= check([u.va for u in hit] == [0x4adb90], "a file-static function's mangled proc name finds its plain unit (%s)"
                  % [u.name for u in hit])
    hit = alloc.unit_hit(res, None, None, "@Vehicle@reorderChildrenAndNotify$qqrp13SSObjectEvent")
    good &= check([u.va for u in hit] == [0x4adcbc], "a member's mangled name: exactly that unit")
    good &= check(alloc._gap(1) == "1/256" and alloc._gap(767) == "3.00",
                  "a gap of 1/256 is not printed as 0.00 (%s, %s)" % (alloc._gap(1), alloc._gap(767)))
    # the colouring model: three entries; v2 conflicts with v0 and v1; the first three are taken by priority
    tab = []
    for l in ("T 0 2560 4 0 0 0 a0 00 01 01 02 4 a", "T 1 2304 4 0 1c00 0 a1 00 01 01 02 4 b", "T 2 512 3 0 0 0 a2 00 01 01 02 4 c"):
        e = alloc.TEntry(l.split())
        e.tkind = 3
        tab.append(e)
    got, why = alloc.colour_model(tab, 0x7f)
    regs = [alloc.REGS[(g & -g).bit_length() - 1] if g else "-" for g in got]
    good &= check(regs == ["EAX", "EBX", "EDX"], "the colouring model: lowest free, a constraint refusing EAX,EDX,ECX (%s)" % regs)
    good &= check("refuses EAX,EDX,ECX" in why[1] and "EBX" in why[1], "the model's reason in words (%s)" % why[1])
    lines = ["PASS 1", "W 1 0 0 0", "PASS 2", "ENTER", "W 10 05 3 10004d", "I 3 0", "LEAVE", "W 11 05 1 100050",
             "COLSTART", "T 0 2560 4 0 0 0 a0 00 09 01 02 4 3 a", "T 1 512 1 0 0 0 a1 00 09 01 02 4 3 b", "CPU 5",
             "AVAIL 7f", "ARR a0 0", "END"]
    r = alloc.parse_ranges(lines)
    good &= check(r and len(r["tab"]) == 2 and r["tab"][0].tkind == 3 and r["arrivals"] == [(0xa0, 0)]
                  and [n[0] for n in r["nodes"]] == [77, 80] and r["nodes"][0][2] == [(3, 0)],
                  "parse_ranges: the table at the colouring, arrivals, the last pass's nodes with lines and sets (%s)"
                  % (r and r["nodes"]))
    return good


CUT_TEXT = """
void f( Vehicle *v, Int32 n )
{
   Int32 half = n >> 1;
   Thing *a = v->first();
   a->go( half );
   if( n )
   {
      Int32 radius = n;
      g( radius, radius );
   }
   else
      g( half, 0 );
   Thing *b = v->second();
   b->go( 1 );
   for( Int32 i = 0; i < n; i++ )
      g( i, 0 );
   for( Int32 j = 0; j < n; j++ )
      g( j, 1 );
}

void h( void *t )
{
   Task *task = (Task *) t;
   task->a = 1;
   task->b = 2;
   task->run();
}
"""


def section_cut_fast():
    """--cut without a compiler (2026-12-08): the trials (every positive entry inside the cut out, pads at three places
    once and twice, the first entries below the cut in at its last place), a SPEC's position that is no whole number
    and a pad below the cut said in words, the merge candidates from the source and a ranges log."""
    good = True
    rows = ["T %d %d 0 0 0 0 %x 00 09 01 02 4 v%d" % (k, (100 - k) * 256 if k != 5 else -1, 0x1000 + k, k)
            for k in range(40)]
    srt = alloc.parse(["SORTED"] + rows)["SORTED"]
    cnt = alloc.parse(["COUNTED"] + rows)["COUNTED"]
    t = {"dump": {"SORTED": srt, "COUNTED": cnt, "R": [["%x" % e.rec, "00", "09", "01", "02", "00", "05/4", e.name]
                                                       for e in srt]}}
    tr = alloc.cut_specs(t)
    g = Counter(x[0] for x in tr)
    good &= check(g["fewer"] == 30 and g["more"] == 6 and g["tie"] == alloc.CUT_BELOW and ("fewer", "-c5", "v5 #5")
                  not in tr and ("more", "pad@29,pad@29", "two entries more at #29") in tr and tr[-1][1] == "c36@30",
                  "--cut: 30 entries out (not the one of weight -1), 6 pads, two at the cut's last place as pad@29 twice, "
                  "the first six below the cut in at #30 (%s; %s)" % (dict(g), tr[-1]))
    made = alloc.creation(t)
    for spec, words in (("c30@2.6", "whole number"), ("pad@x", "whole number"), ("pad@30,pad@30", "below the cut")):
        try:
            alloc.rewrite_order(spec, srt, made)
            good &= check(False, "--rewrite %s: refused in words" % spec)
        except SystemExit as x:
            good &= check(words in str(x), "--rewrite %s: a usage message, no traceback (%s)" % (spec, str(x)[:70]))
        except Exception as x:
            good &= check(False, "--rewrite %s: a usage message, not %r" % (spec, x))
    text = CUT_TEXT.strip("\n") + "\n"

    class Seg:
        def __init__(self, line):
            self.line = line

    class FnStub:
        segs = [Seg(3), Seg(19)]
    c, why = alloc.merge_candidates({"fn": FnStub(), "dump": {}}, None, text)
    pairs = [(p["x"], p["y"]) for p in c["pairs"]] if c else why
    good &= check(c and ("half", "radius") in pairs and ("a", "b") in pairs and c["key"] == "f",
                  "--cut candidates from the source: half/radius (radius's life sits in the arm half is not used in), "
                  "a/b (%s)" % pairs)
    good &= check(c and [(p["x"], p["y"], p["adjacent"]) for p in c["counters"]] == [("i", "j", True)],
                  "--cut candidates: the sibling loops' counters (%s)" % (c and c["counters"]))
    c2, _ = alloc.merge_candidates({"fn": type("F", (), {"segs": [Seg(22)]})(), "dump": {}}, None, text)
    good &= check(c2 and c2["member"] and c2["member"][0]["local"] == "task" and c2["member"][0]["free"],
                  "--cut candidates: a free function's void * parameter cast once into `task`: a member function "
                  "candidate (%s)" % (c2 and c2["member"]))
    # with a ranges log: registers by place, and a pair the compiler has live together is dropped
    def te(k, w, conf, name):
        e = alloc.TEntry(("T %d %d %x 0 0 0 %x 00 09 01 02 4 %s" % (k, w, conf, 0xb0 + k, name)).split())
        e.tkind = 3
        return e
    tab = [te(0, 2560, 0b001, "half"), te(1, 2304, 0b010, "radius"), te(2, 2000, 0b100, "a"), te(3, 1900, 0b1100, "b")]
    tab[2].conflicts = 0b1100
    sorted_ = alloc.parse(["SORTED"] + ["T %d %d 0 0 0 0 %x 00 09 01 02 4 %s" % (e.k, e.w, 0x500 + e.k, e.name) for e in tab])["SORTED"]
    col = alloc.parse(["COLOURED"] + ["T %d %d 0 %x 0 0 %x 00 09 01 02 4 %s" % (e.k, e.w, g_, 0x500 + e.k, e.name)
                                      for e, g_ in zip(tab, (1, 1, 8, 16))])["COLOURED"]
    r = {"tab": tab, "nodes": [[3, 0b1, [], 1], [9, 0b10, [], 1], [4, 0b100, [], 1], [14, 0b1000, [], 1]]}
    c3, _ = alloc.merge_candidates({"fn": FnStub(), "dump": {"SORTED": sorted_, "COLOURED": col}}, r, text)
    got = [(p["x"], p["y"], p["rx"], p["ry"], p["same"]) for p in c3["pairs"]] if c3 else None
    good &= check(got and got[0] == ("half", "radius", "EAX", "EAX", True) and not any(p[:2] == ("a", "b") for p in got),
                  "--cut candidates with the ranges log: half and radius in one register first; a and b, live together "
                  "in the compiler's conflicts, dropped (%s)" % got)
    # two bare counters of loops apart (onConnectionAccepted's i and k, 2026-12-09): a pair, marked, and first with ONE
    # ENTRY FEWER when the colouring gives both one register, even before a heavier pair of one register
    ctext = COUNTER_TEXT.strip("\n") + "\n"
    ctab = [te(0, 2560, 0b001, "a"), te(1, 2304, 0b010, "b"), te(2, 1000, 0b100, "i"), te(3, 900, 0b1000, "k")]
    csorted = alloc.parse(["SORTED"] + ["T %d %d 0 0 0 0 %x 00 09 01 02 4 %s" % (e.k, e.w, 0x500 + e.k, e.name)
                                        for e in ctab])["SORTED"]
    ccol = alloc.parse(["COLOURED"] + ["T %d %d 0 %x 0 0 %x 00 09 01 02 4 %s" % (e.k, e.w, g_, 0x500 + e.k, e.name)
                                       for e, g_ in zip(ctab, (1, 1, 8, 8))])["COLOURED"]
    cr = {"tab": ctab, "nodes": [[3, 0b1, [], 1], [5, 0b10, [], 1], [7, 0b100, [], 1], [9, 0b1000, [], 1]]}
    cstub = type("F", (), {"segs": [Seg(3)]})()
    order = {}
    for fewer in (False, True):
        c4, why4 = alloc.merge_candidates({"fn": cstub, "dump": {"SORTED": csorted, "COLOURED": ccol}}, cr, ctext,
                                          fewer=fewer)
        order[fewer] = [(p["x"], p["y"], p["same"], p["counter"]) for p in c4["pairs"]] if c4 else why4
    good &= check(isinstance(order[True], list) and ("i", "k", True, True) in order[True]
                  and order[True][0] == ("i", "k", True, True) and order[False][0][:2] == ("a", "b"),
                  "--cut candidates: the bare counters i and k of loops apart are a pair, first with ONE ENTRY FEWER, "
                  "after the heavier a/b otherwise (%s; %s)" % (order[True], order[False]))
    return good


COUNTER_TEXT = """
void f( Node *list, Perm *perm, Int32 count )
{
   Node *a = list->next;
   g( a );
   Node *b = list;
   g( b );
   Int32 i;
   int k;
   for(k = 0; k < count; k++)
      g( k );
   for(i = 0; i < count; i++)
      h( perm[i].id );
   for(k = 0; k < count; k++)
      g( k );
}
"""


PAD_FILE = "src/game/code/ssPilotSummary.cpp"
PAD_SUB = ("newExtent = Point2I( ctl->extent.x, ( (TextFormat *) ctl )->getHeight() );",
           "newExtent.set( ctl->extent.x, ( (TextFormat *) ctl )->getHeight() );")


def _git_show(rev, path):
    import subprocess
    return subprocess.run(["git", "show", "%s:%s" % (rev, path)], cwd=ROOT, capture_output=True, text=True).stdout


def section_armed(cfg):
    """Only the breakpoints needed are armed (2026-12-02: `--rewrite c1@13` on ssProjectilePointVisibleToLocalView
    took 43 s, 553 allocator runs x 3 stops per debugged compile): the counting run stops at the proc writer and the
    sort only; a target run counts at the sort, arms the rest at the target's sort and disarms everything once the
    target is coloured; several SPECs compile at once and give what each gives alone.  Five debugged compiles."""
    good = True
    count = alloc.script()
    good &= check("0x%x" % alloc.A_SORTED not in count and "0x%x" % alloc.A_COLOURED not in count
                  and "break *0x40618e" in count, "the counting run: the proc writer and the sort only")
    tgt = alloc.script(6, [(0, 1, 5)], [0, None, 1])
    good &= check("break *0x40618e" not in tgt and tgt.count("disable $b_") == 3 + 4
                  and "enable $b_sorted\nenable $b_cut\nenable $b_col" in tgt,
                  "a target run: the later breakpoints armed at the target's sort, all disarmed after its colouring")
    src = os.path.join(ROOT, FILE)
    t, why = alloc.table(cfg, src, WHAT)
    if not check(t is not None, "the table of %s (%s)" % (WHAT, why or "")):
        return False
    lines, _, _ = alloc.run(cfg, src, alloc._prefix(cfg), "-c", alloc._scratch(cfg, "armed"), alloc.script(t["ordinal"]))
    d = alloc.parse(lines)
    good &= check([f for f, _ in d["F"]] == list(range(1, t["ordinal"] + 1)) and "COLOURED" in d,
                  "the counting stops at the target (runs %s, the target %d)" % ([f for f, _ in d["F"]][-3:], t["ordinal"]))
    specs = ["c2@0", "c0@4,c5@0", "pad@1"]
    res = alloc.cmd_rewrite(cfg, src, t, specs, log=lambda s: None)
    keys = ("status", "same", "shape", "size", "dist", "hunks")
    sorted_, made = t["dump"]["SORTED"], alloc.creation(t)
    for (spec, sc), want_status in zip(res[1:], ("DIFF", "DIFF", "MATCH")):
        order, outs, pads, _ = alloc.rewrite_order(spec, sorted_, made)
        alone, _ = alloc.compile_detail(cfg, src, t["pname"], t["ordinal"], alloc.rewrite_perm(order, outs, sorted_, pads),
                                        0, None, None, None, pads)
        good &= check(sc is not None and alone is not None and all(sc[k] == alone[k] for k in keys)
                      and sc["status"] == want_status,
                      "--rewrite %s compiled beside the others gives what it gives alone (%s)" % (spec, sc and sc["status"]))
    return good


def section_pad(cfg):
    """pad@P is one entry more at P and nothing else, proven where the answer is known: GuiPilotSummaryCtrl::load as
    at 172f013 with `newExtent.set( .. )`, `--rewrite 'pad@20,pad@21'`, gives the object that the source with two
    more records made early (a9ffbe3: `GuiHeadAnimate *head`, `SimpleText *skill`) gives, instruction for
    instruction (599 of 605, 2241 bytes).  Five debugged compiles."""
    good = True
    src = os.path.join(ROOT, PAD_FILE)
    old, new = _git_show("172f013", PAD_FILE), _git_show("a9ffbe3", PAD_FILE)
    if not check(old.count(PAD_SUB[0]) == 1 and new, "the texts of 172f013 and a9ffbe3"):
        return False
    old = old.replace(*PAD_SUB)
    # one table at a time: a variant's copy lives in the listing's scratch, which the next table() replaces
    t, why = alloc.table(cfg, src, "0x004dbd40", old)
    if not check(t is not None, "the table of the old text (%s)" % (why or "")):
        return False
    res = alloc.cmd_rewrite(cfg, src, t, ["pad@20,pad@21"], show=1, hunks=0, log=lambda s: None)
    tn, why2 = alloc.table(cfg, src, "0x004dbd40", new)
    if not check(tn is not None, "the table of the two-pointer text (%s)" % (why2 or "")):
        return False
    want, _ = alloc.compile_detail(cfg, src, tn["pname"], tn["ordinal"], [], 0, tn["at"], tn["copy"],
                                   {"layout": False, "hunks": 0})
    got = res[1][1]
    keys = ("status", "same", "shape", "size", "dist", "hunks")
    good &= check(got is not None and want is not None and all(got[k] == want[k] for k in keys)
                  and got["text"].split("\n")[1:] == want["text"].split("\n")[1:],
                  "pad@20,pad@21 on the old text gives the two-pointer source's object (%s; %s)"
                  % (got and {k: got[k] for k in keys}, want and {k: want[k] for k in keys}))
    good &= check(res[0][1] is not None and res[0][1]["size"] != got["size"],
                  "and the old text as it is does not (%s)" % (res[0][1] and res[0][1]["size"]))
    return good


def section_frame_giant():
    """--frame on the giants: a probed frame's size, no pairing across switch arms, the verdict withheld."""
    from ssm import live
    good = True
    ins = ["push ebp", "mov ebp,esp", "push eax", "mov eax,0x2", "add esp,0xfffff004", "push eax", "dec eax", "jne L9",
           "mov eax,DWORD PTR [ebp-0x4]", "add esp,0xfffff5c0", "push ebx"]
    good &= check(alloc.prologue_frame([live._parse(x) for x in ins]) == 0x2a44,
                  "a frame past a page (the probing loop): 4 + 2 pages + 0xa40 = 10820 bytes (ESBasePlugin's)")
    good &= check(alloc.prologue_frame([live._parse(x) for x in ("enter 0x20,0x0", "push ebx")]) == 32, "enter N,0: N bytes")
    a1, a2 = frozenset({(0, 1)}), frozenset({(0, 2), (0, 3)})
    arms = {"theirs": [None, a1, a2], "ours": [None, a2, a1]}
    good &= check(alloc._cross_arm(arms, 1, 1) and not alloc._cross_arm(arms, 1, 2) and not alloc._cross_arm(arms, 0, 1),
                  "pairs across switch arms are left out (and those outside the arms kept)")
    theirs = ["push ebp", "mov ebp,esp", "mov DWORD PTR [ebp-0x10],eax", "mov DWORD PTR [ebp-0x14],eax"]
    ours = ["push ebp", "mov ebp,esp", "mov DWORD PTR [ebp-0x10],eax", "mov DWORD PTR [ebp-0x10],eax"]
    ops = [("equal", 0, 4, 0, 4)]
    m = alloc.frame_pairs(theirs, ours, ops)[0]
    m2 = alloc.frame_pairs(theirs, ours, ops, arms={"theirs": [None, None, a1, a2], "ours": [None, None, a1, a1]})[0]
    good &= check(m[-16] == {-16: 1, -20: 1} and m2[-16] == {-16: 1}, "frame_pairs: the arm guard drops the cross-arm "
                  "pairing (%s; %s)" % (m, m2))
    slots = [_slot("h%d" % k, -4 * (k + 1)) for k in range(alloc.LARGE_HOMES + 1)]
    mm = {s["at"]: {s["at"]: 3} for s in slots}
    mm[slots[5]["at"]] = {slots[5]["at"]: 2, -900: 2}
    r = {"pname": "giant", "ebp": True, "fr": {"sorted": [], "pushed": []}, "slots": slots, "homes": 4 * len(slots), "tmax": 0,
         "unhomed": [], "frames": (None, None), "note": "x", "lines": {}, "m": mm, "back": {}, "first": {}, "src": [],
         "ml": {slots[5]["at"]: {slots[5]["at"]: [10, 30], -900: [12, 31]}}}
    from collections import Counter
    r["m"] = {k: Counter(v) for k, v in mm.items()}
    out = "\n".join(alloc.render_frame(r))
    good &= check("verdict withheld: 1 homes pair unsafely (h5)" in out, "a giant with a home paired unsafely: the "
                  "verdict is withheld (%s)" % [l for l in out.split("\n") if "verdict" in l])
    return good


def section_table(cfg):
    """--table, --rewrite and --ranges on the matched function, under the debugger."""
    good = True
    src = os.path.abspath(FILE)
    t, why = alloc.table(cfg, src, WHAT)
    if not check(t is not None, "the table of %s (%s)" % (WHAT, why or "")):
        return False
    out = "\n".join(alloc.render_creation(t))
    good &= check("descriptionTag" in out and " list " in out and "x 1 (top)" in out,
                  "--table: creation order, how made, weight chains")
    made = alloc.creation(t)
    k = next(i for i, e in enumerate(t["dump"]["SORTED"]) if e.name == "descriptionTag")
    res = alloc.cmd_rewrite(cfg, src, t, ["descriptionTag", "c%d" % made[t["dump"]["SORTED"][k].rec][0]],
                            log=lambda s: None)
    good &= check(res[0][1] and res[0][1]["status"] == "MATCH", "--rewrite: as it is, MATCH (%s)" % (res[0][1],))
    good &= check(res[1][1] and res[1][1]["status"] != "MATCH" and res[1][1]["same"] == res[2][1]["same"],
                  "--rewrite: descriptionTag first breaks it, by name and by cN alike (%s; %s)" % (res[1][1], res[2][1]))
    r, why = alloc.ranges_log(cfg, src, t)
    if check(r is not None, "--ranges: the colouring's input (%s)" % (why or "")):
        out = "\n".join(alloc.render_ranges(t, r))
        good &= check("the model gives the compiler's register for %d of %d entries" % (len(r["tab"]), len(r["tab"])) in out,
                      "--ranges: the model gives every register (%s)" % [l for l in out.split("\n") if "model gives" in l])
    else:
        good = False
    # a file-static function: --rewrite scores it (the debugged compile did not fail; the unit was not found by the
    # table's mangled name).  self (c11, 3.00) put just above n (c10, 3.01) gives the original's code
    # (its text before it matched as a Vehicle member, 0ea8ee05^)
    src = os.path.join(ROOT, "src", "game", "code", "ssSquadCommand.cpp")
    t, why = alloc.table(cfg, src, "0x004adb90", _git_show("0ea8ee05^", "src/game/code/ssSquadCommand.cpp") or None)
    if check(t is not None, "the table of ssRunCallbackOverSetMembers (%s)" % (why or "")):
        res = alloc.cmd_rewrite(cfg, src, t, ["c11@7"], log=lambda s: None)
        good &= check(res[0][1] is not None and res[0][1]["status"] == "DIFF" and res[1][1] is not None
                      and res[1][1]["status"] == "MATCH",
                      "--rewrite on a file-static function: as it is DIFF, self above n MATCH (%s; %s)" % (res[0][1], res[1][1]))
    else:
        good = False
    return good


def _solve_with(n, gives, limit=80):
    """solve() over a synthetic table of n entries, with the compile replaced: gives(outs) -> (score, digest)
    for the set of positions taken out (no other change changes the code)."""
    tab = _table(n)
    real = alloc.compile_scored

    def fake(cfg, src, what, ordinal, perm, k, at=None, copy=None):
        outs = frozenset(old for new, old, w in perm if w == -1)
        sc, dg = gives(outs) if outs else (("DIFF", 298, 390, 27), "base")
        return sc, {"DIGEST": dg}
    alloc.compile_scored = fake
    try:
        rows, best, base, used, cut = alloc.solve(None, "x.cpp", "f", {"dump": tab, "ordinal": 1, "pname": "f"},
                                                  jobs=2, limit=limit, log=lambda s: None)
    finally:
        alloc.compile_scored = real
    return tab["SORTED"], rows, best, base, used, cut


def section_cut():
    """--solve at the 31-entry cut: one candidate fewer above it, whichever, against one candidate that matters."""
    good = True
    s = _table(40)["SORTED"]
    tr = alloc.cut_trials(s, 30)
    good &= check(tr == [29, 28, 27], "cut_trials: three others above the cut, nearest it first (%s)" % tr)
    good &= check(alloc.cut_trials(s, 2) == [30, 29, 28], "cut_trials: the entry itself left out")
    good &= check(alloc.cut_confirmed({"same": [1, 2], "differ": [3]}) and not alloc.cut_confirmed({"same": [1], "differ": []})
                  and not alloc.cut_confirmed(None), "cut_confirmed: two others the same, whatever the rest")

    def any_one(outs):                       # any one entry above the cut out: the same object
        if len(outs) == 1 and min(outs) < alloc.CAP:
            return ("DIFF", 351, 390, 5), "one-fewer"
        return ("DIFF", 300, 390, 25), "other"
    srt, rows, best, base, used, cut = _solve_with(65, any_one)
    good &= check(cut is not None and best[0][0] == "out" and len(cut["same"]) >= 2 and not cut["differ"],
                  "solve: a 65-entry table, any one out gives one object: the cut confirmed (%s)" % (cut,))

    def most(outs):                          # onRender's: most entries out give one object, entries with a
        j = min(outs)                        # register of their own (here 28 and 29) another
        if len(outs) == 1 and j < alloc.CAP:
            return (("DIFF", 351, 390, 8), "one-fewer") if j not in (28, 29) else (("DIFF", 330, 390, 12), "own-%d" % j)
        return ("DIFF", 300, 390, 25), "other"
    srt, rows, best, base, used, cut = _solve_with(65, most, limit=12)
    good &= check(cut is not None and len(cut["same"]) >= 2 and set(cut["differ"]) <= {28, 29},
                  "solve: others giving another object do not undo two the same (%s, %d compiles)" % (cut, used))
    lead = alloc.describe(best[0], srt, cut, best[1])
    x = alloc.label(srt, srt[best[0][1]])
    good &= check(lead.startswith("the table has 65 entries and only 31 take part: one candidate fewer gives this code "
                                  "(removing %s, " % x) and "v31, #31, then enters at position 31" in lead
                  and "merge two variables (one shared loop counter, one reused local) or drop a local read once" in lead,
                  "describe: the cut's lead (%s)" % lead)
    good &= check("must not be a register candidate" in alloc.describe(best[0], srt),
                  "describe: without the cut, the old words")
    good &= check(alloc.describe(best[0], srt, cut, ("MATCH",)).startswith(
        "the table has 65 entries and only 31 take part: one candidate fewer gives the original"), "describe: MATCH says the original")

    def only_v3(outs):                       # only v3 out helps: it is the candidate, not the cut
        return (("DIFF", 351, 390, 5), "v3") if outs == {3} else (("DIFF", 290, 390, 30), "worse-%d" % min(outs))
    srt, rows, best, base, used, cut = _solve_with(65, only_v3)
    good &= check(cut is None and best[0] == ("out", 3, 64) and
                  alloc.describe(best[0], srt, cut).startswith("v3 must not be a register candidate"),
                  "solve: only one entry's removal helps: no cut, the old words (%s)" % (cut,))

    srt, rows, best, base, used, cut = _solve_with(31, any_one)
    good &= check(cut is None and "must not be a register candidate" in alloc.describe(best[0], srt, cut),
                  "solve: a table of 31 entries keeps the old words")
    srt, rows, best, base, used, cut = _solve_with(65, any_one, limit=0)
    good &= check(cut is None, "solve: no compile left in the budget, no claim")
    # the other way: X inside the cut in ours, an inline's <temp> or a light named local, falls below it in the original
    rows = ["T %d %d 0 0 0 0 %x 00 09 01 02 4 %s" % (k, (100 - k) * 256 if k != 25 else 300, 0x1000 + k,
                                                     "<temp>" if k in (28, 29) else "v%d" % k) for k in range(40)]
    s2 = alloc.parse(["SORTED"] + rows)["SORTED"]
    w = alloc.say_below_cut(("out", 28, 39), s2)
    good &= check(w is not None and w.startswith("<temp> is #28 of 40 in ours and may fall below the cut in the original: "
                                                 "the original has at least 3 more candidates ranked above it")
                  and "ranked just below it in ours (those that would have to rise): <temp> (#29, prio 71), v30 (#30, prio 70)" in w,
                  "the cut the other way: an inline's <temp> at #28 (%s)" % w)
    w = alloc.say_below_cut(("out", 25, 39), s2)
    good &= check(w is not None and "at least 6 more candidates" in w, "a named local of low priority (%s)" % (w or "")[:80])
    good &= check(alloc.say_below_cut(("out", 3, 39), s2) is None, "a heavy named local high in the table: not said")
    good &= check(alloc.say_below_cut(("out", 33, 39), s2) is None and alloc.say_below_cut(("up", 28, 3), s2) is None,
                  "below the cut already, or not a removal: not said")
    s3 = alloc.parse(["SORTED", "T 0 2304 0 0 0 0 1 00 09 01 02 4 -", "T 1 256 0 0 0 0 2 00 09 01 02 4 <temp>"])["SORTED"]
    good &= check(alloc.say_below_cut(("out", 0, 1), s3) is None and "at least 30 more candidates" in
                  (alloc.say_below_cut(("out", 1, 1), s3) or ""), "an optimizer temporary: not said; a small table: said")
    return good


def section_retry(solve_all):
    """--retry: the error and timeout rows rerun, each in its old place; the rest of the file byte for byte."""
    import tempfile
    good = True
    old_cols = solve_all.COLS[:-1]                       # a file written before entries_cut
    rows = []
    for k, v in enumerate(("no", "error", "yes", "timeout", "improves")):
        r = {c: "" for c in old_cols}
        r.update(file="src/game/code/f%d.cpp" % k, function="@f%d$qv" % k, address="0x%08x" % (0x401000 + k), size=str(k),
                 solvable=v, lead="a must outrank b: it is 1.00 short" if v == "yes" else "", note="n %d" % k)
        rows.append(r)
    d = tempfile.mkdtemp()
    path = os.path.join(d, "x.tsv")
    solve_all.rewrite(path, old_cols, rows)
    with open(path) as f:
        before = f.read().split("\n")
    work = solve_all.retry_work(config.Config(), rows)
    good &= check([w["address"] for w in work] == ["0x00401001", "0x00401003"] and not work[0]["shared"],
                  "retry_work: the error and timeout rows, in order (%s)" % [w["address"] for w in work])
    import csv
    with open(path) as f:
        back = list(csv.DictReader(f, delimiter="\t"))
    back[1] = dict(back[1], solvable="no", note="", entries_cut="65")
    solve_all.rewrite(path, old_cols, back)
    with open(path) as f:
        after = f.read().split("\n")
    good &= check(after[0] == before[0] and [a for k, a in enumerate(after) if k != 2] == [b for k, b in enumerate(before) if k != 2]
                  and after[2].split("\t")[5] == "no" and len(after) == len(before) and not os.path.exists(path + ".retry"),
                  "rewrite: one row replaced in place, the header and the other rows as they were")
    return good


# the code generator's scratch registers (reference/BCC32-ALLOCATOR.md, "The scratch registers"): a free-standing
# probe; each request to the picker 0x412464 is logged with its argument, the free set and the round
SCRATCH_PROBE = r'''
struct T { int a; int b; int c; float f; void m(); };
void ext();
void z3( T *p ) { p->a = 0; p->b = 0; p->c = 0; }
void callmid( T *p ) { p->a = 0; ext(); p->b = 0; p->c = 0; }
void zf( T *p ) { p->a = 0; p->f = 1.0f; p->b = 0; p->c = 0; }
void memcall( T *p, T *q ) { p->a = 0; q->m(); p->b = 0; p->c = 0; }
'''
SCRATCH_GDB = r'''
set $n = 0
break *0x418db3
commands
silent
set $n = $n + 1
printf "FUNC %d\n", $n
continue
end
break *0x412464
commands
silent
printf "REQ %x %x %x\n", $eax, *(int*)0x4a01d0, *(int*)0x4a01dc
continue
end
break *0x412492
commands
silent
printf "GOT %d\n", $al
continue
end
break *0x4124ba
commands
silent
printf "GOT %d\n", *(unsigned char*)($eax+0x4a0200)
continue
end
continue
'''


def section_scratch(cfg):
    """The picker's rule on every request of the probe, and the registers it gives four small functions."""
    d = alloc._scratch(cfg, "scratchprobe")
    src = os.path.join(d, "probe.cpp")
    with open(src, "w") as f:
        f.write(SCRATCH_PROBE)
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg), "-S", os.path.join(d, "asm"), SCRATCH_GDB)
    if not check(produced is not None, "the scratch probe compiles under the debugger (%s)" % log[-200:]):
        return False
    picks, fn, req, bad = {}, 0, None, []
    for l in lines:
        f = l.split()
        if f and f[0] == "FUNC":
            fn = int(f[1])
        elif f and f[0] == "REQ":
            req = [int(x, 16) for x in f[1:4]]
        elif f and f[0] == "GOT" and req:
            allowed, free, rnd = req
            c = rnd & allowed & free or allowed & free
            if (c & -c).bit_length() - 1 != int(f[1]) & 7:
                bad.append((fn, req, f[1]))
            picks.setdefault(fn, []).append(alloc.REGS[int(f[1]) & 7])
            req = None
    good = check(not bad and sum(map(len, picks.values())) >= 12,
                 "every request gives the lowest free register of the round, or starts a new round (%s)" % bad)
    want = {1: ["EDX", "ECX", "EDX"],             # p in EAX: EDX, ECX, then a new round
            2: ["EAX", "EDX", "ECX"],             # the call between does not reset the round
            3: ["EDX", "ECX", "EDX", "ECX"],      # the float store takes ECX with no register in its code
            4: ["EAX", "EAX", "EDX", "ECX"]}      # `this` in EAX outside the round: a new round {EDX, ECX}
    return good & check(picks == want, "the scratch picks of z3, callmid, zf, memcall (%s)" % picks)


def _requests(seq):
    """Synthetic requests [(allowed, the original's register)], all registers free: ours picked by the rule."""
    reqs, rnd = [], alloc.FULL
    for n, (allowed, orig) in enumerate(seq):
        r = alloc.Request(n, 0x413124, allowed, 0x7f, rnd, n)
        b, r.after, r.new = alloc.pick_rule(rnd, allowed, 0x7f)
        r.reg, r.orig = b.bit_length() - 1, orig
        rnd = r.after
        reqs.append(r)
    return {"reqs": reqs, "ins": [], "src": [], "theirs": None}


def section_verdict():
    """`--scratch`'s verdict on synthetic logs: what the round says where ours and the original part."""
    good = check(alloc.pick_rule(7, 0x7f, 0x7f) == (1, 6, False) and alloc.pick_rule(0, 0x7f, 0x7f) == (1, 6, True)
                 and alloc.pick_rule(4, 1, 0x7f) == (1, 6, True) and alloc.pick_rule(6, 0x7f, 0x7d) == (4, 2, False),
                 "the picker's rule: the lowest of the round, else a new round")
    log = _requests([(0x7f, "EAX"), (0x7f, "EAX"), (0x7f, "EDX")])        # ours EAX, EDX, ECX
    d = alloc.verdict(log)
    good &= check([x[1] for x in d] == ["candidate"] and "name it" in d[0][2] and log["reqs"][2].status == "inherited",
                  "a temporary where the original has EAX: a candidate; the next one inherits (%s)" % [x[1] for x in d])
    log = _requests([(0x7f, "EDX"), (0x7f, "ECX")])                       # ours EAX, EDX
    d = alloc.verdict(log)
    good &= check([x[1] for x in d] == ["more"] and "one request more" in d[0][2] and log["reqs"][1].status == "inherited",
                  "one place along from the start: one request more (%s)" % [x[2][:60] for x in d])
    log = _requests([(0x7f, "EAX"), (0x7f, "EDX"), (0x7f, "EDX")])        # ours EAX, EDX, ECX
    d = alloc.verdict(log)
    good &= check([x[1] for x in d] == ["fewer"] and "one request fewer" in d[0][2], "one place back: one request fewer (%s)"
                  % [x[1] for x in d])
    log = _requests([(0x7f, "EAX"), (0x7f, "EDX"), (2, None), (0x7f, "EAX")])
    d = alloc.verdict(log)
    good &= check(d == [] and [r.status for r in log["reqs"]] == ["same", "same", "?", "same"],
                  "the original's register unknown: the round goes on by the rule (%s)" % [r.status for r in log["reqs"]])
    good &= check("bool v = p->inlinePredicate(); if( v )" in alloc.SAY_CANDIDATE,
                  "the candidate's advice names a bool local for a tested inline predicate")
    # applyWeaponLoadout: a call's object loaded by a fixed {EAX} request, then a test the original has in EAX: the
    # candidate may be the request before (a named local takes EAX without using up the round)
    log = _requests([(0x7f, "ECX"), (1, "EAX"), (0x7f, "EAX")])          # ours EAX, ... : round {EDX,ECX} after #0
    log["reqs"][0].reg, log["reqs"][0].after = 2, alloc.FULL & ~4         # #0 took ECX: round {EAX,EDX}
    log["reqs"][1].rnd, log["reqs"][1].after = alloc.FULL & ~4, 2         # #1 the fixed {EAX}: round {EDX}
    log["reqs"][2].rnd = 2
    log["reqs"][2].reg, log["reqs"][2].after = 1, 0                      # #2 ours EDX
    log["src"] = ["x->member->f();", "if( a && b )"]
    log["reqs"][1].line, log["reqs"][2].line = 1, 2
    d = alloc.verdict(log)
    good &= check([x[1] for x in d] == ["candidate"] and d[0][0].n == 2 and "or the value requested just before it, #1 at "
                  "line 1 (`x->member->f();`, " in d[0][2] and "a call's object or argument named as a local" in d[0][2],
                  "a candidate one request late: the request before it named with its line (%s)" % [x[2][-160:] for x in d])
    log = _requests([(0x7f, "EAX"), (0x7f, "EDX")])
    d = alloc.verdict(log)
    good &= check(not d, "no divergence: nothing said")
    # HudMtrRadar's chordSquared (86f7ef4f): a candidate's {ESI} restart, then the subtrahend's EAX, then stores; the
    # original asks for EAX BEFORE the restart, so one request fewer counts after it: the same requests in another order
    log = _requests([(0x10, "ESI"), (0x7f, "EAX"), (0x7f, None), (0x7f, None), (0x7f, "ECX")])
    d = alloc.verdict(log)
    good &= check([x[1] for x in d] == ["fewer"] and "one request fewer" in d[0][2]
                  and "the same requests in another order around the last callee-saved restart" in d[0][2]
                  and "makes after it the original makes before it" in d[0][2],
                  "one request fewer after a callee-saved restart: also offered as another order (%s)"
                  % [x[2][-200:] for x in d])
    log = _requests([(0x7f, "EAX"), (0x7f, "EDX"), (0x7f, "EDX")])        # no callee-saved restart: no order reading
    d = alloc.verdict(log)
    good &= check([x[1] for x in d] == ["fewer"] and "another order" not in d[0][2],
                  "one request fewer with no callee-saved restart: no order reading")
    # OrderGuard::execute: `sete dl` where the original has AL and EAX is not free: a comparison's result named
    reqs = []
    r = alloc.Request(0, 0x41e280, 0xf, 0x7e, 0, 0)
    r.reg, r.after, r.new, r.orig, r.ins = 1, 5, True, "EAX", 0
    reqs.append(r)
    log = {"reqs": reqs, "ins": [(0, "sete dl")], "src": [], "theirs": None}
    d = alloc.verdict(log)
    good &= check([x[1] for x in d] == ["candidate"] and "UInt8 v = ( a == b ); obj->field = v;" in d[0][2],
                  "a byte result in EAX the round cannot give: a candidate, a comparison's result named (%s)" % [x[1] for x in d])
    log["ins"] = [(0, "mov edx,DWORD PTR [ebx+0x4]")]
    good &= check([x[1] for x in alloc.verdict(log)] == ["unexplained"], "the same request with a plain load: not explained")
    log["ins"] = [(0, "movzx edx,BYTE PTR [eax+0x10]")]
    good &= check([x[1] for x in alloc.verdict(log)] == ["candidate"], "a byte widened: a candidate")
    return good


def section_lost():
    """The code buffer followed by its offset from the base (bcc32 reallocates it when it fills), and a log that
    loses it says so at that request and judges nothing after it."""
    gdb = ["FUNC 3 3c4 400",
           "REQ 413124 7f 7f 7 3c4 400", "BUF 3c4 22afdcc", "0x22afdcc:\t0x33\t0xc0\t0x89\t0x43\t0x04", "ENDBUF",
           "GOT 0 0",
           # the buffer grew and moved: the same offsets at another address
           "REQ 413124 7f 7f 6 3c9 800", "BUF 3c9 22ace51", "0x22ace51:\t0x33\t0xd2\t0x89\t0x53\t0x08", "ENDBUF",
           "GOT 1 0",
           "REQ 413124 7f 7f 4 3ce 800", "BUF 3ce 22ace56", "0x22ace56:\t0x33\t0xc9\t0x89\t0x4b\t0x0c", "ENDBUF",
           "GOT 2 0"]
    reqs, mem, lo, funcs, lost = alloc.parse_scratch(gdb)
    good = check(lo == 0x3c4 and lost is None and len(reqs) == 3 and [r.ptr for r in reqs] == [0x3c4, 0x3c9, 0x3ce]
                 and mem.get(0x3c9) == 0x33 and mem.get(0x3d2) == 0x0c and not any(r.bad for r in reqs),
                 "the buffer by offset: a reallocation between requests is followed (%s %s)" % (lost, [r.ptr for r in reqs]))
    code = alloc.decode_buffer(lo, mem, [r.ptr for r in reqs])
    good &= check([t for _, t in code] == ["xor eax,eax", "mov DWORD PTR [ebx+0x4],eax", "xor edx,edx",
                                           "mov DWORD PTR [ebx+0x8],edx", "xor ecx,ecx", "mov DWORD PTR [ebx+0xc],ecx"],
                  "the buffer decodes across the reallocation (%s)" % [t for _, t in code])
    for bad, why in ((["REQ 413124 7f 7f 1 100 800", "GOT 1 0"], "before the function's start"),
                     (["JUMP 3d3 2c3d3", "REQ 413124 7f 7f 1 2c3d3 800", "GOT 1 0"], "jumped"),
                     (["LEFT 4 3d3", "REQ 413124 7f 7f 1 3d3 800", "GOT 1 0"], "another function"),
                     (["REQ 413124 7f 7f 1 3d3 400", "GOT 1 0"], "shrank")):
        reqs, mem, lo, funcs, lost = alloc.parse_scratch(gdb + bad + ["REQ 413124 7f 7f 2 3d8 800", "GOT 1 0"])
        good &= check(lost is not None and lost[0] == 3 and why in lost[1], "a lost buffer: %s (%s)" % (why, lost))
    # the verdict stops there and says so; the all-agree verdict is never printed over requests it could not pair
    log = _requests([(0x7f, "EAX"), (0x7f, "EDX"), (0x7f, None), (0x7f, None)])
    log.update(lost=(2, "the code buffer's pointer is before the function's start (+-2c80)"), code=[], lo=0, funcs=1,
               note="", pname="f")
    d = alloc.verdict(log)
    out = "\n".join(alloc.render_scratch(log, d))
    good &= check(d == [] and [r.status for r in log["reqs"]][2:] == ["lost", "lost"]
                  and "the log lost the code buffer at request #2" in out and "nothing after it is judged" in out
                  and "the scratch registers are not where ours and the original part" not in out,
                  "a lost buffer: said at its request, nothing after it judged, no all-agree verdict (%s)" % out[-300:])
    log = _requests([(0x7f, "EAX"), (0x7f, "EAX"), (0x7f, None)])
    log.update(lost=(2, "x"), code=[], lo=0, funcs=1, note="", pname="f")
    d = alloc.verdict(log)
    out = "\n".join(alloc.render_scratch(log, d))
    good &= check([x[1] for x in d] == ["candidate"] and "the log lost the code buffer at request #2" in out,
                  "a divergence before the loss is still the verdict, the loss said beside it")
    return good


def section_zero_store():
    """A zero's register is read from the store that uses it, paired with the original's store at the same place
    (the scheduler hoists `xor r,r` and the alignment pairs one with any other)."""
    from ssm import live
    ins = [(0, "xor eax,eax"), (2, "mov DWORD PTR [esp+0x4],eax"), (6, "xor edx,edx"), (8, "mov DWORD PTR [esp+0x8],edx")]
    good = check(alloc.zero_idiom(live._parse("xor edx,edx")) and not alloc.zero_idiom(live._parse("xor edx,eax"))
                 and alloc.use_of(ins, 2, "EDX") == 3 and alloc.use_of([(0, "xor edx,edx"), (2, "mov edx,eax")], 0, "EDX") is None,
                 "a zero idiom and the instruction that uses it")
    ours = [live._parse(x) for x in ("xor eax,eax", "xor edx,edx", "mov DWORD PTR [esp+0x4],eax", "mov DWORD PTR [esp+0x8],edx")]
    theirs = [live._parse(x) for x in ("xor eax,eax", "mov DWORD PTR [esp+0x4],eax", "xor eax,eax", "mov DWORD PTR [esp+0x8],eax")]
    t = alloc.store_near(ours, theirs, 3, 1, {0: 0, 1: 2, 2: 1, 3: 1})
    good &= check(t == 3 and alloc.original_register(ours[3], theirs[t], "EDX") == ("EAX", None),
                  "the store at [esp+0x8] is the original's at [esp+0x8], whatever the alignment paired (%s)" % t)
    return good


# HudMtrChatRecieve::processEvent before efab1e5: the message read in the condition, not into a local
CHAT = "src/game/code/ssHudMtrChatRecieve.cpp"
CHAT_PREFIX = (("Int32 message;", ""), ("message = static_cast<const SimMessageEvent *>( event )->message;", ""),
               ("if( message == IDACTION", "if( static_cast<const SimMessageEvent *>( event )->message == IDACTION"))


def section_scratch_log(cfg):
    """`ssm alloc --scratch` on a known body: HudMtrChatRecieve::processEvent before its fix parts from the original
    at the message's request, a candidate to name; the matched text does not part."""
    src = os.path.join(ROOT, CHAT)
    with open(src) as f:
        text = f.read()
    for old, new in CHAT_PREFIX:
        good = check(text.count(old) == 1, "the fix's text is in %s once: %s" % (CHAT, old))
        if not good:
            return False
        text = text.replace(old, new)
    # the message's test, wherever the file has it now (the functions were put in address order after efab1e5)
    want_line = 1 + text.split("\n").index(next(l for l in text.split("\n") if "IDACTION_TOGGLE_CHAT_DISPLAY" in l
                                                 and "message ==" in l))
    log, why = alloc.scratch_log(cfg, src, "processEvent", text)
    if not check(log is not None, "--scratch on the pre-fix text (%s)" % why):
        return False
    divs = alloc.verdict(log)
    good = check(not any(r.bad for r in log["reqs"]) and len(log["reqs"]) >= 20, "every pick as the rule says (%d requests)"
                 % len(log["reqs"]))
    first = divs[0] if divs else None
    good &= check(first is not None and first[1] == "candidate" and "candidate" in first[2] and "name it" in first[2]
                  and first[0].line == want_line and first[0].name == "EDX" and first[0].orig == "EAX",
                  "the first divergence is the message's request, line %d, ours EDX, the original EAX: a candidate to "
                  "name (%r)" % (want_line, ((first[0].line, first[0].name, first[0].orig, first[2][:60]) if first else None),))
    out = "\n".join(alloc.render_scratch(log, divs))
    good &= check("verdict: the first request where ours and the original part: #%d, line %d" % (first[0].n, want_line) in out
                  if first else False, "the verdict line names it")
    log, why = alloc.scratch_log(cfg, src, "processEvent")
    if not check(log is not None, "--scratch on the matched text (%s)" % why):
        return False
    good &= check(alloc.verdict(log) == [] and sum(1 for r in log["reqs"] if r.orig) >= 20,
                  "the matched text: every known register of the original agrees")
    return good


FRAME_PROBES = r'''
typedef int Int32;
void useI( int i );
void useIP( int *p );
void useFP( float *p );
void useBP( bool *p );
void useCP( char *p );
void useDP( double *p );
int ext();
float extF();
static inline float scaleIt( float s ) { return extF() * s; }

void frOrder( int k )
{
   int a;
   int b;
   float c;
   c = extF();
   useFP( &c );
   a = ext();
   useIP( &a );
   b = ext();
   useIP( &b );
}

void frBytes( int k )
{
   bool b1 = ext() != 0;
   int a = ext();
   bool b2 = ext() != 0;
   char c = (char) ext();
   useBP( &b1 );
   useIP( &a );
   useBP( &b2 );
   useCP( &c );
}

void frSizes( int k )
{
   char ten[ 10 ];
   double d = extF();
   char eleven[ 11 ];
   int a = ext();
   useCP( ten );
   useDP( &d );
   useCP( eleven );
   useIP( &a );
}

void frInline( float f )
{
   int a = ext();
   float d = scaleIt( f * 2.0f );
   int b = ext();
   useIP( &a );
   useFP( &d );
   useIP( &b );
}

struct FrV { char pad[ 0x414 ]; float mass; float combat; };
bool frTemps( FrV *v, float cap, float add )
{
   if( cap != 0.0f ) {
      const float have = (long double) (Int32) ( ( add + v->combat + 0.05f ) * 10.0f ) * 0.1L;
      if( (long double) (Int32) ( ( cap + 0.05f ) * 10.0f ) * 0.1L < have )
         return false;
   }
   return true;
}
'''

FRAME_GDB = r"""
set $proc = 0
break *0x40618e
commands
silent
set $proc = $proc + 1
printf "P %d\n", $proc
continue
end
break *0x40f18c
commands
silent
printf "BEGIN\n"
continue
end
break *0x422fc4
commands
silent
set $r = (unsigned char*)$eax
printf "H %x %s\n", $r, ($r[0x1c] > 0x20 && $r[0x1c] < 0x7f ? (char*)($r+0x1c) : "-")
continue
end
break *0x4230b5
commands
silent
printf "O %x %d\n", $ebx, *(int*)($ebx+0xc)
continue
end
break *0x4132f0
commands
silent
printf "TMP %d %d %d\n", $eax, *(int*)0x4a01c4, *(int*)(*(int*)0x49f280+0x24)
continue
end
break *0x419145
commands
silent
printf "FRAME %d %d\n", *(int*)($edx+0x24), *(int*)($edx+0x48)
continue
end
continue
"""


# loop strength reduction (-Ov) and expression folding: one construct a function, compiled with the project's flags
# (reference/BCC32-ALLOCATOR.md, "Loop strength reduction", "Expression folding and instruction selection")
CODEGEN_PROBES = r'''
void cgG( int );
void cgP( int * );
int cgExt();
struct CgS { int a, b, c, d, e, f, x; };

int cgFor( int *p, int n ) { int s = 0; for( int i = 0; i < n; i++ ) s += p[ i ]; return s; }
int cgDo( int *p, int n ) { int s = 0; int i = 0; do { s += p[ i ]; i++; } while( i < n ); return s; }
int cgField( CgS *p, int n ) { int s = 0; for( int i = 0; i < n; i++ ) s += p[ i ].x; return s; }
void cgAddr( int *a, int n ) { for( int i = 0; i < n; i++ ) cgP( &a[ i ] ); }
int cgStep( int *p, int n, int k ) { int s = 0; for( int i = 0; i < n; i += k ) s += p[ i ]; return s; }
int cgBodyPtr( int *a, int n ) { int s = 0; int *p = a; for( int i = 0; i < n; i++ ) { s += *p; p++; } return s; }
int cgCallMinus() { int i = cgExt() - 1; cgG( i ); cgG( i ); return i; }
int cgLocalMinus() { int n = cgExt(); int i = n - 1; cgG( i ); cgG( i ); return i; }
int cgTwice( int x ) { int y = x + x; cgG( y ); return x; }
int cgShl( int x ) { int y = x << 1; cgG( y ); return x; }
int cgProd( int p ) { return 2 * p * 3; }
void cgLt1( int x ) { if( x < 1 ) cgG( 0 ); }
void cgLe0( int x ) { if( x <= 0 ) cgG( 0 ); }
float cgDiv( float x ) { return x / 180.0f; }
float cgRecip( float x ) { return x * ( 1.0 / 180.0 ); }
float cgHalf( float x ) { return x * 0.5; }
float cgChain( float x ) { return x * 3.0f * 2.0f; }
struct CgF { float f; };
void cgPlusEq( CgF *m ) { m->f += 1.0f; }
void cgPlus( CgF *m ) { m->f = m->f + 1.0f; }
'''


def codegen_listing(cfg):
    """CODEGEN_PROBES compiled with -S and the project's flags (no debugger) -> {proc name: [instructions]}."""
    import subprocess
    from ssm import bcc, live
    d = os.path.join(cfg.work, "test-codegen")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "cgprobe.cpp")
    with open(src, "w") as f:
        f.write(CODEGEN_PROBES)
    out = os.path.join(d, "cgprobe.asm")
    if os.path.exists(out):
        os.unlink(out)
    flags = [f for f in cfg.flags if f not in ("-v", "-vi")]
    subprocess.run(["wine", "C:\\BC5\\BIN\\bcc32.exe", "-S"] + flags + ["-n" + bcc._win(d), "cgprobe.cpp"], cwd=d,
                   env=bcc._env(alloc._prefix(cfg, 7)), stdin=subprocess.DEVNULL, capture_output=True)
    if not os.path.exists(out):
        return None
    res = {}
    for name, body, _ in live.procs(open(out, errors="replace").read()):
        ins = []
        for l in body:
            s = " ".join(l.split(";")[0].split())
            if s and not s.startswith(("?", "@", "align", "db ", "push", "pop", "ret", "mov ebp,esp")):
                ins.append(s)
        res[name.split("$")[0].lstrip("@")] = ins
    return res


def section_codegen(cfg):
    """bcc32's loop strength reduction: a[ i ] in a for/while loop becomes a pointer stepped right after the counter (which
    stays), at the first accessed field; not in a do loop, not for an address used as a value, not with a variable step.
    Selection and folding: lea from a register candidate, mov+dec from a call's result; x + x is a lea where x << 1 is
    mov+add; integer constant products fold, float ones only when adjacent; x / K is a long double reciprocal loaded first;
    an exact literal is pooled as a float; f += k loads k first, f = f + k loads f first."""
    r = codegen_listing(cfg)
    if not check(r is not None, "the codegen probes compile"):
        return False
    j = lambda n: " | ".join(r.get(n, []))
    good = check("dword ptr [eax]" in j("cgFor") and "inc ecx | add eax,4" in j("cgFor"),
                 "a[ i ] in a for loop: a pointer stepped after the counter (%s)" % j("cgFor"))
    good &= check("[esi+4*eax]" in j("cgDo") or "+4*e" in j("cgDo"), "not in a do loop (%s)" % j("cgDo"))
    good &= check("add eax,24" in j("cgField") and "add eax,28" in j("cgField"),
                  "the pointer starts at the field read (+24) and steps by the element (28) (%s)" % j("cgField"))
    good &= check("lea eax,dword ptr [esi+4*ebx]" in j("cgAddr"), "&a[ i ] as a value is not reduced (%s)" % j("cgAddr"))
    good &= check("+4*e" in j("cgStep"), "a variable step is not reduced (%s)" % j("cgStep"))
    good &= check("add eax,4 | inc ecx" in j("cgBodyPtr"), "a programmer's p++ in the body steps before the counter (%s)"
                  % j("cgBodyPtr"))
    good &= check("mov ebx,eax | dec ebx" in j("cgCallMinus") and "lea ebx,dword ptr [eax-1]" in j("cgLocalMinus"),
                  "f() - 1: mov+dec; a named local's n - 1: lea (%s / %s)" % (j("cgCallMinus"), j("cgLocalMinus")))
    good &= check("lea eax,dword ptr [ebx+ebx]" in j("cgTwice") and "add eax,eax" in j("cgShl"),
                  "x + x is a lea, x << 1 mov+add (%s / %s)" % (j("cgTwice"), j("cgShl")))
    good &= check(j("cgProd") == "add eax,eax | lea eax,dword ptr [eax+2*eax]", "2 * p * 3 folds to p * 6 (%s)" % j("cgProd"))
    good &= check(j("cgLt1").startswith("dec eax | jge") and j("cgLe0").startswith("test eax,eax | jg"),
                  "x < 1 with x dead: dec; jge; x <= 0: test; jg (%s / %s)" % (j("cgLt1"), j("cgLe0")))
    good &= check(j("cgDiv").startswith("fld tbyte ptr") and "fmul qword ptr" in j("cgRecip"),
                  "x / K: a 10-byte reciprocal loaded first; x * ( 1.0 / K ): a double (%s / %s)" % (j("cgDiv"), j("cgRecip")))
    good &= check("fmul dword ptr" in j("cgHalf"), "an exact double literal is pooled as a float (%s)" % j("cgHalf"))
    good &= check(j("cgChain").count("fmul") == 2, "x * 3.0f * 2.0f is not folded (%s)" % j("cgChain"))
    good &= check(j("cgPlusEq").startswith("fld dword ptr [@") and j("cgPlus").startswith("fld dword ptr [eax"),
                  "f += 1.0f loads the constant first, f = f + 1.0f the member (%s / %s)" % (j("cgPlusEq"), j("cgPlus")))
    return good


SCHED_PREV = '''
void schedFill( int *p, int k )
{
   p[ 0 ] = k; p[ 1 ] = k; p[ 2 ] = k; p[ 3 ] = k; p[ 4 ] = k; p[ 5 ] = k;
   p[ 6 ] = k; p[ 7 ] = k; p[ 8 ] = k; p[ 9 ] = k; p[ 10 ] = k; p[ 11 ] = k;
}
'''

SCHED_PROBE = '''
struct SchedBase { int v; SchedBase(); };
struct SchedPt { int x, y; void set( int a, int b ) { x = a; y = b; } };
struct SchedArr : SchedBase { char cells[ 0x2000 ]; int k; SchedPt p1; SchedPt p2; bool flag; SchedArr(); };
SchedArr::SchedArr()
{
   for( int i = 0; i < 0x100; i++ )
      cells[ i ] = 0;
   k = 4;
   p1.set( 50, 100 );
   p2.set( 5, 10 );
   flag = false;
}
'''


def sched_listing(cfg, files, extra=()):
    """`files` ([(name, text)]) compiled with -S in ONE bcc32 run, the project's flags and `extra` -> the last file's
    {proc name: [instructions]} (as codegen_listing)."""
    import subprocess
    from ssm import bcc, live
    d = os.path.join(cfg.work, "test-sched")
    os.makedirs(d, exist_ok=True)
    for name, text in files:
        with open(os.path.join(d, name), "w") as f:
            f.write(text)
    out = os.path.join(d, os.path.splitext(files[-1][0])[0] + ".asm")
    if os.path.exists(out):
        os.unlink(out)
    flags = [f for f in cfg.flags if f not in ("-v", "-vi")] + list(extra)
    subprocess.run(["wine", "C:\\BC5\\BIN\\bcc32.exe", "-S"] + flags + ["-n" + bcc._win(d)] + [n for n, _ in files], cwd=d,
                   env=bcc._env(alloc._prefix(cfg, 7)), stdin=subprocess.DEVNULL, capture_output=True)
    if not os.path.exists(out):
        return None
    res = {}
    for name, body, _ in live.procs(open(out, errors="replace").read()):
        res[name.split("$")[0].lstrip("@")] = [" ".join(l.split(";")[0].split()) for l in body
                                               if l.startswith("\t") and not l.startswith(("\t?", "\talign"))]
    return res


def section_sched(cfg):
    """bcc32's Pentium scheduler (0x425fa8, -O-S turns it off): the same window scheduled differently after another file
    in the same bcc32 run.  The decoder's record array (0x4a0dd4, 0x164 bytes a record) is not cleared between windows,
    functions or files, and a window that ends at a label reads the record one past its last instruction (the sentinel)
    for its address registers: an earlier window of 10 instructions whose 10th addresses through EAX adds 2 to the
    height of `mov eax,ebx` here, and the return value's copy is scheduled before the flag store.  The original was
    compiled that way (GuiActiveArray's constructor matches after ssGuiChatController.cpp in one run, not alone)."""
    alone = sched_listing(cfg, [("schedb.cpp", SCHED_PROBE)])
    after = sched_listing(cfg, [("scheda.cpp", SCHED_PREV), ("schedb.cpp", SCHED_PROBE)])
    off = sched_listing(cfg, [("scheda.cpp", SCHED_PREV), ("schedb.cpp", SCHED_PROBE)], ["-O-S"])
    if not check(alone and after and off, "the scheduler probes compile"):
        return False
    tail = lambda r: " | ".join((r.get("SchedArr@") or next(v for k, v in r.items() if "SchedArr" in k))[-4:-2])
    good = check(tail(alone) == "mov byte ptr [ebx+8216],0 | mov eax,ebx",
                 "alone: the flag store, then the return value (%s)" % tail(alone))
    good &= check(tail(after) == "mov eax,ebx | mov byte ptr [ebx+8216],0",
                  "after a file whose last long window addresses through EAX at its 10th instruction: the return value "
                  "first (%s)" % tail(after))
    good &= check(tail(off) == "mov byte ptr [ebx+8216],0 | mov eax,ebx",
                  "with -O-S the emitted order, whatever came before (%s)" % tail(off))
    return good


def frame_log(cfg):
    """FRAME_PROBES compiled under the debugger -> {proc: {"homes": [(name, offset)], "temps": [(size, depth, f24)],
    "f24": final, "esp": ESP frame?}} (reference/BCC32-ALLOCATOR.md, "The frame (stack slots)")."""
    from ssm import live
    d = os.path.join(cfg.work, "test-frame")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "frprobe.cpp")
    with open(src, "w") as f:
        f.write(FRAME_PROBES)
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 6), "-S", os.path.join(d, "out"), FRAME_GDB)
    if not produced:
        return None, log[-400:]
    names = [p[0] for p in live.procs(open(produced, errors="replace").read())]
    out, cur, lastp, pending = {}, None, 0, {}
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "P":
            lastp = int(f[1])
        elif f[0] == "BEGIN":
            cur = out.setdefault(names[lastp - 1] if 0 < lastp <= len(names) else "?", {"homes": [], "temps": []})
        elif cur is None:
            continue
        elif f[0] == "H":
            pending[f[1]] = f[2]
        elif f[0] == "O":
            cur["homes"].append((pending.get(f[1], "?"), int(f[2])))
        elif f[0] == "TMP":
            cur["temps"].append(tuple(int(x) for x in f[1:4]))
        elif f[0] == "FRAME":
            cur["f24"], cur["esp"] = int(f[1]), int(f[2]) != 0
    return out, None


def section_frame(cfg):
    """The frame allocator: homes in record order (declarations in source order, an inline's parameter temporary where
    it is expanded), scalars and arrays of up to 10 bytes in the first pass and larger ones in the second, bytes packed,
    4-byte alignment for everything of 4 bytes or more; the expression temporaries below the homes, reused by every tree."""
    fr, why = frame_log(cfg)
    if not check(fr is not None, "the frame probes compile under the debugger (%s)" % why):
        return False

    def homes(part):
        return [h for h in fr.get(next((p for p in fr if part in p), "?"), {}).get("homes", [])]

    good = check(homes("frOrder") == [("a", 0), ("b", 4), ("c", 8)],
                 "declaration order, not first use; an ESP frame counts up from [esp] (%s)" % homes("frOrder"))
    good &= check(homes("frBytes") == [("b1", 0), ("a", 4), ("b2", 8), ("c", 9)],
                  "a bool or char takes one byte, packed; an int is aligned to 4 (%s)" % homes("frBytes"))
    good &= check(homes("frSizes") == [("ten", 0), ("d", 12), ("a", 20), ("eleven", 24)],
                  "char[10] and a double (aligned to 4 only) in the first pass, char[11] in the second (%s)" % homes("frSizes"))
    good &= check(homes("frInline") == [("a", -4), ("d", -8), ("<temp>", -12), ("b", -16)],
                  "an EBP frame counts down from [ebp-4]; an inline's by-value parameter takes its slot where it is "
                  "expanded, after the local it initialises (%s)" % homes("frInline"))
    t = fr.get(next((p for p in fr if "frTemps" in p), "?"), {})
    good &= check(t.get("homes") == [("have", -4)] and t.get("f24") == -4 and t.get("temps") == [(4, 0, -4), (4, 0, -4)],
                  "the int truncated for `fild` is an expression temporary below every home, at depth 0 in both trees "
                  "([ebp-8] twice) (%s)" % t)
    return good


# large functions (reference/BCC32-ALLOCATOR.md, "Large functions: the 127-entry table and ties at the cut"): the order
# entries are made in (the loop pass, then the record list, then counting), the 127 limit, ties, the plain-if halving
def _large_probes():
    out = ["int g( int );", "void h( int );", "void h2( int, int );", "int *gp( int );", ""]
    # eight locals of one weight, declared p..w, first assigned w..p: the sort keeps declaration order
    out.append("void lgTie( int k )\n{\n   int p, q, r, s, t, u, v, w;")
    out += ["   %s = g( k );" % n for n in "wvutsrqp"]
    out.append("   h2( p, q ); h2( r, s ); h2( t, u ); h2( v, w );\n}\n")
    # values assigned inside a loop are entered first (d in the for body, i at its increment, n in the while's test, b)
    out.append("void lgLoop( int k, int n )\n{\n   int a = g( k ), b = g( k ), c = g( k ), d = g( k );\n"
               "   for( int i = 0; i < n; i++ )\n      d = g( i );\n   while( n-- )\n      b += 2;\n"
               "   h( a ); h( b ); h( c ); h( d );\n}\n")
    # 130 never-used locals take entries 1..126: x, declared after them, gets none and lives in memory
    out.append("void lgFull( int k )\n{")
    out += ["   int u%03d;" % i for i in range(130)]
    out.append("   int x = g( k );\n   h( x ); h( x ); h( x );\n}\n")
    # the strength reduction of p[ i ] needs p's entry index below 32 when it is counted
    for name, before in (("lgLsrLate", False), ("lgLsrEarly", True)):
        out.append("int %s( int k, int n )\n{" % name)
        out += ["   int *p = gp( k );"] if before else []
        out += ["   int w%02d = g( %d );" % (i, i) for i in range(40)]
        out += [] if before else ["   int *p = gp( k );"]
        out.append("   int s = 0;\n   for( int i = 0; i < n; i++ )\n      s += p[ i ];")
        out += ["   h( w%02d );" % i for i in range(40)]
        out.append("   return s;\n}\n")
    # a plain if holding an if/else is counted at full weight, unless its block ends in break (or continue)
    out.append("void lgPlainIf( int k, int a, int b, int c )\n{\n   int x = g( k ), y = g( k ), z = g( k ), w = g( k );\n"
               "   if( a )\n   {\n      h( z );\n      if( b ) h( x ); else h( y );\n   }\n"
               "   switch( c )\n   {\n      case 1:\n         if( a )\n         {\n            if( b ) h( w ); else h( 0 );\n"
               "            break;\n         }\n         h( 1 );\n         break;\n   }\n}\n")
    return "\n".join(out) + "\n"


LARGE_GDB = alloc._DEFS + r"""
define dumprecs3
  set $r = *(unsigned char**)(*(int*)0x49f280 + 4)
  while $r != 0
    printf "R %x %d %02x %d %s\n", $r, $r[5], $r[1], *(int*)($r+12), ($r[0x1c] > 0x20 && $r[0x1c] < 0x7f ? (char*)($r+0x1c) : "-")
    set $r = *(unsigned char**)($r+16)
  end
end
break *0x40de44
commands
silent
printf "ADD %x %x\n", *(int*)$esp, $eax
continue
end
break *0x411a60
commands
silent
printf "COUNTED\n"
dumptab
continue
end
break *0x419145
commands
silent
printf "HOMED\n"
dumprecs3
continue
end
continue
"""


def large_log(cfg):
    """_large_probes() under the debugger -> {proc: {"counted": [(name, weight)], "homes": {name: offset or None},
    "loop": names entered by the loop pass (0x40f1d8, before the list walk)}}."""
    from ssm import live
    d = os.path.join(cfg.work, "test-large")
    os.makedirs(d, exist_ok=True)
    src = os.path.join(d, "lgprobe.cpp")
    with open(src, "w") as f:
        f.write(_large_probes())
    lines, produced, log = alloc.run(cfg, src, alloc._prefix(cfg, 6), "-S", os.path.join(d, "out"), LARGE_GDB)
    if not produced:
        return None, log[-400:]
    names = [p[0] for p in live.procs(open(produced, errors="replace").read())]
    out, cur, lastp, adds = {}, None, 0, []
    for l in lines:
        f = l.split()
        if not f:
            continue
        if f[0] == "P":
            lastp = int(f[1])
        elif f[0] == "ADD":
            adds.append((int(f[1], 16), int(f[2], 16)))
        elif f[0] == "COUNTED":
            cur = out.setdefault(names[lastp - 1] if 0 < lastp <= len(names) else "?", {"counted": [], "homes": {}})
            cur["adds"], adds = adds, []
        elif f[0] == "T" and cur is not None:
            e = alloc.Entry(f)
            cur["counted"].append((e.name, e.w))
            cur.setdefault("names", {})[e.rec] = e.name
        elif f[0] == "R" and cur is not None:
            cur["homes"][f[5] if len(f) > 5 else "-"] = int(f[4]) if int(f[3], 16) & 0x10 else None
    for v in out.values():
        # the loop pass is the caller 0x40f247/0x40f284 (0x40f1d8 at IR building); the list walk returns to 0x40f16a
        v["loop"] = [v.get("names", {}).get(r, "?") for c, r in v.get("adds", []) if c in (0x40f247, 0x40f284)]
    return out, None


def section_large(cfg):
    """Who gets one of the 127 entries and in what order (the order the sort keeps for ties), the base-index gate of the
    strength reduction, and the plain if that is not halved."""
    lg, why = large_log(cfg)
    if not check(lg is not None, "the large-function probes compile under the debugger (%s)" % why):
        return False

    def fn(part):
        return lg.get(next((p for p in lg if part in p), "?"), {})
    tie = [n for n, w in fn("lgTie")["counted"]]
    good = check(tie == list("kpqrstuvw"), "entries in declaration order, not first use: a tie keeps it (%s)" % tie)
    lp = fn("lgLoop")
    good &= check(lp["loop"] == ["d", "i", "n", "b"] and [n for n, w in lp["counted"]][:4] == ["d", "i", "n", "b"],
                  "values assigned inside a loop are entered first, in the order of those assignments (%s)" % lp["loop"])
    full = fn("lgFull")
    good &= check(len(full["counted"]) == 127 and "x" not in [n for n, w in full["counted"]] and full["homes"].get("x"),
                  "130 unused locals fill the table: x gets no entry and a home (%d entries, x at %s)"
                  % (len(full["counted"]), full["homes"].get("x")))
    late, early = fn("lgLsrLate")["counted"], fn("lgLsrEarly")["counted"]
    good &= check(any(n == "-" for n, w in early) and not any(n == "-" for n, w in late),
                  "p[ i ] is strength-reduced only when p's entry was made among the first 32")
    pi = dict(fn("lgPlainIf")["counted"])
    good &= check((pi.get("x"), pi.get("y"), pi.get("z")) == (2 * 256 + 1 - 128, 512, 512) and pi.get("w") == 256 + 33,
                  "a plain if holding an if/else is not halved (z, y 2 uses, x 1 + 129/256); with `break;` it is (w %s) (%s)"
                  % (pi.get("w"), pi))
    return good


# the colouring's call constraint (reference/BCC32-ALLOCATOR.md, "The colouring"): p dies in the statement that calls
# p->get(); it is kept out of EAX/EDX/ECX (constraint 0x1c00, so EBX) when the call is not the whole right side
COLOUR_PROBES = r'''
struct ColPT { int a; int get(); };
struct ColMV { void open( int ); };
ColPT *colFindPT( int );
ColMV *colFindMV( int );

void colPlain( int k )
{
   ColMV *m = colFindMV( k );
   ColPT *p = colFindPT( k );
   int t = p->get();
   if( t )
      m->open( t );
}
void colConverted( int k )
{
   ColMV *m = colFindMV( k );
   ColPT *p = colFindPT( k );
   unsigned t = p->get();
   if( t )
      m->open( t );
}
void colNested( int k )
{
   ColMV *m = colFindMV( k );
   ColPT *p = colFindPT( k );
   m->open( p->get() );
}
void colLater( int k )
{
   ColMV *m = colFindMV( k );
   ColPT *p = colFindPT( k );
   int t = p->get();
   m->open( t );
   p->a = 0;
}
'''


def section_colouring(cfg):
    """A value that dies in a call's statement escapes the call's constraint only when the call is the statement's whole
    right side (no conversion around it): `int t = p->get();` p EAX; `unsigned t = p->get();` (a signedness conversion,
    no code), `m->open( p->get() )` and a mention after the call put p in EBX (showScanMovie, HudMtrWeapDisplay::onAdd)."""
    src = os.path.join(ROOT, FILE)
    with open(src) as f:
        probes = f.read() + COLOUR_PROBES
    good = True
    for name, want in (("colPlain", "EAX"), ("colConverted", "EBX"), ("colNested", "EBX"), ("colLater", "EBX")):
        tp, why = alloc.table(cfg, src, name, probes)
        if not check(tp is not None, "the table of %s (%s)" % (name, why or "")):
            good = False
            continue
        col = {e.name: e for e in tp["dump"].get("COLOURED") or []}
        p = col.get("p")
        good &= check(p is not None and p.reg() == want and bool(p.con & 0x1c00) == (want == "EBX"),
                      "%s: p in %s, constraint %s (want %s)" % (name, p and p.reg(), p and "%04x" % p.con, want))
    return good


# phantom entries (reference/BCC32-ALLOCATOR.md, "Phantom entries"): a definition never read is counted before the
# sort and dropped after the cut (0x4115e5): the record keeps its entry and weight, and no instruction mentions it
PHANTOM_PROBES = r'''
struct PhObj { int a; int b; int arr[ 8 ]; };
void phH( int );

void phDeadInLoop( PhObj *p, int n )
{
   for( int i = 0; i < n; i++ )
   {
      int dead = p->b;
      phH( p->arr[ i & 7 ] );
   }
}
void phConstInLoop( PhObj *p, int n )
{
   for( int i = 0; i < n; i++ )
   {
      const int mask = 7;
      phH( p->arr[ i & mask ] );
   }
}
'''


def section_phantom(cfg):
    """A dead definition in a loop (`int dead = p->b;`) and a const local (`const int mask = 7;`): an entry of the loop's
    weight (4), made first by the loop pass, flagged PHANTOM by `--table`, and the same code as without it."""
    src = os.path.join(ROOT, FILE)
    with open(src) as f:
        probes = f.read() + PHANTOM_PROBES
    good = True
    for name, var in (("phDeadInLoop", "dead"), ("phConstInLoop", "mask")):
        tp, why = alloc.table(cfg, src, name, probes)
        if not check(tp is not None, "the table of %s (%s)" % (name, why or "")):
            good = False
            continue
        s = tp["dump"].get("SORTED") or []
        e = next((x for x in s if x.name == var), None)
        ghosts = alloc.phantoms(tp)
        good &= check(e is not None and e.w == 4 * alloc.UNIT and e.rec in ghosts,
                      "%s: `%s` has an entry of weight 4 and is a phantom (%s)" % (name, var, e and e.w))
        good &= check(var not in "\n".join(l for l in tp["fn"].text if "?live" in l),
                      "%s: no ?live comment names `%s`" % (name, var))
        made = alloc.creation(tp)
        good &= check(e is not None and made.get(e.rec, (None, ""))[1] == "loop pass" and made[e.rec][0] == 0,
                      "%s: `%s` is made first, by the loop pass" % (name, var))
    return good


def section_variants_pick(cfg):
    """`ssm alloc FILE NAME --variants F --pick LABEL` (every mode): the argument parser takes them and the text compiled
    is the picked block's; a missing or wrong --pick is refused before anything is compiled (no debugger needed)."""
    import argparse
    import subprocess
    import tempfile
    from ssm import live as livemod
    src = os.path.abspath(FILE)
    with open(src) as f:
        text = f.read()
    old = BREAK[0][0]
    good = True
    with tempfile.TemporaryDirectory() as d:
        vf = os.path.join(d, "v.txt")
        with open(vf, "w") as f:
            f.write("== first\n<<<<\n%s\n====\n%s\n>>>>\n== second\n<<<<\n%s\n====\n%s\n>>>>\n"
                    % (old, BREAK[0][1], old, old + " "))
        a = argparse.Namespace(variants=[vf], pick="first", sub=None, with_=None, within=None, text_rev=None, what=WHAT)
        v = livemod.variant_text(cfg, a, src)
        good &= check(v is not None and v[0] == text.replace(old, BREAK[0][1], 1) and "first" in v[1],
                      "alloc --variants F --pick first: the picked block's text is compiled (%s)" % (v and v[1]))
        r = subprocess.run([os.path.join(ROOT, "bin", "ssm"), "alloc", FILE, WHAT, "--table", "--variants", vf],
                           capture_output=True, text=True)
        good &= check(r.returncode != 0 and "--pick LABEL" in r.stdout + r.stderr and "'first'" in r.stdout + r.stderr,
                      "alloc --variants without --pick names the labels (%s)" % (r.stdout + r.stderr).strip()[-120:])
    return good


def _slot(name, at, size=4, what="home", pos=None, n=10):
    return dict(name=name, at=at, size=size, what=what, pos=pos, n=n, cut=pos is not None and pos >= alloc.CAP,
                why="BELOW THE CUT (#%d of %d)" % (pos, n) if pos is not None and pos >= alloc.CAP else "address-taken",
                caller="pass 1")


def _fverdict(slots, pairs, frames=(12, 12), ebp=True, first=None, ml=None):
    """frame_verdict() on synthetic slots; pairs {our offset: the original's} (two paired uses each), or {our offset:
    {the original's: uses}}; ml: {our offset: {the original's: [lines]}}."""
    from collections import Counter
    m = {o: Counter(t) if isinstance(t, dict) else Counter({t: 2}) for o, t in pairs.items()}
    back = {}
    for o, c in m.items():
        for t, k in c.items():
            back.setdefault(t, Counter())[o] += k
    fmt = (lambda o: "[ebp%s0x%x]" % ("-" if o < 0 else "+", abs(o))) if ebp else (lambda o: "[esp+0x%x]" % o)
    return " ".join(alloc.frame_verdict(slots, m, back, first or {}, ebp, frames, fmt, ml=ml))


def section_frame_pairing():
    """The verdicts of the 2026-12-02 fix: a home whose uses pair with several offsets anchors no claim (one variable
    per block there, or a stray use set aside), two homes with each other's offsets, a gap across unpaired slots, and
    no verdict when too few homes pair safely."""
    good = True
    # HercPlugin::consoleCallback: `target` [ebp-0xc] pairs with [ebp-0x228] in one arm and [ebp-0x214] in another
    v = _fverdict([_slot("id", -8), _slot("target", -0xc), _slot("mgr", -0x10), _slot("srv", -0x14)],
                  {-8: -8, -0xc: {-0x228: 4, -0x214: 3}, -0x10: -0xc, -0x14: -0x10},
                  ml={-0xc: {-0x228: [999, 1001, 1003, 1003], -0x214: [1051, 1055, 1060]}})
    good &= check(v.startswith("`target` pairs with 2 offsets in the original ([ebp-0x228] in lines 999-1003, [ebp-0x214] "
                               "in lines 1051-1060): one variable per block there") and "home between" not in v,
                  "several offsets in blocks of lines: one variable per block, no home claimed (%s)" % v[:120])
    # the same offsets with interleaved lines: a mispairing, set aside; the walk goes on (mgr is nearer: one record more)
    v = _fverdict([_slot("id", -8), _slot("target", -0xc), _slot("mgr", -0x10), _slot("srv", -0x14)],
                  {-8: -8, -0xc: {-0x228: 4, -0x214: 3}, -0x10: -0xc, -0x14: -0x10},
                  ml={-0xc: {-0x228: [999, 1060, 1003, 1003], -0x214: [1001, 1055, 1051]}})
    good &= check(not v.startswith("`target` pairs") and "home between" not in v,
                  "interleaved lines: not one variable per block, and no home anchored on it (%s)" % v[:120])
    # ssPostLoadoutActionEvents: `run` has one use on [ebp-0xd] and one on [ebp-0x4]: a stray pairing anchors nothing
    v = _fverdict([_slot("run", -4), _slot("first", -8), _slot("count", -0xc), _slot("value", -0x10),
                   _slot("ev", -0x48, size=56)],
                  {-4: {-0xd: 1, -4: 1}, -8: {-8: 2, -4: 1}, -0xc: -0xc, -0x10: -0x14, -0x48: -0x4c}, frames=(72, 76))
    good &= check(v.startswith("the original has a 4-byte home between `count` and `value`") and "9-byte" not in v,
                  "a stray use set aside: the gap is named after the last safe home (%s)" % v[:100])
    # drawSensorRangeRings: a stray use on a slot that otherwise agrees: the frames agree
    v = _fverdict([_slot("sfc", -4), _slot("angle", -8), _slot("<temp>", -0xc), _slot("<temp>", -0x10)],
                  {-4: -4, -8: -8, -0xc: {-0x10: 1, -0xc: 1}, -0x10: -0x10}, frames=(16, 16))
    good &= check(v.startswith("the frames agree slot by slot (16 bytes)"), "a stray use does not make a home (%s)" % v[:90])
    # ESBasePlugin::consoleCallback: pm and reps hold each other's slots around two <temp>s that agree
    v = _fverdict([_slot("a", -0x274), _slot("pm", -0x278), _slot("<temp>", -0x27c), _slot("<temp>", -0x280),
                   _slot("reps", -0x284), _slot("i", -0x288)],
                  {-0x274: -0x274, -0x278: -0x284, -0x27c: -0x27c, -0x280: -0x280, -0x284: -0x278, -0x288: -0x288})
    good &= check(v.startswith("`pm` and `reps` have each other's slots") and "the other way round" in v,
                  "two homes exchanged: a swap, no home claimed (%s)" % v[:90])
    v = _fverdict([_slot("a", -4), _slot("b", -8), _slot("c", -0xc), _slot("d", -0x10)],
                  {-4: -4, -8: -0xc, -0xc: -0x10, -0x10: -8})
    good &= check(v.startswith("3 homes sit in another order in the original (ours `b`, `c`, `d`; the original's `d`, `b`, `c`)"),
                  "three homes rotated: another order (%s)" % v[:110])
    # GuiPilotSummaryCtrl::load: a <temp> far down pairs with newExtent's slot: built straight into it there
    v = _fverdict([_slot("newExtent", 0, size=8), _slot("a", 8), _slot("b", 12), _slot("<temp>", 0x10, size=8)],
                  {0: 0, 8: 8, 12: 12, 0x10: 0}, ebp=False)
    good &= check(v.startswith("`<temp>` pairs with `newExtent`'s slot in the original ([esp+0x0])") and "records more" not in v,
                  "a record on the slot of a home that agrees: built in place there (%s)" % v[:100])
    # Damage::repair: `this` homed in ours only; `remaining` next pairs with this's slot: one record more, not in place
    v = _fverdict([_slot("this", -4), _slot("remaining", -8), _slot("c", -0xc)], {-4: -4, -8: -4, -0xc: -8})
    good &= check(v.startswith("ours has one record more before `remaining`") and "`this`" in v,
                  "the home just before on the same original slot: ours has it more (%s)" % v[:90])
    # a gap across slots of ours that pair with nothing: not one home
    v = _fverdict([_slot("a", -4), _slot("u1", -8), _slot("u2", -0xc), _slot("b", -0x10), _slot("c", -0x14)],
                  {-4: -4, -0x10: -0x18, -0x14: -0x1c})
    good &= check(v.startswith("8 bytes not accounted for between `a` and `b`") and "2 slots of ours pair with nothing" in v
                  and "-byte home" not in v, "a gap across unpaired slots is not one home (%s)" % v[:110])
    # too few homes paired safely: no verdict
    v = _fverdict([_slot("a", -4), _slot("b", -8), _slot("c", -0xc), _slot("d", -0x10)],
                  {-4: -4, -8: {-8: 1, -0x20: 1}})
    good &= check(v.startswith("not judged: only 1 of 4 homes pair safely"), "under half paired safely: not judged (%s)" % v[:80])
    return good


def section_frame_verdict():
    """`--frame`'s verdict on synthetic layouts: the first slot where ours and the original's part."""
    good = True
    v = _fverdict([_slot("have", -4), _slot("have", -8), _slot("t", -12, what="temp")], {-4: -8, -8: -8, -12: -12},
                  first={-4: ("fistp DWORD PTR [ebp-0x4]", "fistp DWORD PTR [ebp-0xc]")})
    good &= check(v.startswith("the original has a 4-byte home before `have`") and "below the cut" in v
                  and "the original's first use of [ebp-0x4]: `fistp DWORD PTR [ebp-0x4]`" in v,
                  "a home 4 bytes further in the original: one home more before it (%s)" % v[:90])
    v = _fverdict([_slot("a", -4), _slot("<temp>", -8, pos=31, n=65), _slot("b", -12)], {-4: -4, -12: -8})
    good &= check(v.startswith("ours has one record more before `b`") and "`<temp>` ([ebp-0x8], BELOW THE CUT (#31 of 65))" in v
                  and "BELOW THE CUT in ours (#31 of 65 entries" in v, "an unpaired home of ours, the next one nearer in the "
                  "original: ours has one record more, below the cut (%s)" % v[:90])
    v = _fverdict([_slot("a", 0), _slot("x", 4), _slot("b", 8)], {0: 0, 4: 4, 8: 12}, ebp=False)
    good &= check(v.startswith("the original has a 4-byte home between `x` and `b`"), "an ESP frame counts up (%s)" % v[:70])
    v = _fverdict([_slot("a", -4), _slot("y", -8), _slot("t", -12, what="temp")], {-4: -4, -8: -8, -12: -8})
    good &= check(v.startswith("`y` is an expression temporary in the original and a home in ours"),
                  "a home where the original has the temporary ours has below: a temporary there (%s)" % v[:70])
    v = _fverdict([_slot("a", -4), _slot("t", -8, what="temp")], {-4: -4, -8: -8}, frames=(8, 8))
    good &= check(v.startswith("the frames agree slot by slot (8 bytes)") and "not the frame" in v, "all agree (%s)" % v)
    v = _fverdict([_slot("a", -4)], {-4: -4}, frames=(8, 12))
    good &= check(v.startswith("every paired slot agrees, but the frames differ by 4 bytes"), "the totals differ (%s)" % v[:60])
    fr = alloc.parse_frame(["BEGIN 3", "SORTED 40"] + ["S %d %d r%d" % (k, 1000 - k, k) for k in range(40)] +
                           ["H 4190df r33 k=0 fl=09 r3=1 tk=5 sz=4 idx=31 reg=0 <temp>", "Z f48=0 size=4 al=3", "O r33 -4",
                            "H 4190df r2 k=1 fl=39 r3=1 tk=4 sz=4 idx=2 reg=0 n", "Z f48=0 size=4 al=3", "O r2 -8",
                            "H 41913a r9 k=0 fl=29 r3=1 tk=e sz=16 idx=31 reg=0 box", "Z f48=0 size=16 al=3", "O r9 -24",
                            "FRAME -24 0", "TMP 4 0 -24", "TMP 4 0 -24", "TMP 8 4 -24"])
    slots, homes, tmax, unhomed = alloc.frame_slots(fr)
    good &= check([(s["name"], s["at"], s["why"]) for s in slots[:3]] ==
                  [("<temp>", -4, "BELOW THE CUT (#33 of 40)"), ("n", -8, "a parameter homed: address-taken"),
                   ("box", -24, "an aggregate (by its type)")] and homes == 24 and tmax == 12
                  and [(s["at"], s["size"]) for s in slots[3:]] == [(-28, 4), (-36, 8)],
                  "parse_frame/frame_slots: the cut's position from the sorted table, why each home, the temporaries "
                  "below the homes (%s)" % [(s["name"], s["at"], s["why"]) for s in slots])
    return good


# ssVehicleStatsFitCaps as it stood before it matched (d34b0d56^), with that revision's rounding macro.  The whole old
# file no longer compiles against today's headers, so the fixture is today's file with this one function put back.
FRAME_OPEN_OLD = """#define SS_STAT_ROUND1_OLD( x ) ( (long double) (Int32) ( ( ( x ) + 0.05f ) * 10.0f ) * 0.1L )
//@WRITTEN 0x00479eb4 ssVehicleStatsFitCaps
bool ssVehicleStatsFitCaps( Vehicle *vehicle, float capMass, float addMass, float capCombat,
                            float addCombat )
{
   m_fpuSetControlState( 0x0f7f );
   if( capCombat != 0.0f )
   {
      const float have = SS_STAT_ROUND1_OLD( addCombat + vehicle->totalCombatValue );
      if( SS_STAT_ROUND1_OLD( capCombat ) < have )
         return false;
   }
   if( capMass != 0.0f )
   {
      const float have = SS_STAT_ROUND1_OLD( addMass + vehicle->totalMass );
      if( SS_STAT_ROUND1_OLD( capMass ) < have )
         return false;
   }
   return true;
}
"""


def section_frame_open(cfg):
    """`ssm alloc --frame` on an open function: ssVehicleStatsFitCaps before it matched, whose original has a 4-byte
    home before `have`."""
    with open(os.path.join(ROOT, "src/game/code/ssVehicleModule.cpp"), errors="replace") as f:
        now = f.read()
    marker = "//@WRITTEN 0x00479eb4 ssVehicleStatsFitCaps\n"
    a = now.find(marker)
    b = now.find("\n}\n", a) if a >= 0 else -1
    if b < 0:
        return check(False, "--frame on ssVehicleStatsFitCaps: the function's marker is no longer in the file")
    old = now[:a] + FRAME_OPEN_OLD + now[b + 3:]
    r, why = alloc.frame_log(cfg, os.path.join(ROOT, "src/game/code/ssVehicleModule.cpp"), "0x00479eb4", old)
    if not check(r is not None, "--frame on ssVehicleStatsFitCaps (%s)" % why):
        return False
    out = "\n".join(alloc.render_frame(r))
    names = [s["name"] for s in r["slots"] if s["what"] == "home"]
    good = check(names == ["have", "have"] and r["homes"] == 8 and r["tmax"] == 4, "two homes, one 4-byte temporary (%s)" % names)
    good &= check("verdict: the original has a 4-byte home before `have`" in out, "the verdict: %s"
                  % next((l for l in out.split("\n") if "verdict" in l), "none"))
    return good


# --source --target (ssm/wsolve.py): the five functions that matched by weight-only rewrites, from the text each proof
# was run on (the table rewrite that said what the original's table is), with the compiler's table of that text kept in
# reference/alloc/solve-source-tables-2026-12-03.json (no debugger needed).  `answer`: the rewrites of the match that the
# model must put among the combinations it compiles first (the code-only rewrite a round adds is not the model's:
# ChatPlugin's flushChannel branch sense, L352 reversecond [flip])
WSOLVE_TABLES = "reference/alloc/solve-source-tables-2026-12-03.json"
WSOLVE_CHAT = ("""         if( (UInt32) event->eventKey > SS_CHANNEL_EVENT_KEY_MAXIMUM )
            delete event;
         else
         {
""", """         if( (UInt32) event->eventKey <= SS_CHANNEL_EVENT_KEY_MAXIMUM )
         {
""", """               postEventTo( event, ChatSchedulerId );
            }
         }
         break;
      }
      case FlushChannel:""", """               postEventTo( event, ChatSchedulerId );
            }
         }
         else
            delete event;
         break;
      }
      case FlushChannel:""")
WSOLVE_ANSWERS = {
    "chat": {"L182 earlyblock: if( c ) work; break; -> if( !c ) break; work; break;",
             "L350 elsebreak: if( c ) { ..break } rest -> .. else { rest }"},
    # and a round adds `L827 movetouse: every T x; ..` (the homes' order: the model sees it, the target does not)
    "damage": {"L849 elsereturn: if( a ) { ..return } if( b ) .. -> .. else if( b ) .."},
    "playing": {"L968 zeroinit: const UInt8 playing = ..; in a body -> UInt8 playing = false; before the loop, `playing = "
                "..;` in place, and its if as `if( !a ) continue; else { .. }` [flip]"},
    # the target holds in the base table already (n 2 against the strnew temporaries' 2.02): the match is a code change
    # (the do loops as for loops with one n) that keeps it; the model scales c7 and c11 by their call's loop (x4: 8.06)
    # where the compiler's table after the change counts 16, so the merged n (10) is judged with wsolve.TEMP_SLACK
    "scoreboard": {"L612 forwhile: every loop: init; do { B step; } while( c ); -> for( init; ; ) { B step; if( !c ) "
                   "break; } (2 loops), their n declared once at the function's top"},
    "fields": {"L695 zeroinit: const char **slot; -> const char **slot = NULL; (a dead initialiser)"},
}


def _wsolve_text(name, case):
    """The text a known answer's proof ran on: the commit before the match, with the form the proof had (Damage::repair's
    self arm first, ChatPlugin's killChannel `<=` with the delete in the else)."""
    text = _git_show(case["rev"], case["file"])
    if name == "chat":
        a, b, c, d = WSOLVE_CHAT
        assert text.count(a) == 1 and text.count(c) == 1
        text = text.replace(a, b).replace(c, d, 1)
    if name == "damage":
        L = text.split("\n")
        assert L[845].strip() == "if( slot != 0 )" and L[858].strip() == "else"
        text = "\n".join(L[:845] + ["      if( slot == 0 )", "      {"] + L[860:890] + ["      }", "      else", "      {"] +
                         L[847:857] + ["      }"] + L[891:])
    return text


def section_wsolve_grammar():
    """The --target grammar, the target a --rewrite SPEC's table asks for, and the model's table of a variant (no
    compiler)."""
    from ssm import wsolve
    good = True
    T = wsolve.TEntry
    base = [T(("c", 2), "self", 900, 900, 2.0), T(("c", 0), "n", 900, 900, 0.0), T(("c", 1), "x", 300, 300, 1.0),
            T(("c", 3), "<temp>", 200, 200, 3.0, True)]
    base = wsolve.order(base)
    good &= check([e.name for e in base] == ["n", "self", "x", "<temp>"], "wsolve.order: a tie goes to the entry made first")
    tg = wsolve.parse_target("self>n,x<@2|-x,+1@1", base)
    good &= check(tg.alts == [[("above", ("c", 2), ("c", 0)), ("ge", ("c", 1), 2)],
                              [("ge", ("c", 1), 31), ("pad", 1, 1)]], "--target: X>Y, X<@P, -X, +N@P, alternatives (%s)" % tg.alts)
    try:
        wsolve.parse_target("nobody>n", base)
        good &= check(False, "--target: an unknown name is refused")
    except ValueError:
        pass
    ev = wsolve.evaluate(tg, base, base)
    good &= check(ev[0] == 1, "--target: self ties n and n was made first: 1/256 missing (%s)" % (ev,))
    tf = wsolve.target_from_order(base, [1, 0, 2, 3])
    good &= check(tf.alts == [[("above", ("c", 2), ("c", 0))]], "--target-from-rewrite: the one pair the SPEC swaps (%s)" % tf.alts)
    good &= check(alloc.change_final(("up", 2, 0), 4) == [2, 0, 1, 3] and alloc.change_final(("out", 1, 3), 4) == [0, 2, 3, 1]
                  and alloc.change_final((("up", 2, 0), ("down", 0, 3)), 4) == [2, 1, 3, 0],
                  "--solve --source: --solve's answer as the target table")
    tp = wsolve.target_from_order(base, [0, None, 1, 2, 3])
    good &= check(tp.alts == [[("pad", 1, 1)]], "--target-from-rewrite: a pad asks for an entry more there (%s)" % tp.alts)
    good &= check(not wsolve.overlap([(5, 5, "a")], [(5, 5, "b")]) and wsolve.overlap([(5, 9, "a")], [(6, 6, "b")]),
                  "wsolve.overlap: two insertions at one place combine; an insertion inside a replaced span does not")
    # the model on a text: `if( c ) continue; rest` halves rest, `.. else { rest }` keeps it whole (the fold)
    text = "void f( int n, int k )\n{\n   for( int i = 0; i < n; i++ )\n   {\n      if( k ) continue;\n      g( n );\n   }\n}\n"
    m = wsolve.Model(text, 1, 8, ["n", "k", "i"])
    body = text.replace("      g( n );\n", "      else\n         g( n );\n")
    mv = m.of(body)
    good &= check(m.base["n"].uses == 1024 + 513 and mv["n"].uses == 1024 + 1024,
                  "wsolve.Model: the fold seen on a variant's text (%s -> %s)" % (m.base["n"].uses, mv["n"].uses))
    return good


def section_wsolve_known():
    """The model's search finds the weight part of each known match from its proof's text: the answer's rewrites are
    one of the combinations `--source --target` compiles first (no compile here)."""
    import json
    from ssm import shapes, wsolve
    good = True
    cfg = config.Config()
    with open(os.path.join(ROOT, WSOLVE_TABLES)) as f:
        cases = json.load(f)
    for name, case in sorted(cases.items()):
        text = _wsolve_text(name, case)
        base = [wsolve.TEntry(("c", c), nm, cnt, prio, float(c), bool(tmp), bool(addr), made)
                for c, nm, cnt, prio, tmp, addr, made in case["base"]]
        m = wsolve.Model(text, case["first"], case["last"], case["names"],
                         set(case["members"]) if case["members"] is not None else None, case["agg"], set(case["globals"]))
        m.anchor(base)
        target = wsolve.parse_target(case["target"], base)
        vs, _, _ = shapes.generate(text, case["first"], case["last"], [k for k in wsolve.WEIGHT_KINDS if k in shapes.KINDS], 1, cfg)
        vs = [v for v in vs if not shapes.is_locator(shapes.label(v))]
        every, start, evals, reached = wsolve.explore(m, base, target, vs, text)
        g, near, other = wsolve.ranked(every, start)
        picks = wsolve.minimal(g + near[:3] + other)[:12]
        sets = [{shapes.label(vs[i]) for i in c.idx} for c in picks]
        want = WSOLVE_ANSWERS[name]
        if want is None:
            good &= check(start.missing == 0, "--source --target %s (%s %s): the target holds as it is (the difference is "
                                              "code; see WSOLVE_ANSWERS)" % (name, case["va"], case["target"]))
            continue
        at = next((k for k, s in enumerate(sets) if s == want), None)
        good &= check(at is not None, "--source --target %s (%s %s): the answer is pick #%s of %d (%d variants, %d scored)"
                      % (name, case["va"], case["target"], at, len(picks), len(vs), evals))
        if at is None:
            for s in sets[:6]:
                print("      pick:", sorted(s))
    return good


def main():
    good = True
    # parsing, without a compiler
    lines = ["F 1 1", "SORTED", "T 0 2304 1f 4 40 0 1800372 00 09 01 02 4 i", "T 1 256 1e 1 40 0 1800088 01 09 01 00 4 -",
             "R 1800372 00 09 01 02 00 05/4 i"]
    d = alloc.parse(lines)
    good &= check(d["F"] == [(1, 1)] and len(d["SORTED"]) == 2, "parse: runs and table rows")
    e0, e1 = d["SORTED"]
    good &= check(e0.name == "i" and e0.reg() == "ECX" and e0.w == 2304 and alloc.mentions(e0.w) == "9",
                  "parse: an entry's name, register and weight in uses")
    good &= check(e1.temp and alloc.label(d["SORTED"], e1) == "@temp1" and e1.kind == 1, "parse: a temporary's @temp name")
    # an address in an edited file: state/ knows the function under its old name; the `//@` marker names it
    from ssm import live as livemod
    cfg0 = config.Config()
    edited = ("// a comment\n//@WRITTEN 0x004adb90 ssRunCallbackOverSetMembers\n"
              "static bool ssRunCallbackOverSetMembersX( Vehicle *self, SSObjectEvent *ev )\n{\n   return false;\n}\n")
    pn = ["@ssRunCallbackOverSetMembersX$qqrp7Vehiclep13SSObjectEvent", "@other$qv"]
    got, why = livemod.select(cfg0, pn, "0x004adb90")
    good &= check(not got and "marker" in why, "alloc 0xVA, edited file, no text: not resolved, the reason says so")
    got, why = livemod.select(cfg0, pn, "0x004adb90", edited)
    good &= check(got == pn[:1], "alloc 0xVA, edited file: the `//@WRITTEN 0xVA` marker names the function (%s %s)" % (got, why))
    got, why = livemod.select(cfg0, pn, "0x4adb90", edited.replace("WRITTEN 0x004adb90", " 0x4adb90"))
    good &= check(got == pn[:1], "and a plain `//@ 0xVA` marker without leading zeros")
    # --propose: the original's home written once after a call ours keeps in a register, found from the definition by a
    # unique anchor even where the alignment slid (HercPlugin::consoleCallback's orbitCamera, [ebp-0x1b8] against ESI)
    theirs = ["push ebp", "mov ebp,esp", "mov edx,<_DATA+0x6ef>", "call DWORD PTR [ecx+0x6c]",
              "mov DWORD PTR [ebp-0x1b8],eax", "mov edx,DWORD PTR [ebp-0x1b8]", "test edx,edx", "mov eax,DWORD PTR [ebp-0x1b8]"]
    ours = ["push ebp", "mov ebp,esp", "mov edx,<_DATA+0x6ef>", "call DWORD PTR [ecx+0x6c]", "mov esi,eax", "test esi,esi",
            "mov eax,esi"]
    pt = [livemod._parse(x) for x in theirs]
    po = [livemod._parse(x) for x in ours]
    ft = livemod._Frame(pt)
    st = []
    for k, (mn, ops) in enumerate(pt):
        st.append([ft.slot(o) for o in ops])
        ft.step(k, mn, ops, pt[k + 1] if k + 1 < len(pt) else None)

    class FnStub:
        at = [{}, {"ESI": "orbitCamera"}]
    owner = [0, 0, 0, 0, 0, 1, 1]
    wo = alloc.written_once(pt, st)
    good &= check(-0x1b8 in wo and wo[-0x1b8][1] == [5, 7], "--propose: [ebp-0x1b8] is written once and read twice (%s)" % wo)
    k = alloc._def_counterpart(pt, po, {3: 5}, 4, -0x1b8, st, FnStub, owner, {"orbitCamera": [8]}, theirs=theirs, ours=ours)
    good &= check(k == 8, "--propose: the definition's counterpart by the unique anchor, not the slid pair: orbitCamera (%s)" % k)
    order = [1, 0, 2]
    perm = alloc._perm(order, [3, 2, 1], [e0, e1, e0])
    good &= check(perm == [(0, 1, 3), (1, 0, 2)], "a move keeps the weight column")
    # --source: what an answer asks of the named candidates, and the model's count of a text
    srt = alloc.parse(["SORTED", "T 0 2304 0 0 0 0 1 00 09 01 02 4 i", "T 1 1024 0 0 0 0 2 00 09 01 02 4 rep",
                       "T 2 512 0 0 0 0 3 00 09 01 02 4 -"])["SORTED"]
    good &= check(alloc.wants(("up", 1, 0), srt) == {"rep": 1, "i": -1}, "--source: `rep must outrank i` wants rep heavier, i lighter")
    good &= check(alloc.wants(("up", 2, 0), srt) == {"i": -1}, "--source: a temporary is not looked for in the text")
    good &= check(alloc.orderings(("up", 1, 0), srt) == [("gap", "rep", "i")] and
                  alloc.orderings(("up", 2, 0), srt) == [("down", "i", None)] and
                  alloc.orderings(("out", 1, 2), srt) == [("down", "rep", None)], "--source: the orderings an answer asks for")

    class Stub:
        members, vars = None, {}
    text = ["void f( Node *rep, Int32 n )", "{", "   g( rep );", "   for( Int32 i = 0; i < n; i++ )", "   {",
            "      if( i == 2 )", "         h( rep );", "   }", "   g( &n );", "}"]
    good &= check(alloc.model_priority(Stub, text, "rep") == 256 + 513, "--source: a use at the top 1, in an if arm in a loop 2.00")
    good &= check(alloc.model_priority(Stub, text, "n") == -1, "--source: an address-taken parameter with few uses is no candidate")
    # --solve-budget: the focus on candidates whose register differs from the original's, and the names a change gives
    from collections import Counter
    tab = alloc.parse(["SORTED", "T 0 2304 0 1 0 0 a1 00 09 01 02 4 i", "T 1 1024 0 2 0 0 a2 00 09 01 02 4 rep",
                       "T 2 512 0 4 0 0 a3 00 09 01 02 4 x", "T 3 256 0 8 0 0 a4 00 09 01 02 4 y",
                       "T 4 128 0 10 0 0 a5 00 09 01 02 4 z", "COUNTED", "T 0 2304 0 0 0 0 a2 00 09 01 02 4 rep"])
    s5 = tab["SORTED"]
    col = {e.rec: e for e in s5}
    differ, near = alloc.focus(s5, col, {"i": Counter({"EAX": 3}), "x": Counter({"EBX": 2, "ECX": 1})})
    good &= check(differ == {2} and near == {1, 2, 3}, "focus: x (ECX, the original EBX) differs; its neighbours are near")
    singles = alloc.moves(s5)
    f = alloc.focused(singles, near)
    good &= check(sorted(f, key=repr) == sorted(singles, key=repr) and all(m[0][1] in near or m[0][2] in near for m in f[:5])
                  and not (f[-1][0][1] in near or f[-1][0][2] in near), "focused: the same changes, those about the near ones first")
    good &= check(alloc.focused(singles, set()) == singles, "focused: no focus, the order kept")
    good &= check(alloc.named(("up", 1, 0), tab, {"i": Counter({"EAX": 3})}) ==
                  "rep (#1, 9 uses, prio 4, EDX; original -); i (#0, ? uses, prio 9, EAX; original EAX x3)",
                  "named: place, counted uses, priority, register and the original's (%s)"
                  % alloc.named(("up", 1, 0), tab, {"i": Counter({"EAX": 3})}))
    # scripts/solve_all.py reads --solve's output
    sys.path.insert(0, os.path.join(ROOT, "scripts"))
    import solve_all
    out = "\n".join([
        "   --solve-budget 150: 144 single changes of 16 entries (12 with a positive priority); 0 about the 0 candidates ..",
        "   as it is: DIFF, 101 of 102, distance 8",
        "   best so far (9 compiles): DIFF, 101 of 102, distance 6  p must rank below this: it is 19.25 too heavy",
        "   best so far (97 compiles): MATCH  rep must outrank this: it is 8.25 short",
        "   MATCH                              rep must outrank this: it is 8.25 short",
        "   DIFF, 101 of 102, distance 6       p must rank below this: it is 19.25 too heavy",
        "   DIFF, 101 of 102, distance 8       coordinator must outrank @temp4: it is 1.00 short",
        "   solved (97 compiles): rep must outrank this: it is 8.25 short",
        "   the candidates named: rep (#10, 0.51 uses, prio 0.51, EAX; original EAX); this (#1, ..)"])
    r = solve_all.parse(out)
    good &= check(r["solvable"] == "yes" and r["compiles"] == "97" and r["best"] == "MATCH" and r["singles"] == "144"
                  and r["entries"] == "16" and r["live"] == "12", "solve_all.parse: verdict, compiles, entries (%s)" % r)
    good &= check(r["lead"] == "rep must outrank this: it is 8.25 short (MATCH); p must rank below this: it is 19.25 too heavy "
                  "(DIFF, 101 of 102, distance 6)", "solve_all.parse: the lead, every change better than as it is, best first")
    r = solve_all.parse("\n".join(out.split("\n")[:4]))
    good &= check(r["solvable"] == "error" and r["compiles"] == "97" and r["best"] == "MATCH",
                  "solve_all.parse: a run stopped early keeps its best so far")
    r = solve_all.parse("   as it is: DIFF, 5 of 9, distance 3\n   not solved by priorities (150 compiles, the budget); the best "
                        "change: a must outrank b: it is 1.00 short (DIFF, 6 of 9, distance 2)\n"
                        "   DIFF, 6 of 9, distance 2           a must outrank b: it is 1.00 short")
    good &= check(r["solvable"] == "improves" and r["compiles"] == "150" and r["note"] == "budget reached",
                  "solve_all.parse: improves, at the budget")
    good &= check(r["entries_cut"] == "", "solve_all.parse: no entries_cut for a table of 16")
    r = solve_all.parse("   --solve-budget 150: 900 single changes of 65 entries (40 with a positive priority); ..\n"
                        "   as it is: DIFF, 298 of 390, distance 27")
    good &= check(r["entries_cut"] == "65", "solve_all.parse: entries_cut for a table of 65 (%s)" % r["entries_cut"])
    r = solve_all.parse("   #   candidate  uses\n   no register candidates: nothing to solve (0 entries, none with a positive priority)")
    good &= check(r["solvable"] == "no" and r["note"] == "no register candidates", "solve_all.parse: no register candidates")
    good &= section_cut()
    good &= section_retry(solve_all)
    good &= section_verdict()
    good &= section_lost()
    good &= section_zero_store()
    good &= section_frame_verdict()
    good &= section_frame_pairing()
    good &= section_table_fast()
    good &= section_cut_fast()
    good &= section_frame_giant()
    good &= section_wsolve_grammar()
    good &= section_wsolve_known()
    if os.environ.get("WSOLVE_ONLY"):
        return 0 if good else 1
    cfg = config.Config()
    # an address names a file-static function: state/ has its plain name, the listing a mangled proc name
    from ssm import live as livemod
    got, why = livemod.select(cfg, ["@ssAddVehicleQuotaAtTier$qpxn8SaveGame9Inventoryl", "@other$qv"], "0x004f0c48")
    good &= check(got == ["@ssAddVehicleQuotaAtTier$qpxn8SaveGame9Inventoryl"],
                  "an address selects a file-static function's proc (%s)" % (got or why))
    good &= section_variants_pick(cfg)
    # each run its own scratch, under the lane's directory; a killed run's is removed by the next
    d = alloc._run_dir(cfg)
    good &= check(os.path.basename(d) == str(os.getpid()), "a run's scratch is named by its process id (%s)" % d)
    if not alloc.debugger_ok():
        print("skip: no winedbg or gdb")
        return 0 if good else 1
    if os.environ.get("TABLE_ONLY"):
        return 0 if section_table(cfg) and good else 1
    if os.environ.get("PAD_ONLY"):
        return 0 if section_pad(cfg) and good else 1
    if os.environ.get("LARGE_ONLY"):
        return 0 if section_large(cfg) and good else 1
    good &= section_codegen(cfg)
    good &= section_sched(cfg)
    if os.environ.get("CODEGEN_ONLY"):
        return 0 if good else 1
    good &= section_scratch(cfg)
    good &= section_scratch_log(cfg)
    good &= section_frame_open(cfg)
    if os.environ.get("SCRATCH_ONLY"):
        return 0 if good else 1
    src = os.path.abspath(FILE)
    # two solves started together in one checkout and one lane both finish (they shared alloc/solve-0, and
    # one's cleanup deleted the other's gdb script)
    import subprocess
    runs = [subprocess.Popen([os.path.join(ROOT, "bin", "ssm"), "alloc", FILE, w, "--solve", "--limit", "2", "-j", "1"],
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            for w in (WHAT, "findRegistryEntryByKey")]
    outs = [p.communicate()[0] for p in runs]
    good &= check(all(p.returncode == 0 and "as it is:" in o and "Traceback" not in o for p, o in zip(runs, outs)),
                  "two --solve runs at once both finish (%s)" % "; ".join(o.strip().split("\n")[-1][:80] for o in outs))
    # the dumping run failing (winedbg offering no connection: solve_all's `KeyError: 'SORTED'` for onConnectionError)
    # is run again once, and a second failure is a plain error, not a KeyError
    real, n, fails = alloc.run, [0], set()

    def flaky(*args, **kw):
        n[0] += 1
        return ([], None, "winedbg did not offer a gdb connection: (simulated)") if n[0] in fails else real(*args, **kw)
    alloc.run = flaky
    try:
        fails = {2}
        t1, why1 = alloc.table(cfg, src, WHAT)
        n[0], fails = 0, {2, 3}
        t2, why2 = alloc.table(cfg, src, WHAT)
    finally:
        alloc.run = real
    good &= check(t1 is not None and bool(t1["dump"].get("SORTED")), "a dumping run that fails once is run again (%s)" % (why1,))
    good &= check(t2 is None and "gave no table" in why2 and "did not offer" in why2, "twice: a plain error (%s)" % (why2,))
    # --solve on a variant compiles the variant: ssDescribeSingleMountedType with descriptionTag declared first is no MATCH
    with open(src) as f:
        text = f.read()
    vtext = text
    for old, new in BREAK:
        assert vtext.count(old) == 1, old
        vtext = vtext.replace(old, new)
    tv, why = alloc.table(cfg, src, WHAT, vtext)
    if check(tv is not None and tv["copy"], "the table of a variant (%s)" % (why or "")):
        sc, _ = alloc.compile_scored(cfg, src, WHAT, tv["ordinal"], [], 0, tv["at"], tv["copy"])
        good &= check(sc is not None and sc[0] != "MATCH", "--solve scores the variant's text, not the file's (%s)" % (sc,))
        # the table and the listing are the variant's: its registers are not the file's (the file: descriptionTag
        # EBX, i EDX; the variant keeps descriptionTag live across the first loop), and the listing has its text
        tb, _ = alloc.table(cfg, src, WHAT)

        def regs(t):
            col = {e.rec: e.reg() for e in t["dump"].get("COLOURED") or []}
            return {e.name: col.get(e.rec) for e in t["dump"]["SORTED"] if not e.temp}
        rb, rv = regs(tb) if tb else {}, regs(tv)
        good &= check(tb is not None and rb != rv, "alloc --sub: a variant whose registers differ from the file's shows "
                      "them (file %s; variant %s)" % (rb, rv))
        good &= check([e.name for e in tv["dump"]["SORTED"]] != [e.name for e in tb["dump"]["SORTED"]] or rb != rv,
                      "alloc --sub: the variant's table is not the file's")
        good &= check(tv["fn"].src == vtext.split("\n"), "alloc --sub: the listing's model reads the variant's text")
    else:
        good = False
    # the counting rule, by the compiler: an if's own statement is halved; its else (after an arm that breaks
    # or not), a ?:'s arms and the right of && are counted at the weight around them; the model says the same
    probes = text + PROBES
    for name, var, want in (("probeBreakElse", "m", 12 * 256), ("probePlainElse", "m", 12 * 256),
                            ("probeThenReturn", "m", 3 * 129), ("probeTernAnd", "m", 5 * 256),
                            ("probeCaseSink", "m", 3 * 342)):
        tp, why = alloc.table(cfg, src, name, probes)
        if not check(tp is not None, "the table of %s (%s)" % (name, why or "")):
            good = False
            continue
        counted = {e.name: e.w for e in tp["dump"].get("COUNTED") or []}
        model = {r[0]: r[3] for r in tp["fn"].weights()}
        good &= check(counted.get(var) == want and model.get(var) == want,
                      "%s: %s counted %s, the model %s (want %s)" % (name, var, counted.get(var), model.get(var), want))
    # the type rule: a struct local of 4 bytes, used whole, is address-taken at the sort (0x411ad6): no candidate
    tp, why = alloc.table(cfg, src, "probeStructLocal", probes)
    if check(tp is not None, "the table of probeStructLocal (%s)" % (why or "")):
        sw = [e for e in tp["dump"].get("SORTED") or [] if e.name == "sw"]
        good &= check(sw and sw[0].flags & 0x20 and sw[0].w < 0,
                      "a 4-byte struct local is a memory variable by its type (%s)" % [(e.flags, e.w) for e in sw])
    else:
        good = False
    # a function with no candidates still passes the sort: an empty table, not a missing one
    tp, why = alloc.table(cfg, src, "probeConst", probes)
    good &= check(tp is not None and tp["dump"].get("SORTED") == [], "no candidates: the sort's dump is there and empty (%s)"
                  % (why or tp["dump"].keys()))
    # EBP is a register for the colouring only when no parameter arrives on the stack (0x418d6a: [function+0x28] == 8)
    regs = {}
    for name in ("probeNoStackParam", "probeStackParam"):
        tp, why = alloc.table(cfg, src, name, probes)
        if not check(tp is not None, "the table of %s (%s)" % (name, why or "")):
            good = False
            continue
        regs[name] = {e.reg() for e in tp["dump"].get("COLOURED") or []}
    good &= check("EBP" in regs.get("probeNoStackParam", ()) and "EBP" not in regs.get("probeStackParam", {"EBP"}),
                  "EBP is given only when no parameter arrives on the stack (%s)" % regs)
    good &= section_frame(cfg)
    good &= section_large(cfg)
    good &= section_colouring(cfg)
    good &= section_phantom(cfg)
    good &= section_table(cfg)
    good &= section_armed(cfg)
    good &= section_pad(cfg)
    t, why = alloc.table(cfg, src, WHAT)
    if not check(t is not None, "the table of %s (%s)" % (WHAT, why or "")):
        return 1
    s = t["dump"]["SORTED"]
    col = {e.rec: e for e in t["dump"]["COLOURED"]}
    got = {e.name: col[e.rec].reg() for e in s if not e.temp}
    want = {"i": "EDX", "slot": "EAX", "matchingBitCount": "EBX", "descriptionTag": "EBX"}
    good &= check(all(got.get(k) == v for k, v in want.items()), "a matched function: the table's registers are its code's (%s)" % got)
    live = {v: var.regs for v, var in t["fn"].vars.items()}
    good &= check(all(got[k] in live.get(k, []) for k in want), "the same registers as the listing's ?live comments")
    good &= check(all(s[k].w >= s[k + 1].w for k in range(len(s) - 1)), "the sorted table is descending")
    model = [r[0] for r in t["fn"].weights() if r[0] in want]
    comp = [e.name for e in s if e.name in want]
    good &= check(model == comp, "the live model orders i, slot, matchingBitCount, descriptionTag as the compiler does (%s; compiler %s)" % (model, comp))
    base, dump = alloc.compile_scored(cfg, src, WHAT, t["ordinal"], [], 0)
    good &= check(base is not None and base[0] == "MATCH", "the object compiled under the debugger, unchanged, matches")
    k = next(i for i, e in enumerate(s) if e.name == "descriptionTag")
    order = list(range(len(s)))
    order.remove(k)
    order.insert(0, k)
    sc, dump = alloc.compile_scored(cfg, src, WHAT, t["ordinal"], alloc._perm(order, [e.w for e in s], s), 1)
    p = dump.get("PATCHED") or []
    good &= check(p and p[0].name == "descriptionTag", "a move is seen by the compiler (descriptionTag first)")
    good &= check(sc is not None and sc[0] != "MATCH", "and changes the code (%s)" % (sc,))
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
