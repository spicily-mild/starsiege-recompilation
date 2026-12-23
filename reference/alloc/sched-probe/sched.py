"""bcc32 5.02's Pentium scheduler (0x4259e4 and its helpers), reimplemented over decoded records.

A record is (R, W, F, lat, lat2): R/W the resources read/written (bits 0-7 EAX ECX EDX EBX ESP EBP ESI EDI, 8 flags,
9 and 10 memory, 11 a serial chain, 12 and 13 others), F the decoder's flags (low word: the registers an address
uses; 0x800 an x87 instruction; 0x8000 pairs in U; 0x10000 pairs in V), lat the cycles, lat2 the x87 result latency.
schedule(recs, barrier, dd0) -> (order of indices, cost of the original order, cost of the new, changed, applied)."""

SENT_H = 0


class Sim:
    """0x4251c0 / 0x4258bc: the pairing model's state: last writes, a U instruction waiting for a V partner,
    cycles, cost (cycles a pipe idles, x2), the x87 result's ready time."""
    def __init__(s):
        s.lastW = 0
        s.pending = None
        s.cycles = 0
        s.cost = 0
        s.fpready = 0

    def issue(s, x):
        R, W, F, lat, lat2 = x
        if s.pending is not None:
            u = s.pending
            ul = u[3]
            if (F & 0x10000) and not (u[1] & R & 0x3eef) and not (u[1] & W & 0x38ef):
                if s.lastW & F & 0x10ef:
                    s.cycles += 1
                    s.cost += 2
                if (u[1] >> 8) & 6 and (R >> 8) & 6:
                    s.cycles += lat + ul - 1
                    s.cost += lat + ul - 2
                elif lat < ul:
                    s.cycles += ul
                    s.cost += ul - lat
                else:
                    s.cycles += lat
                    s.cost += lat - ul
                s.pending = None
                s.lastW = (u[1] | W) & 0xffff
                return
            s.cycles += ul
            s.cost += ul
            s.lastW = u[1]
        if s.lastW & F & 0x10ef:
            s.cycles += 1
            s.cost += 2
            s.lastW = 0
        if F & 0x8000:
            s.pending = x
            return
        if F & 0x800:
            d = s.fpready - s.cycles
            if d > 0:
                s.cycles = s.fpready
                s.cost += 2 * d
            s.fpready = s.cycles + lat + lat2
        elif F & 0x10000:
            s.cost += lat
        s.pending = None
        s.lastW = W
        s.cycles += lat


def _idiv(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q


def priority(x, s, h, nsucc):
    """0x42576c: how well x issues now (useful cycles / elapsed, x256, in the top bits), then its height, then its
    successor count; compared unsigned."""
    R, W, F, lat, lat2 = x
    if s.pending is not None:
        u = s.pending
        esi = u[3]
        num = lat + esi
        if (F & 0x10000) and not (u[1] & R & 0x3eef) and not (u[1] & W & 0x38ef):
            ebx = 2 if (s.lastW & F & 0x10ef) else 0
            if (u[1] >> 8) & 6 and (R >> 8) & 6:
                ebx += 2 * (lat + esi - 1)
            elif lat < esi:
                ebx += 2 * esi
            else:
                ebx += 2 * lat
            v = ((_idiv(num << 8, ebx) << 23) + (h << 8) + nsucc) & 0xffffffff
            return v
        ebx = lat + 2 * esi
        di = u[1]
    else:
        num = lat
        ebx = lat
        esi = 0
        di = s.lastW
    if di & F & 0x10ef:
        ebx += 2
    if F & 0x800:
        d = s.fpready - (esi + s.cycles)
        if d > 0:
            ebx += 2 * d
    elif (F & 0x18000) == 0x10000:
        ebx += lat
    return ((_idiv(num << 8, ebx) << 23) + (h << 8) + nsucc) & 0xffffffff


def build(recs, n):
    """0x425298: the dependence graph of recs[0:n], built from the last up; index n is the sentinel (the barrier,
    or the end).  -> (successor lists, predecessor counts, heights)."""
    succ = [[] for _ in range(n + 1)]
    sset = [set() for _ in range(n + 1)]
    preds = [0] * (n + 1)
    h = [0] * (n + 1)
    readers = [[n] for _ in range(11)]
    writers = [[n] for _ in range(11)]
    memw = {9: n, 10: n}
    memr = {9: [n], 10: [n]}
    chain_dd0 = n
    chain11 = n
    dd0 = build.dd0

    for i in range(n - 1, -1, -1):
        R, W, F, lat, lat2 = recs[i]
        acc = [0]

        def edge(j):
            if j in sset[i]:
                return
            sset[i].add(j)
            succ[i].append(j)
            preds[j] += 1
            v = h[j] + (2 if (recs[i][1] & (recs[j][2] if j < len(recs) else STALE.get(j, 0)) & 0x10ef) else 0)
            if v > acc[0]:
                acc[0] = v

        if (R | W) & 0xffff == 0:
            edge(n)
        else:
            for k in range(9):
                m = 1 << k
                if W & m:
                    if not readers[k]:
                        edge(writers[k][0])
                        writers[k].append(i)
                    else:
                        for j in reversed(readers[k]):
                            edge(j)
                        writers[k] = [i]
                        readers[k] = []
                if R & m:
                    c = len(writers[k])
                    if writers[k][c - 1] == i:
                        c -= 1
                    if c > 1:
                        while c > 1:
                            c -= 1
                            edge(writers[k][c])
                    elif c > 0:
                        edge(writers[k][0])
                    readers[k].append(i)
            if dd0:
                if (R | W) & 0x600:
                    edge(chain_dd0)
                    chain_dd0 = i
            else:
                for b in (9, 10):
                    m = 1 << b
                    if W & m:
                        if not memr[b]:
                            edge(memw[b])
                        else:
                            for j in reversed(memr[b]):
                                edge(j)
                            memr[b] = []
                        memw[b] = i
                    if R & m:
                        if memw[b] != i:
                            edge(memw[b])
                        memr[b].append(i)
            if (R | W) & 0x800:
                edge(chain11)
                chain11 = i
        v = acc[0]
        if (F & 0x18000) != 0x18000:
            v += lat
        v += lat + lat2
        h[i] = v
    return succ, preds, h


build.dd0 = 0
# the decoder's record array keeps what earlier windows left in it: the sentinel record n (one past a window
# that ends without a barrier) is read for its address-register mask (F), stale from the last window that long
STALE = {}


def decoded(recs):
    for k, r in enumerate(recs):
        STALE[k] = r[2]


def schedule(recs, barrier, dd0=0, sentF=None):
    """0x4259e4 after decoding: recs are the window's records, the last one the barrier when `barrier`."""
    total = len(recs)
    n = total - 1 if barrier else total
    s1 = Sim()
    for x in recs:
        s1.issue(x)
    order = list(range(total))
    if not (n > 1 and s1.cost > 0):
        return order, s1.cost, None, False, False
    build.dd0 = dd0
    if sentF is not None and not barrier:
        STALE[n] = sentF
    succ, preds, h = build(recs, n)
    preds = list(preds)
    # the ready list (0x42567c): indices with no predecessor, lowest first; newly ready ones go to the front
    ready = [i for i in range(n) if preds[i] == 0]
    s2 = Sim()
    out = []
    changed = False

    def update(x):
        ready.remove(x)
        for j in reversed(succ[x]):
            preds[j] -= 1
            if preds[j] == 0 and j < n:
                ready.insert(0, j)
            elif preds[j] == 0 and j == n:
                ready.insert(0, j)

    for k in range(n - 1):
        best = ready[0]
        bp = priority(recs[best], s2, h[best], len(succ[best]))
        for x in ready[1:]:
            p = priority(recs[x], s2, h[x], len(succ[x]))
            if bp < p:
                best, bp = x, p
        s2.issue(recs[best])
        if best != k:
            changed = True
        out.append(best)
        update(best)
    last = ready[0]
    s2.issue(recs[last])
    if last != n - 1:
        changed = True
    out.append(last)
    if barrier:
        update(last)
        s2.issue(recs[ready[0]])
        out.append(ready[0])
    applied = changed and s2.cost < s1.cost
    return out, s1.cost, s2.cost, changed, applied


def parse_log(path):
    """The windows of an sdump.py log -> [dict(proc, start, end, dd0, recs, barrier, orig, new, changed, order, h)]."""
    out, cur, proc = [], None, 0
    for l in open(path):
        p = l.split()
        if not p:
            continue
        if p[0] == "P":
            proc = int(p[1])
        elif p[0] == "W":
            cur = dict(proc=proc, start=int(p[1], 16), end=int(p[2], 16), dd0=int(p[3].split("=")[1]), recs=[],
                       bytes=[], order=None, h=[])
            out.append(cur)
        elif p[0] == "D" and cur is not None:
            cur["n"] = int(p[1])
            cur["barrier"] = int(p[2])
            if len(p) > 3:
                cur["sentF"] = int(p[3], 16)
        elif p[0] == "I" and cur is not None:
            cur["recs"].append((int(p[2], 16), int(p[3], 16), int(p[4], 16), int(p[5]), int(p[6])))
            ln = int(p[7])
            b = b"".join(int(w, 16).to_bytes(4, "little") for w in p[8:12])
            cur["bytes"].append(b[:ln])
        elif p[0] == "S" and cur is not None:
            cur["orig"], cur["new"], cur["changed"] = int(p[1]), int(p[2]), int(p[3])
            cur["order"] = [int(x) for x in l.split(":")[1].split()]
        elif p[0] == "H" and cur is not None:
            cur["h"].append(int(p[2]))
    return out


if __name__ == "__main__":
    import sys
    ws = parse_log(sys.argv[1])
    ok = bad = skipped = 0
    for w in ws:
        if w["order"] is None or "n" not in w or w["barrier"] < 0:
            decoded(w["recs"])
            skipped += 1
            continue
        recs = w["recs"]
        decoded(recs)
        if len(recs) != len(w["order"]):
            skipped += 1
            continue
        order, c1, c2, ch, ap = schedule(recs, w["barrier"] > 0, w["dd0"])
        if c2 is None:
            # not scheduled: the log's S line holds stale values
            skipped += 1
            continue
        good = order == w["order"] and c1 == w["orig"] and c2 == w["new"] and int(ch) == w["changed"]
        if good:
            ok += 1
        else:
            bad += 1
            if bad <= 5:
                print("MISMATCH proc %d @%x: log order %s cost %d->%d ch %d / model %s cost %d->%s ch %d" % (
                    w["proc"], w["start"], w["order"], w["orig"], w["new"], w["changed"], order, c1, c2, ch))
                print("   recs", [("%04x %04x %05x %d %d" % r) for r in recs])
    print("windows %d: agree %d, differ %d, not scheduled %d" % (len(ws), ok, bad, skipped))
