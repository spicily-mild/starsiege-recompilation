#!/usr/bin/env python3
"""Checks for `ssm similar` (ssm/similar.py): normalisation, ranking and shared runs on a toy index, then
one real query against the cached index (built on first use, about 10 s).

    python3 scripts/test_similar.py"""
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, ROOT)
os.chdir(ROOT)

from ssm import similar  # noqa: E402

FAILS = []


def check(ok, what):
    print("%s  %s" % ("ok  " if ok else "FAIL", what))
    if not ok:
        FAILS.append(what)


def toy():
    n = similar.norm
    check(n("mov eax,DWORD PTR [ebp-0x14]") == "mov eax,DWORD PTR [ebp-S]", "norm: a stack offset is masked")
    check(n("mov eax,DWORD PTR [esp+eax*4+0x8]") == "mov eax,DWORD PTR [esp+eax*4+S]", "norm: an esp-relative one too")
    check(n("call 0x4a1b2c") == "call A" and n("jne 0x401010") == "jne A", "norm: call and jump targets are masked")
    check(n("mov ecx,DWORD PTR ds:0x6db7f5") == "mov ecx,DWORD PTR ds:A", "norm: an absolute operand is masked")
    check(n("push 0x6db7f5") == "push I" and n("push 0x10") == "push 0x10", "norm: an immediate over 0xff is masked, a small one kept")
    check(n("mov eax,DWORD PTR [ebx+0x1c]") == "mov eax,DWORD PTR [ebx+0x1c]", "norm: a field offset off a register is kept")
    # a toy index: f0 shares a long run with the query, f1 a short one, f2 only a common prologue
    pro = ["push ebp", "mov ebp,esp", "push ebx", "push esi", "push edi", "mov ebx,eax"]
    body = ["mov eax,DWORD PTR [ebx+0x%x]" % k for k in range(1, 13)]
    other = ["xor eax,eax", "inc edx", "dec ecx", "test eax,eax", "sete al", "movzx eax,al", "neg eax", "ret"]
    seqs_t = [pro + body + other, pro + body[:7] + other, pro + other, pro + ["nop"] * 3]
    vocab, word = [], {}
    seqs = []
    for st in seqs_t:
        s = []
        for t in st:
            w = similar.norm(t)
            if w not in word:
                word[w] = len(vocab)
                vocab.append(w)
            s.append(word[w])
        seqs.append(s)
    funcs = [(0x1000 * (k + 1), 4 * len(s), "m%d" % k, "f%d" % k) for k, s in enumerate(seqs)]
    addrs = [[f[0] + 4 * i for i in range(len(s))] for f, s in zip(funcs, seqs)]
    ix = similar.Index(funcs, vocab, seqs, addrs)
    q = ix.encode(pro + body + ["int3", "ret"])
    r = similar.rank(ix, q)
    check([f for _, f in r][:2] == [0, 1], "rank: the function with the longest shared code first (%s)" % r)
    check(similar.longest(q, ix.seqs[0])[2] == len(pro) + len(body), "longest: the whole shared run")
    rs = similar.runs(ix, q, 8)
    check(len(rs) == 1 and rs[0][0] == 0 and rs[0][1] == len(pro) + len(body) and rs[0][2] == 0,
          "runs: one maximal run, in the function holding all of it (%s)" % rs)
    check(similar.runs(ix, q, 30) == [], "runs: none at a minimum longer than any")
    # the feature score: a copy with other registers and another statement order shares no run but every feature
    a = [(0, "mov eax,DWORD PTR [ebx+0x1c]"), (2, "call 0x401000"), (4, "cmp eax,0x5"), (6, "jne 0x10"),
         (8, "mov DWORD PTR [ebx+0x20],0x1234"), (9, "push 0x6db7f5"), (10, "call DWORD PTR [edx+0x24]")]
    b = [(0, "push 0x6db7f5"), (1, "mov DWORD PTR [esi+0x20],0x1234"), (2, "mov ecx,DWORD PTR [esi+0x1c]"),
         (4, "call 0x401000"), (5, "cmp ecx,0x5"), (6, "jne 0x20"), (8, "call DWORD PTR [eax+0x24]")]
    fa, fb = similar.features(a, {0x401000: "@f$qv"}), similar.features(b, {0x401000: "@f$qv"})
    check(fa == fb, "features: register-blind and order-blind (%s)" % sorted(set(fa) ^ set(fb)))
    check(fa["call @f$qv"] == 1 and fa["vcall +0x24"] == 1 and fa["field +0x1c"] == 1 and fa["imm 0x1234"] == 1
          and fa["imm 0x6db7f5"] == 1, "features: callee by name, virtual slot, field offset, constants")
    funcs2 = [(0x1000, 32, "m0", "f0"), (0x2000, 32, "m1", "f1"), (0x3000, 8, "m2", "f2")]
    ix2 = similar.Index(funcs2, [], [[], [], []], [[], [], []],
                        [dict(fb), dict(similar.features([(0, "xor eax,eax"), (2, "ret")])), {"ins nop": 1}])
    r2 = similar.rank_features(ix2, fa, common=1.0)
    check(r2 and r2[0][1] == 0 and r2[0][0] > 0.9, "rank_features: the reordered, re-registered copy first (%s)" % r2)


def real():
    t = time.time()
    r = subprocess.run([os.path.join(ROOT, "bin", "ssm"), "similar", "src/game/code/ssHudDlgChat.cpp", "0x0052a8a0"],
                       capture_output=True, text=True)
    out = r.stdout
    check(r.returncode == 0, "real: ssm similar runs (%.1fs)" % (time.time() - t))
    check("SimGui::GuiChatController::onKeyDown" in out, "real: HudDlgChat::onKeyDown finds its twin, GuiChatController::onKeyDown")
    check("ssGuiChatController.cpp L" in out, "real: with the twin's source lines")
    check("runs shared with matched code" in out, "real: the shared runs are listed")
    t = time.time()
    subprocess.run([os.path.join(ROOT, "bin", "ssm"), "similar", "src/game/code/ssHudDlgChat.cpp", "0x0052a8a0"],
                   capture_output=True, text=True)
    check(time.time() - t < 5, "real: a query against the cached index takes seconds (%.1fs)" % (time.time() - t))


if __name__ == "__main__":
    toy()
    if "--toy" not in sys.argv:
        real()
    print("%d failures" % len(FAILS))
    sys.exit(1 if FAILS else 0)
