"""search.py: which pre-scheduling orders of a window schedule to a target order.

emitted(w, target) -> the pre-orders (as index lists into the window's emitted order) whose schedule (the model's,
applied only when it is cheaper, as bcc32 does) gives the target's instruction texts; tried: every move of one
instruction to another place, then every pair of such moves."""
import re
import sched as S


def norm(t):
    m = re.match(r"^\s*(call|j[a-z]+)\s+(0x[0-9a-f]+|<.*>|l[0-9a-f]+|[0-9a-f]+)\s*$", t.lower())
    if m:
        return m.group(1)
    t = t.lower().replace("dword ptr ", "").replace("byte ptr ", "").replace("word ptr ", "").replace("ds:", "")
    t = re.sub(r"<[^>]*>", "N", t)
    t = re.sub(r"0x[0-9a-f]+", "N", t)
    t = re.sub(r"\b\d+\b", "N", t)
    return re.sub(r"\s+", " ", t.strip())


def final(w, pre):
    recs = [w["recs"][i] for i in pre]
    barrier = w["barrier"] > 0
    if barrier and pre[-1] != len(w["recs"]) - 1:
        return None                              # the barrier stays last
    order, c1, c2, ch, ap = S.schedule(recs, barrier, w["dd0"], w.get("sentF"))
    seq = [pre[i] for i in order] if ap else list(pre)
    return seq, (c1, c2, ap)


def moves(n, fixed_last):
    lim = n - 1 if fixed_last else n
    base = list(range(n))
    for i in range(lim):
        for j in range(lim):
            if i == j:
                continue
            p = base[:]
            x = p.pop(i)
            p.insert(j, x)
            yield p


def emitted(w, target, depth=2):
    tn = [norm(t) for t in target]
    n = len(w["recs"])
    fixed = w["barrier"] > 0
    hits = []
    seen = set()
    first = list(moves(n, fixed))
    # the target itself as the emitted order (the scheduler then keeps it, or not)
    tgt, used = [], set()
    for t in tn:
        for i in range(n):
            if i not in used and norm(w["text"][i]) == t:
                tgt.append(i)
                used.add(i)
                break
    cands = ([tgt] if len(tgt) == n else []) + [list(range(n))] + first
    if depth >= 2:
        for p in first:
            for q in moves(n, fixed):
                cands.append([p[k] for k in q])
    for pre in cands:
        key = tuple(pre)
        if key in seen:
            continue
        seen.add(key)
        r = final(w, pre)
        if r is None:
            continue
        seq, info = r
        if [norm(w["text"][i]) for i in seq] == tn:
            hits.append((pre, seq, info))
    return hits


def show(w, hits, limit=6):
    for pre, seq, info in sorted(hits, key=lambda h: sum(abs(a - b) for a, b in enumerate(h[0])))[:limit]:
        moved = [(w["text"][x], i) for i, x in enumerate(pre) if x != i]
        print("  pre-order %s  cost %s -> %s applied %s" % (pre, info[0], info[1], info[2]))
        for i, x in enumerate(pre):
            print("     %2d %s%s" % (i, w["text"][x], "   <-" if x != i else ""))
