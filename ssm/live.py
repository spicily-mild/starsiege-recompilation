"""`ssm live FILE NAME`: what the compiler kept in which register, statement by statement.

bcc32 -S writes assembly in which a comment at the start of each statement names every register's
occupant at that point, optimizer temporaries included (`?live1@480: ; EDX = i, ECX = e, EBX = @temp7`).
That is the allocation itself, not an inference from the code: read it before running a grid over a
function whose registers differ from the original's (lessons/registers.md, "The allocator").

What the listing carries besides (the project's flags include -v, so the TD32 symbol records of each
function follow it in a $$BSYMS segment, the names in $$BNAMES):
  - one record per named parameter and local of the function itself (an inlined body's parameters and
    locals get none): S_REGISTER (a register variable) or S_BPREL32 (a stack home, at a frame offset:
    from EBP where the function sets up EBP, else from ESP after the prologue), with its type, inside
    S_BLOCK32 records for the blocks that scope it;
  - after each, S_OPTVAR32: the ranges, between two `?liveK@N` labels, during which it sits in which
    register.  A parameter's first range starts at `?liveK@0` with length 0 in its arrival register.
  - in $$BTYPES the types, enough to tell an array or an object (never a register candidate), and
    the class `this` points to, whose members (its bases' too) give `this`'s implicit uses;
  - nothing for the `@tempN`: they exist only in the `?live` comments, and the comments list a
    statement's live-in registers only, so a temporary born and dead inside one statement (an
    inline's argument copy, `1 << i` computed once for two uses in one condition) is never named.
    `inside:` lines name the callee-saved registers such a statement writes without a named occupant.

With --against, the object's instructions (the listing's, one for one, once the data both lay down
in the code is left out) are set beside the original's (`Beside`): per statement, the original's
register for each occupant; a register of the original that holds what ours keeps in a stack slot,
and the reverse; temporaries the original has in another register (`inside:`, scratch registers
too, only where the pairing differs); the same instructions in another order (`order:`).

Variants are compiled from a copy laid out like the file (`ssm try`'s copies), the file untouched.
"""
import os
import re
import shutil
import subprocess
from collections import Counter, OrderedDict

from . import bcc, omf, trial

PREFIX = 30
SIZE = {"db": 1, "dw": 2, "dd": 4, "df": 6}
# CodeView register numbers, as the TD32 records give them
REGNO = {1: "AL", 2: "CL", 3: "DL", 4: "BL", 5: "AH", 6: "CH", 7: "DH", 8: "BH", 9: "AX", 10: "CX", 11: "DX",
         12: "BX", 13: "SP", 14: "BP", 15: "SI", 16: "DI", 17: "EAX", 18: "ECX", 19: "EDX", 20: "EBX", 21: "ESP",
         22: "EBP", 23: "ESI", 24: "EDI"}
FAMILY = {}
for _f, _names in {"EAX": "eax ax al ah", "ECX": "ecx cx cl ch", "EDX": "edx dx dl dh", "EBX": "ebx bx bl bh",
                   "ESI": "esi si", "EDI": "edi di", "EBP": "ebp bp", "ESP": "esp sp"}.items():
    for _n in _names.split():
        FAMILY[_n] = _f
_REG = re.compile(r"\b(%s)\b" % "|".join(sorted(FAMILY, key=len, reverse=True)), re.I)
SAVED = ("EBX", "ESI", "EDI", "EBP")
HEAD = "weights by bcc32's counting rule (reference/BCC32-ALLOCATOR.md) over the text: inline expansions and temporaries not counted"
HEAD2 = ("the order of these rows is the model's prediction, not the compiler's: `got` is what the compiler did, "
         "and where the two disagree the model is wrong for this function (the listing below is the allocation)")


# ---------------------------------------------------------------------------------------------
# compiling

def listing(cfg, source, text=None, options=None):
    """Compile `source` (or, with `text`, a copy of it holding that text, laid out as `ssm try` lays
    out its variants) to assembly in scratch; returns (listing or None, compiler log).  `options`: more
    compiler options (`-O-S`: the scheduler off, the code generator's own order)."""
    source = os.path.abspath(source)
    root = os.path.join(cfg.work, "live" if not bcc.lane(cfg) else "live-%d" % bcc.lane())
    shutil.rmtree(root, ignore_errors=True)
    out = os.path.join(root, "asm")
    os.makedirs(out)
    prefix = bcc.prefix_up(cfg, bcc.lane_prefix(PREFIX))
    at = None
    if text is not None:
        _, at, _ = trial.layout(cfg, source, text, os.path.join(root, "copy"), lambda c, s: "copy")
    # a file listed under `after` is compiled after its predecessors, as its object is (bcc.command)
    cwd, args, files = bcc.command(cfg, source, "-S", out, bcc.PLAIN + list(options) if options else None, at)
    r = subprocess.run(["wine", "C:\\BC5\\BIN\\bcc32.exe"] + args, cwd=cwd, env=bcc._env(prefix),
                       stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace")
    log = "\n".join(l for l in (r.stdout + r.stderr).splitlines() if l.startswith(("Error", "Fatal")))
    p = bcc._find(out, files[-1][1] + ".asm")
    if p:
        with open(p, errors="replace") as f:
            return f.read(), log
    return None, log or (r.stdout + r.stderr)[-1500:]


# ---------------------------------------------------------------------------------------------
# reading the listing

class Seg:
    """One statement as the listing gives it: the source text before its `?debug L`, the line, the
    `?live` comment (None: the listing repeats none here, so the occupants are the previous ones),
    the instructions."""
    __slots__ = ("line", "text", "label", "regs", "code", "said", "data")

    def __init__(self, line, text):
        self.line, self.text, self.label, self.regs, self.code, self.said = line, text, None, None, [], False
        self.data = []            # (instructions before it in this statement, bytes): data laid down in the code


class Var:
    __slots__ = ("name", "param", "slot", "regs", "arrive", "order", "inline", "type")

    def __init__(self, name, order):
        self.name, self.order = name, order
        self.param = False
        self.slot = None          # frame offset of its stack home
        self.regs = []            # registers it was given, in order of first appearance
        self.arrive = None        # arrival register (a parameter's range of length 0 at ?live1@0)
        self.inline = False
        self.type = None          # TD32 type index


def segment_bytes(asm, seg):
    """The bytes of a data segment the listing writes as numeric/quoted `db` (and `dw`/`dd`) lines."""
    data, inn = bytearray(), False
    for l in asm.split("\n"):
        if l.startswith(seg + "\tsegment"):
            inn = True
        elif l.startswith(seg + "\tends"):
            inn = False
        elif inn:
            m = re.match(r"\s*(db|dw|dd)\s+(.*)$", l)
            if m:
                size = SIZE[m.group(1)]
                for num, s in re.findall(r"(-?\d+)|'((?:[^']|'')*)'", m.group(2)):
                    if num:
                        data += (int(num) & ((1 << 8 * size) - 1)).to_bytes(size, "little")
                    else:
                        data += s.replace("''", "'").encode("latin-1", "replace")
    return bytes(data)


def aggregate(types, ti):
    """'array' or 'object' when type index ti is one (never a register candidate), else None."""
    for _ in range(8):
        if ti is None or ti < 0x1000:
            return None
        p = types.at.get(ti)
        if p is None:
            return None
        leaf = int.from_bytes(types.data[p:p + 2], "little")
        if leaf == 0x01:                                         # LF_MODIFIER: the modified type
            ti = int.from_bytes(types.data[p + 4:p + 8], "little")
            continue
        return {0x03: "array", 0x04: "object", 0x05: "object", 0x06: "object"}.get(leaf)
    return None


# TD32 field-list members (Borland's leaf numbers, as this compiler writes them): the fixed bytes
# after the leaf, how many numeric fields follow them, and where in the fixed bytes the name index is.
_FIELD = {0x0400: (6, 1, None),          # base class: type, attr, offset
          0x0401: (10, 2, None),         # virtual base classes: type, vbptr type, attr, two numerics
          0x0402: (10, 2, None),
          0x0403: (2, 1, 0),             # enumerator: attr, value, name, browser
          0x0404: (12, 0, 4),            # friend function: type, name, browser
          0x0405: (4, 0, None),          # index: the list continues in another record (type)
          0x0406: (14, 1, 6),            # data member: type, attr, name, browser, offset
          0x0407: (14, 0, 6),            # static member: type, attr, name, browser
          0x0408: (10, 0, 6),            # methods: count, method list, name
          0x0409: (12, 0, 4),            # nested type: type, name, browser
          0x040a: (4, 1, None),          # virtual function table pointer: type, offset
          0x040b: (4, 0, None)}          # friend class


def members(types, names, ti):
    """The names of the members (data and methods, a base class's included) of the class that type
    index ti is, points to or refers to -> set, or None when the records cannot be read."""
    rd = lambda p, n: int.from_bytes(types.data[p:p + n], "little")
    defs = {}                                          # a class by name -> its index with a field list (not a forward reference)

    def defined(ci):
        p = types.at.get(ci)
        if p is None or rd(p, 2) not in (0x04, 0x05) or rd(p + 4, 4):
            return ci
        name = rd(p + 22, 4)
        if not defs:
            for k, q in types.at.items():
                if rd(q, 2) in (0x04, 0x05) and rd(q + 4, 4):
                    defs.setdefault(rd(q + 22, 4), k)
        return defs.get(name, ci)

    def numeric(q):
        v = rd(q, 2)
        return q + 2 + ({0x8000: 1, 0x8001: 2, 0x8002: 2, 0x8003: 4, 0x8004: 4}.get(v, 0) if v >= 0x8000 else 0)

    out, seen = set(), set()

    def name(k):
        if 0 < k <= len(names):
            out.add(names[k - 1])

    def read_list(fi, depth):
        """One LF_FIELDLIST record: the names in it; base classes and continued lists followed."""
        fl = types.at.get(fi)
        if fl is None or rd(fl, 2) != 0x0204 or depth > 64:
            return False
        if fi in seen:
            return True
        seen.add(fi)
        q, end = fl + 2, fl + rd(fl - 2, 2)
        while q + 2 <= end:
            b = types.data[q]
            if b >= 0xf0:                               # padding: the low nibble is how far to skip
                q += max(b & 0x0f, 1)
                continue
            sub = rd(q, 2)
            if sub not in _FIELD:
                return False
            fixed, nums, at = _FIELD[sub]
            if at is not None and sub != 0x0403:
                name(rd(q + 2 + at, 4))
            if sub == 0x0400:
                walk(rd(q + 2, 4), depth + 1)
            elif sub == 0x0405:
                read_list(rd(q + 2, 4), depth + 1)
            q += 2 + fixed
            for _ in range(nums):
                q = numeric(q)
            if sub == 0x0403:                           # an enumerator's name follows its value
                name(rd(q, 4))
                q += 8
        return True

    def walk(ci, depth):
        p = types.at.get(defined(ci))
        if p is None or depth > 64:
            return False
        leaf = rd(p, 2)
        if leaf in (0x01, 0x02):                        # modifier, pointer (a reference too): what it is of
            return walk(rd(p + 4, 4), depth + 1)
        return leaf in (0x04, 0x05) and read_list(rd(p + 4, 4), depth + 1)

    if ti is None or not walk(ti, 0):
        return None
    return out


def names_of(asm):
    """$$BNAMES: the name table the symbol records index (1-based).  Its bytes are length-prefixed
    names written as `db` lines; a long name runs on over further lines."""
    data = segment_bytes(asm, "$$BNAMES")
    out, k = [], 0
    while k < len(data):
        n = data[k]
        out.append(data[k + 1:k + 1 + n].decode("latin-1"))
        k += 1 + n
    return out


def procs(asm):
    """[(assembly name, body lines, symbol lines)]: each proc's lines to its endp, and the $$BSYMS
    lines that follow it (its debug records) up to the next proc."""
    out, cur, part = [], None, None
    for l in asm.split("\n"):
        m = re.match(r"^(\S+)\s+(proc|endp)\b", l)
        if m and m.group(2) == "proc":
            cur = (m.group(1), [], [])
            out.append(cur)
            part = 1
            continue
        if m and cur is not None:
            part = 2
            continue
        if cur is not None:
            cur[part].append(l)
    return out


def records(lines):
    """The TD32 records in a proc's $$BSYMS lines -> [(type, [field values])].  A field is an int,
    ("at", N) for `?live1@N-@proc`, ("len", A, B) for `?live1@B-?live1@A`, or the text."""
    items, equ, inn = [], {}, False
    for l in lines:
        if l.startswith("$$BSYMS\tsegment"):
            inn = True
        elif l.startswith("$$BSYMS\tends"):
            inn = False
        elif inn:
            m = re.match(r"^(\?patch\d+)\s+equ\s+(.*)$", l)
            if m:
                equ[m.group(1)] = m.group(2).strip()
                continue
            m = re.match(r"^\s+(db|dw|dd|df)\s+(.*)$", l)
            if m:
                items.append((SIZE[m.group(1)], m.group(2).strip()))

    def val(v):
        v = equ.get(v, v)
        if re.match(r"-?\d+$", v):
            return int(v)
        m = re.match(r"\?live\d+@(\d+)-\?live\d+@(\d+)$", v)
        if m:
            return ("len", int(m.group(2)), int(m.group(1)))
        m = re.match(r"\?live\d+@(\d+)-@", v)
        return ("at", int(m.group(1))) if m else v

    out, k = [], 0
    while k + 1 < len(items):
        n, t = val(items[k][1]), val(items[k + 1][1])
        k += 2
        if not isinstance(n, int) or not isinstance(t, int):
            break
        got, fields = 2, []
        while got < n and k < len(items):
            fields.append(val(items[k][1]))
            got += items[k][0]
            k += 1
        out.append((t, fields))
    return out


def variables(lines, names):
    """The named parameters and locals of one proc from its records: {name: Var}.  Same-named ones
    (an `i` in each of two loops) are merged."""
    out = OrderedDict()
    last = None

    def dword(lo, hi):
        return (lo if isinstance(lo, int) else 0) + ((hi if isinstance(hi, int) else 0) << 16)

    # the fields are the listing's dw items: a dword is two of them, low word first
    for t, f in records(lines):
        if t == 0x0002 and len(f) >= 5:                         # S_REGISTER: type, reg, name, browser
            name = _nm(names, dword(f[3], f[4]))
            last = out.setdefault(name, Var(name, len(out)))
            last.type = dword(f[0], f[1])
            r = REGNO.get(f[2])
            if r and r not in last.regs:
                last.regs.append(r)
        elif t == 0x0200 and len(f) >= 6:                       # S_BPREL32: offset, type, name, browser
            name = _nm(names, dword(f[4], f[5]))
            last = out.setdefault(name, Var(name, len(out)))
            last.type = dword(f[2], f[3])
            if last.slot is None:
                off = dword(f[0], f[1])
                last.slot = off - (1 << 32) if off >= 1 << 31 else off
        elif t == 0x0211 and last is not None and f:            # S_OPTVAR32: count, then (start, length, reg)
            for j in range(1, 1 + 3 * f[0], 3):
                start, ln, reg = f[j:j + 3]
                r = REGNO.get(reg, "reg%s" % reg)
                if start == ("at", 0) and isinstance(ln, tuple) and ln[1] == ln[2]:
                    last.arrive = r
                    last.param = True
                elif r not in last.regs:
                    last.regs.append(r)
        elif t not in (0x0002, 0x0200, 0x0211):
            last = None
    return out


def _nm(names, k):
    return names[k - 1] if isinstance(k, int) and 0 < k <= len(names) else "?%s" % k


def segments(body):
    """A proc's body lines -> [Seg], one per `?debug L` (and one more where a `?live` comment
    follows code within a statement)."""
    out, text, cur = [], [], None
    for l in body:
        t = l.strip()
        if l.startswith("   ;"):
            text.append(l[4:].lstrip("\t"))
            continue
        m = re.match(r"\?debug\s+L\s+(\d+)", t)
        if m:
            if m.group(1) == "0":
                continue
            cur = Seg(int(m.group(1)), text)
            out.append(cur)
            text = []
            continue
        m = re.match(r"\?live\d+@(\d+):\s*(;.*)?$", t)
        if m:
            if m.group(2) is None:
                continue                                       # the bare one at the proc's head
            if cur is None or cur.code:
                cur = Seg(cur.line if cur else 0, [])
                out.append(cur)
            cur.label = t.split(":", 1)[0]
            cur.regs = OrderedDict()
            for part in m.group(2)[1:].split(","):
                if "=" in part:
                    r, v = (x.strip() for x in part.split("=", 1))
                    cur.regs[r] = v
            continue
        if not t or t.startswith(("?debug", ";", "align")) or re.match(r"^@\d+:$", t):
            continue
        if cur is None:
            cur = Seg(0, text)
            out.append(cur)
            text = []
        m = re.match(r"(db|dw|dd|df)\s+(.*)$", t)
        if m:                                  # data in the code: a switch's table, the constants after the last ret
            cur.data.append((len(cur.code), _data_size(m.group(1), m.group(2))))
            continue
        cur.code.append(re.sub(r"\s+", " ", t))
    return out


def _data_size(kind, items):
    """Bytes a `db`/`dw`/`dd`/`df` line lays down: per item its size, a quoted string its length."""
    n = 0
    for part in re.findall(r"'(?:[^']|'')*'|[^,]+", items):
        part = part.strip()
        if part.startswith("'"):
            n += len(part[1:-1].replace("''", "'"))
        elif part:
            m = re.match(r"(\d+)\s+dup\b", part)
            n += SIZE[kind] * (int(m.group(1)) if m else 1)
    return n


# ---------------------------------------------------------------------------------------------
# the source text: mentions, loop levels

_TOK = re.compile(r"[A-Za-z_]\w*|\d[\w.]*|->|::|<<=|>>=|<<|>>|&&|\|\||==|!=|<=|>=|\+=|-=|\+\+|--|[{}()\[\];:,.?]|\S")


def tokens(lines):
    text = re.sub(r"/\*.*?\*/", " ", "\n".join(trial._plain(l) for l in lines), flags=re.S)
    return [m.group(0) for m in _TOK.finditer(text)]


TAIL_IF = False                 # an if ending the function at full weight: seen in one function (StaticShape::buildRenderImageAndShadow), no change over 20; off
UNIT = 256                      # one use at function level (reference/BCC32-ALLOCATOR.md, "Counting")
WCAP = 0x1000000                # the block weight's cap: eight loop levels


# Which arms bcc32 halves, measured under the debugger (reference/BCC32-ALLOCATOR.md, "Counting"): only an
# `if`'s own statement.  Its `else` (an `else if` chain's included, whether or not the `if`'s statement ends in
# break/return/continue), both arms of a `?:` and the right operands of && and || count at the weight around
# them.  A `switch` divides: each arm (a run of labels and the statements after it) weighs `w / k + 1`, k the
# number of arms with one more when there is no `default` (the values that skip the switch).  The flags give the
# earlier model back (all three True), for measuring.
ELSE_HALVED = False
EXPR_ARMS_HALVED = False
SWITCH_AT_W = False
# A plain `if` (no `else`) whose statement holds an if/else or a `switch` (at any depth, not inside a loop of the
# statement) is counted at the weight around it, not halved, unless the statement ends in `break;` or `continue;`
# (measured: reference/BCC32-ALLOCATOR.md, "Weights in large `switch` arms and `if` chains").  False: halved, as
# before 2026-12-02.
IF_NESTED_FULL = True
# The fold (measured 2026-12-03, reference/BCC32-ALLOCATOR.md "Which ifs are halved: the fold"): bcc32 lowers every
# `if` to a conditional jump and labels, and the pass at 0x407854 folds `if( c ) goto L; S..; L:` back into an if
# node (the only thing the counting walk halves, 0x40eb44) when L is in the same statement list with no other label
# between.  So a plain if is halved only when its statement leaves no label (an if/else or a switch not directly
# followed by a jump, a loop holding its own `break`, a do loop, an if that did not fold), an if/else's then-arm
# likewise (it is followed by the jump to the end), and `if( c ) continue;` at the top of a `for` or `do` body (blocks
# flattened) halves every statement after it to the body's end when those leave no label.  `fold_analysis` decides
# it; True replaces IF_NESTED_FULL's approximation (which it reproduces where that was measured).
FOLD = True
# Ties in priority keep the table's creation order: values assigned in a loop first (the loop pass), then the
# record list (declaration order).  False: the first mentioned first (before 2026-12-02).
TIE_CREATION = True
# A declaration with no initialiser (`Int32 team;`) defines nothing and counts nothing (2026-12-03, HudMtrRadar::onRender's
# teamColor: 2.34 in the table, 3.34 with the declaration counted).  False: counted as a use (before).
BARE_DECL_FREE = True
# bcc32 -S cuts long source lines in the listing; the model reads each cut line as the source's (HudMtrRadar::onRender:
# `getString( manager, .. ? IDSTR_RADAR_ACTI` left a parenthesis open, folded `if( target ) {..}` and swallowed the
# switch arms' division).  False: the listing's text as it is.
UNTRUNCATE = True
# A `do` body is lowered to labels and jumps in the enclosing list and is not multiplied by 4 (jump2.cpp jB1: x at 256
# in a do body at function level).  False: x4 like a for or while body (before 2026-12-03).
DO_FLAT = True


def case_arm(w, arms, default):
    """The block weight in an arm of a switch with `arms` label groups, `default` whether one is default."""
    return w if SWITCH_AT_W else w // (arms + (0 if default else 1)) + 1


def arm(w):
    """The block weight in the statement an `if` controls: `w/2 + 1`."""
    return w // 2 + 1


def else_arm(w):
    """The block weight in an `if`'s `else` arm: the if's own."""
    return arm(w) if ELSE_HALVED else w


def expr_arm(w):
    """The block weight in a `?:`'s arms and the right operand of && and ||: the expression's own."""
    return arm(w) if EXPR_ARMS_HALVED else w


def loop_levels(toks):
    """(signature tokens' end, [loop level per token]) of a function definition's tokens: the
    level is the number of enclosing for/while/do bodies; a `for`'s initialiser is outside its
    loop, its condition and increment inside, as are a `while`'s and a `do`'s condition."""
    body, level, _ = block_weights(toks)
    return body, level


def _expr(toks, i, j, w, weight):
    """Block weights for the expression toks[i:j] at weight w: the arms of a `?:` and the right
    operands of && and || weigh `expr_arm(w)`: the expression's own weight, as bcc32 counts them."""
    n = len(toks)
    d, q, ors, ands, commas = 0, None, [], [], []
    for k in range(i, j):
        t = toks[k]
        if t in ("(", "[", "{"):
            d += 1
        elif t in (")", "]", "}"):
            d -= 1
        elif d == 0:
            if t == ",":
                commas.append(k)
            elif t == "?" and q is None:
                q = k
            elif t == "||":
                ors.append(k)
            elif t == "&&":
                ands.append(k)
    if commas:
        a = i
        for c in commas + [j]:
            _expr(toks, a, c, w, weight)
            if c < n:
                weight[c] = w
            a = c + 1
        return
    if q is not None:
        # the `:` that closes this `?` (nested ?: counted)
        d, depth, colon = 0, 0, None
        for k in range(q + 1, j):
            t = toks[k]
            if t in ("(", "[", "{"):
                d += 1
            elif t in (")", "]", "}"):
                d -= 1
            elif d == 0 and t == "?":
                depth += 1
            elif d == 0 and t == ":":
                if depth == 0:
                    colon = k
                    break
                depth -= 1
        if colon is not None:
            _expr(toks, i, q, w, weight)
            weight[q] = weight[colon] = w
            _expr(toks, q + 1, colon, expr_arm(w), weight)
            _expr(toks, colon + 1, j, expr_arm(w), weight)
            return
    for ops in (ors, ands):
        if ops:
            a = i
            for x, c in enumerate(ops + [j]):
                _expr(toks, a, c, w if x == 0 else expr_arm(w), weight)
                if c < j:
                    weight[c] = w
                a = c + 1
            return
    k = i
    while k < j:
        weight[k] = w
        if toks[k] in ("(", "["):
            dd, e = 0, j
            for m in range(k, j):
                if toks[m] in ("(", "["):
                    dd += 1
                elif toks[m] in (")", "]"):
                    dd -= 1
                    if dd == 0:
                        e = m
                        break
            _expr(toks, k + 1, e, w, weight)
            if e < j:
                weight[e] = w
            k = e + 1
            continue
        k += 1


def fold_analysis(toks, body):
    """bcc32's fold of lowered ifs (0x407854, iterated to a fixpoint; FOLD above) on a function's tokens, `body` the
    index of its opening brace -> (nofold, contfold, foldblocks): the `if` tokens whose own statement is NOT halved
    (it leaves a label: the fold fails), the `if( c ) continue;` tokens after which the rest of the loop body is halved,
    and the plain blocks between such an if and its loop body (their rest is halved too: blocks are flattened).

    The lowering: `if( c ) S` is `if( !c ) goto Le; S; Le:`, `if( c ) A else B` is `if( !c ) goto L1; A; goto L2; L1: B;
    L2:`; `continue` in a for or do body jumps to a label that ends the body's list, in a while body to one outside it;
    `break` to a label after the loop or switch in the enclosing list (kept when a break uses it); a do loop is labels
    and jumps in the enclosing list.  A jump to a label followed (labels skipped) by a jump is retargeted (0x4077f4) and
    a label nobody jumps to is dropped (0x407a12): an if/else's or a switch's end label goes when a `break;` or
    `continue;` follows it.  A fold needs the target label in the same list with no other label between (0x407838).
    The statements are lowered so and the pass is run as the compiler runs it (each list front to back, again while that
    list changed; an if whose fold fails is threaded at once and can then fold only to its new target), not a rule over
    the source: reference/alloc/probes-2026-12-02/jump5.cpp, jump6.cpp show the order deciding."""
    n = len(toks)
    nofold, contfold, foldblocks = set(), set(), set()

    def close(i):
        d = 0
        for j in range(i, n):
            if toks[i] != "{" and toks[j] in ("{", "}") and d > 0:
                return j - 1        # a header cut short (the listing truncates long lines): it ends before the brace
            if toks[j] in ("(", "[", "{"):
                d += 1
            elif toks[j] in (")", "]", "}"):
                d -= 1
                if d == 0:
                    return j
        return n - 1

    def skip(i):
        """The end (exclusive) of the statement at i."""
        if i >= n:
            return n
        t = toks[i]
        if t == "{":
            return close(i) + 1
        if t in ("for", "while", "switch") and i + 1 < n and toks[i + 1] == "(":
            return skip(close(i + 1) + 1)
        if t == "do":
            j = skip(i + 1)
            if j < n and toks[j] == "while" and j + 1 < n and toks[j + 1] == "(":
                j = close(j + 1) + 1
            return j + 1 if j < n and toks[j] == ";" else j
        if t == "if" and i + 1 < n and toks[i + 1] == "(":
            j = skip(close(i + 1) + 1)
            return skip(j + 1) if j < n and toks[j] == "else" else j
        if t in ("case", "default"):
            j = i
            while j < n and toks[j] != ":":
                j += 1
            return j + 1
        d, j = 0, i
        while j < n:
            x = toks[j]
            if x in ("(", "[", "{"):
                d += 1
            elif x in (")", "]", "}"):
                if d == 0:
                    return j
                d -= 1
            elif x == ";" and d == 0:
                return j + 1
            j += 1
        return n

    # ---- the lowering: statement lists of nodes; an if is an if node whose body is one goto to its end label
    class Lab:
        __slots__ = ("cnt", "home", "node", "sticky", "cont")

        def __init__(self, cont=False):
            self.cnt, self.home, self.node, self.sticky, self.cont = 0, None, None, False, cont

    class Nd:
        __slots__ = ("kind", "lab", "body", "src", "folds", "flab", "jump", "path")

        def __init__(self, kind, lab=None, body=None):
            self.kind, self.lab, self.body = kind, lab, body
            self.src, self.folds, self.flab, self.jump, self.path = None, 0, None, False, ()

    def put(lst, lab):
        lab.home = lst
        lab.node = Nd("label", lab)
        lst.append(lab.node)

    def goto(lst, lab):
        lab.cnt += 1
        lst.append(Nd("goto", lab))

    ifs = []

    def gen(s, e, out, brk, cont, path):
        if s >= e:
            return
        t = toks[s]
        if t == "{":
            k, end = s + 1, min(close(s), e)
            while k < end:
                j = skip(k)
                gen(k, j, out, brk, cont, path + (s,))
                k = max(j, k + 1)
            return
        if t in ("break", "continue"):
            lab = brk if t == "break" else cont
            if lab is not None:
                goto(out, lab)
            return
        if t == "if" and s + 1 < n and toks[s + 1] == "(":
            c = close(s + 1)
            te = skip(c + 1)
            le = Lab()
            nd = Nd("if", body=[])
            goto(nd.body, le)
            nd.src, nd.path = s, path
            out.append(nd)
            ifs.append(nd)
            k0 = len(out)
            gen(c + 1, te, out, brk, cont, path)
            then = out[k0:]
            nd.jump = len(then) == 1 and then[0].kind == "goto" and then[0].lab.cont
            if te < e and toks[te] == "else":
                l2 = Lab()
                goto(out, l2)
                put(out, le)
                gen(te + 1, e, out, brk, cont, path)
                put(out, l2)
            else:
                put(out, le)
            return
        if t in ("for", "while") and s + 1 < n and toks[s + 1] == "(":
            c = close(s + 1)
            lb, lc, lst = Lab(), Lab(cont=t == "for"), []
            gen(c + 1, e, lst, lb, lc, ())
            if t == "for":
                put(lst, lc)                        # continue's label ends a for body's list
            out.append(Nd("loop", body=lst))
            if lb.cnt:
                put(out, lb)
            return
        if t == "do":
            # a do loop is labels and jumps in the enclosing list (and its body is not counted x4: jump2.cpp jB1)
            top, lb, lc = Lab(), Lab(), Lab(cont=True)
            top.cnt = 1
            put(out, top)
            j = skip(s + 1)
            gen(s + 1, j, out, lb, lc, ())
            put(out, lc)
            out.append(Nd("stmt"))
            if lb.cnt:
                put(out, lb)
            return
        if t == "switch" and s + 1 < n and toks[s + 1] == "(":
            b = close(s + 1) + 1
            lb, lst = Lab(), []
            if b < n and toks[b] == "{":
                k, end = b + 1, min(close(b), e)
                while k < end:
                    j = skip(k)
                    if toks[k] in ("case", "default"):
                        lab = Lab()
                        lab.sticky = True
                        put(lst, lab)
                    else:
                        gen(k, j, lst, lb, cont, ())
                    k = max(j, k + 1)
            out.append(Nd("switch", body=lst))
            if lb.cnt:
                put(out, lb)
            return
        out.append(Nd("stmt"))

    # ---- the pass (0x407854): fold first (0x407838), thread when the fold fails (0x4077f4), drop unused labels
    def follow(lab, seen):
        lst = lab.home
        if lst is None or lab in seen or lab.node not in lst:
            return lab
        j = lst.index(lab.node) + 1
        while j < len(lst) and lst[j].kind == "label":
            j += 1
        if j < len(lst) and lst[j].kind == "goto":
            return follow(lst[j].lab, seen | {lab})
        return lab

    def thread(g):
        new = follow(g.lab, frozenset())
        if new is g.lab:
            return False
        g.lab.cnt -= 1
        new.cnt += 1
        g.lab = new
        return True

    def run(lst, depth=0):
        if depth > 200:
            return
        while True:
            changed = False
            i = 0
            while i < len(lst):
                nd = lst[i]
                if nd.kind == "if":
                    if len(nd.body) == 1 and nd.body[0].kind == "goto":
                        tgt = nd.body[0].lab
                        found = None
                        for j in range(i + 1, len(lst)):
                            if lst[j].kind == "label":
                                found = j if lst[j].lab is tgt else None
                                break
                        if found is not None and found != i + 1:
                            nd.body = lst[i + 1:found]
                            nd.folds += 1
                            nd.flab = tgt
                            del lst[i + 1:found]
                            tgt.cnt -= 1
                            if tgt.cnt == 0 and i + 2 < len(lst):
                                del lst[i + 1]
                            changed = True
                            run(nd.body, depth + 1)
                        else:
                            thread(nd.body[0])      # the recursion into the body: its own pass, not this one's flag
                    else:
                        run(nd.body, depth + 1)
                elif nd.kind == "goto":
                    if thread(nd):
                        changed = True
                    if i + 2 < len(lst) and lst[i + 1].kind == "goto":
                        del lst[i + 1]               # a goto after a goto (its label keeps the use: 0x4079de)
                        changed = True
                elif nd.kind == "label":
                    if nd.lab.cnt == 0 and not nd.lab.sticky and 0 < i < len(lst) - 1:
                        del lst[i]
                        changed = True
                        continue
                elif nd.kind in ("loop", "switch"):
                    run(nd.body, depth + 1)
                i += 1
            if not changed:
                break

    if body < n and toks[body] == "{":
        root = []
        gen(body, close(body) + 1, root, None, None, ())
        run(root)
    for nd in ifs:
        if nd.jump:
            # `if( c ) continue;`: the first fold takes the jump itself; a second one folds the rest of the list
            if nd.folds >= 2 and nd.flab is not None and nd.flab.cont:
                contfold.add(nd.src)
                foldblocks.update(nd.path[1:])
        elif nd.folds == 0:
            nofold.add(nd.src)
    return nofold, contfold, foldblocks


def block_weights(toks, why=None):
    """(signature tokens' end, [loop level per token], [block weight per token]): bcc32's counting
    weight of a use at each token (reference/BCC32-ALLOCATOR.md, "Counting"): 256 at the function's
    top, x4 in each loop (capped at 4^8), `w/2 + 1` in the statement an `if` controls (its `else`, a
    `?:`'s arms and the right operand of && and || at `w`), `w/k + 1` in each of a switch's k arms
    (k one more when there is no `default`).  `why`: a list of n filled with each token's chain of steps
    (("loop",), ("if",), ("case", k), ("iffull",)) from the function's top."""
    n = len(toks)
    level = [0] * n
    weight = [UNIT] * n
    branches = []                                   # (token, loop depth) of each if/else and switch walked
    body = next((k for k, t in enumerate(toks) if t == "{"), n)
    depth_at, dd = [0] * (n + 1), 0
    for k in range(n):
        depth_at[k] = dd
        if toks[k] == "{":
            dd += 1
        elif toks[k] == "}":
            dd -= 1
    depth_at[n] = dd

    def match(i):                                   # i at an opening paren -> its closing one
        d = 0
        for j in range(i, n):
            if toks[j] in ("{", "}") and d > 0:
                return j - 1                        # a header cut short (the listing truncates long lines)
            if toks[j] in "([":
                d += 1
            elif toks[j] in ")]":
                d -= 1
                if d == 0:
                    return j
        return n - 1

    def mark(i, j, d, w, ch=()):
        for k in range(max(i, 0), min(j, n)):
            level[k] = d
            if why is not None:
                why[k] = ch
        _expr(toks, max(i, 0), min(j, n), w, weight)

    def ends_in_jump(i, j):
        """The statement toks[i:j] ends in `break;` or `continue;` (its last statement, braces aside)."""
        k = j - 1
        k = min(j, n) - 1
        if i < n and toks[i] == "{" and k > i and toks[k] == "}":
            k -= 1                                  # the block's own brace; a nested block's (a switch's) ends no jump
        return k > i and toks[k] == ";" and toks[k - 1] in ("break", "continue")

    def loop(w):
        return min(w * 4, WCAP)

    def last_if(j):
        """An if (no else) that ends the function's own block: only `return ..;` and the closing brace follow."""
        k = j
        if k < n and toks[k] == "return":
            while k < n and toks[k] != ";":
                k += 1
            k += 1
        return k == n - 1 and toks[k] == "}" and depth_at[j] == 1

    def stmt(i, d, w, top=False, ch=()):
        if i >= n:
            return n
        t = toks[i]
        if t == "{":
            own = i == body                         # the function's own block: its statements are `top`
            i += 1
            while i < n and toks[i] != "}":
                s0 = i
                i = stmt(i, d, w, own, ch)
                if s0 in contfold or (toks[s0] == "{" and s0 in foldblocks):
                    # `if( c ) continue;` folded: the rest of the loop body is that if's statement
                    w, ch = arm(w), ch + (("contfold",),)
            return i + 1
        if t == "for" and i + 1 < n and toks[i + 1] == "(":
            close = match(i + 1)
            semi = next((k for k in range(i + 2, close) if toks[k] == ";"), close)
            mark(i, i + 2, d, w, ch)
            mark(i + 2, semi, d, w, ch)
            semi2 = next((k for k in range(semi + 1, close) if toks[k] == ";"), close)
            lc = ch + (("loop",),)
            mark(semi, semi2, d + 1, loop(w), lc)
            mark(semi2, close + 1, d + 1, loop(w), lc)
            return stmt(close + 1, d + 1, loop(w), False, lc)
        if t == "while" and i + 1 < n and toks[i + 1] == "(":
            close = match(i + 1)
            lc = ch + (("loop",),)
            mark(i, close + 1, d + 1, loop(w), lc)
            return stmt(close + 1, d + 1, loop(w), False, lc)
        if t == "do":
            # a do loop is labels and jumps in the enclosing list: its body at the weight around it (DO_FLAT)
            lw, lc = (w, ch + (("do",),)) if DO_FLAT else (loop(w), ch + (("loop",),))
            i = stmt(i + 1, d + 1, lw, False, lc)
            if i < n and toks[i] == "while" and i + 1 < n and toks[i + 1] == "(":
                close = match(i + 1)
                mark(i, close + 1, d + 1, lw, lc)
                i = close + 1
            return i + 1 if i < n and toks[i] == ";" else i
        if t == "switch" and i + 1 < n and toks[i + 1] == "(" and match(i + 1) + 1 < n and toks[match(i + 1) + 1] == "{":
            close = match(i + 1)
            branches.append((i, d))
            mark(i, close + 1, d, w, ch)
            # the arms: runs of labels at the block's top level, each with the statements after it
            k, groups, default, prev_label = close + 2, 0, False, False
            while k < n and toks[k] != "}":
                lab = toks[k] in ("case", "default")
                if lab and not prev_label:
                    groups += 1
                default = default or toks[k] == "default"
                prev_label = lab
                k = stmt(k, d, w, False, ch)
            aw = case_arm(w, max(groups, 1), default)
            ac = ch + (("case", groups + (0 if default else 1)),)
            k = close + 2
            while k < n and toks[k] != "}":
                lab = toks[k] in ("case", "default")
                k = stmt(k, d, w if lab else aw, False, ch if lab else ac)
            return k + 1
        if t in ("if", "switch") and i + 1 < n and toks[i + 1] == "(":
            close = match(i + 1)
            mark(i, close + 1, d, w, ch)
            if t == "if" and FOLD:
                # halved only when the lowered if folds (fold_analysis); its else at w
                if i in nofold:
                    j = stmt(close + 1, d, w, False, ch + (("iffull",),))
                else:
                    j = stmt(close + 1, d, arm(w), False, ch + (("if",),))
                if j < n and toks[j] == "else":
                    return stmt(j + 1, d, else_arm(w), False, ch)
                if TAIL_IF and top and last_if(j):
                    stmt(close + 1, d, w, False, ch)
                return j
            nb = len(branches)
            j = stmt(close + 1, d, arm(w) if t == "if" else w, False, ch + (("if",),) if t == "if" else ch)
            if t == "if" and j < n and toks[j] == "else":
                branches.append((i, d))
                return stmt(j + 1, d, else_arm(w), False, ch)
            if t != "if":
                branches.append((i, d))
            if (t == "if" and IF_NESTED_FULL and any(dd == d for _, dd in branches[nb:])
                    and not ends_in_jump(close + 1, j)):
                # a plain if holding an if/else or a switch (not inside a loop of it): not halved
                del branches[nb:]
                stmt(close + 1, d, w, False, ch + (("iffull",),))
                return j
            if t == "if" and TAIL_IF and top and last_if(j):
                stmt(close + 1, d, w, False, ch)
            return j
        if t in ("case", "default"):
            j = i
            while j < n and toks[j] != ":":
                j += 1
            mark(i, j + 1, d, w, ch)
            return j + 1
        if t == "else":
            return stmt(i + 1, d, w, False, ch)
        j, depth = i, 0
        while j < n:
            if toks[j] in ("(", "[", "{"):
                depth += 1
            elif toks[j] in (")", "]", "}"):
                if depth == 0:
                    mark(i, j, d, w, ch)
                    return j if j > i else j + 1
                depth -= 1
            elif toks[j] == ";" and depth == 0:
                mark(i, j + 1, d, w, ch)
                return j + 1
            j += 1
        mark(i, j, d, w, ch)
        return j

    nofold, contfold, foldblocks = fold_analysis(toks, body) if FOLD else (set(), set(), set())
    stmt(body, 0, UNIT)
    return body, level, weight


# The induction pointers of `-Ov` (reference/BCC32-ALLOCATOR.md, "Loop strength reduction"): in a `for` or `while`
# loop (never a `do`) whose counter is a local stepped by a constant, an access `a[ i ]` / `a[ i + k ]` (a not
# assigned in the loop; `o->v[ i ]` only with no call in the loop; not `&a[ i ]`) is no use of `a` or of `i`: the
# compiler walks an unnamed pointer instead, one per base (accesses that differ by a constant share it), counted
# at its initialisation in the pre-header plus each access per pass, and its priority doubled.  INDUCTION turns
# this on; off, every `a[ i ]` counts as uses of `a` and `i` (the model before).
INDUCTION = False


def _close(toks, i, j):
    """toks[i] an opening bracket -> the index of its closing one (before j), or None."""
    d = 0
    for k in range(i, j):
        if toks[k] in ("(", "[", "{"):
            d += 1
        elif toks[k] in (")", "]", "}"):
            d -= 1
            if d == 0:
                return k
    return None


def induction(toks, body, weight, local):
    """-> (token indices that are no use, [(the pointer's label, [weight per counted use])]); `local(name)` says
    whether a name is a local or parameter of the function."""
    n = len(toks)
    drop, ptrs = set(), []
    for f in range(body, n):
        kw = toks[f]
        if kw not in ("for", "while") or f + 1 >= n or toks[f + 1] != "(":
            continue
        if kw == "while" and toks[f - 1] == "}":
            # a do loop's test: the brace closes a block opened right after `do`
            d, o = 0, None
            for m in range(f - 1, body - 1, -1):
                if toks[m] == "}":
                    d += 1
                elif toks[m] == "{":
                    d -= 1
                    if d == 0:
                        o = m
                        break
            if o is not None and toks[o - 1] == "do":
                continue
        close = _close(toks, f + 1, n)
        if close is None or close + 1 >= n:
            continue
        if toks[close + 1] == "{":
            bs, end = close + 2, _close(toks, close + 1, n)
        elif toks[close + 1] in ("if", "for", "while", "do", "switch", ";"):
            continue                                       # an unbraced compound body: not read
        else:
            bs, end, d = close + 1, None, 0
            for m in range(close + 1, n):
                d += toks[m] in ("(", "[")
                d -= toks[m] in (")", "]")
                if toks[m] == ";" and d == 0:
                    end = m
                    break
        if end is None:
            continue
        head = toks[f + 2:close]
        if kw == "for":
            semis = [k for k, t in enumerate(head) if t == ";"]
            if len(semis) != 2:
                continue
            step = head[semis[1] + 1:]
        else:
            step = None
        # the counter: stepped by ++/-- or += / -= a literal, in the for's step or as a statement of the body
        cands = set()
        seqs = [step] if step is not None else []
        if step is None:
            k = bs
            while k < end:
                j = k
                while j < end and toks[j] != ";":
                    j += 1
                seqs.append(toks[k:j])
                k = j + 1
        for s in seqs:
            if len(s) == 2 and s[1] in ("++", "--") and local(s[0]):
                cands.add(s[0])
            elif len(s) == 2 and s[0] in ("++", "--") and local(s[1]):
                cands.add(s[1])
            elif len(s) == 3 and s[1] in ("+=", "-=") and re.match(r"\d+$", s[2]) and local(s[0]):
                cands.add(s[0])
        if not cands:
            continue
        calls = any(toks[k] == "(" and re.match(r"[A-Za-z_]\w*$", toks[k - 1]) and toks[k - 1] not in trial._KEYWORDS
                    for k in range(bs, end))
        groups = {}
        for k in range(bs, end):
            if toks[k] != "[" or not re.match(r"[A-Za-z_]\w*$", toks[k - 1]):
                continue
            c = _close(toks, k, end)
            if c is None:
                continue
            idx = toks[k + 1:c]
            if not idx or idx[0] not in cands or not (len(idx) == 1 or (len(idx) == 3 and idx[1] in ("+", "-")
                                                                        and re.match(r"\d+$", idx[2]))):
                continue
            ctr = idx[0]
            # the base: a name, or a member chain `o->v` / `o.v`
            b0 = k - 1
            while b0 >= 2 and toks[b0 - 1] in ("->", ".") and re.match(r"[A-Za-z_]\w*$", toks[b0 - 2]):
                b0 -= 2
            if b0 > 0 and toks[b0 - 1] in ("&", "]", ")"):
                continue                                   # an address taken, or a base that is no name
            base = " ".join(toks[b0:k])
            if "->" in toks[b0:k] and calls:
                continue                                   # re-read after a call each pass
            if any(toks[m] == toks[b0] and toks[m + 1] in ("=", "+=", "-=", "++", "--") for m in range(bs, end - 1)
                   if b0 == k - 1):
                continue                                   # the base assigned in the loop
            g = groups.setdefault((base, ctr), [])
            g.append(k - 1)
            if local(toks[b0]):
                drop.add(b0)
            drop.add(k + 1)
        for (base, ctr), at in groups.items():
            init = weight[f] if kw == "for" else max(weight[f] // 4, 1)    # the pre-header's weight
            ptrs.append(("<ptr %s[ %s ]>" % (base, ctr), [init] + [weight[k] for k in at]))
    return drop, ptrs


def address_taken(toks, k):
    """Whether the mention toks[k] has its address taken: a unary `&` before it."""
    return k > 0 and toks[k - 1] == "&" and (k == 1 or toks[k - 2] in (
        "(", ",", "=", "return", "?", ":", "{", ";", "&&", "||", "!", "==", "!=", "<", ">", "+", "-") or
        toks[k - 2] in ("+=", "-="))


def bare_declarator(toks, k):
    """toks[k] is the name of a declaration without an initialiser (`Int32 team;`, `T *a, *b;`): no definition, so
    the counting walk sees nothing there (HudMtrRadar::onRender's `Int32 teamColor;`: the table's 2.34 is its five
    case-arm stores and two reads, without the declaration)."""
    if k + 1 >= len(toks) or toks[k + 1] not in (";", ",") or k == 0:
        return False
    j = k - 1
    while j >= 0 and toks[j] in ("*", "&", "const"):
        j -= 1
    if j < 0 or not re.match(r"[A-Za-z_]\w*$", toks[j]) or (toks[j] in trial._KEYWORDS and toks[j] not in _TYPEWORDS):
        if j >= 0 and toks[j] == ",":
            # a later declarator of a list: the statement must start with a type (`T a, *b;`)
            i = j
            while i >= 0 and toks[i] not in (";", "{", "}", "(", "="):
                i -= 1
            return i >= 0 and toks[i] in (";", "{", "}") and re.match(r"[A-Za-z_]\w*$", toks[i + 1] or "") is not None \
                and toks[i + 1] not in trial._KEYWORDS and toks[i + 2] not in ("=", "(", ".", "->", "[", "::", "+=", "-=")
        return False
    # the type word(s) must start the statement
    i = j
    while i > 0 and (re.match(r"[A-Za-z_]\w*$", toks[i - 1]) or toks[i - 1] in ("::", "<", ">")) and \
            (toks[i - 1] not in trial._KEYWORDS or toks[i - 1] in _TYPEWORDS):
        i -= 1
    return i == 0 or toks[i - 1] in (";", "{", "}", ":")


_TYPEWORDS = {"const", "volatile", "register", "static", "unsigned", "signed", "int", "float", "double", "char", "short",
              "long", "bool", "struct", "class", "enum", "union"}


def chain_words(ch):
    """A token's chain of weighing steps in words: `top`, or `case arm of 48, if, loop x4`."""
    words = []
    for st in ch:
        if st[0] == "loop":
            words.append("loop x4")
        elif st[0] == "do":
            words.append("do body x1")
        elif st[0] == "if":
            words.append("if /2+1")
        elif st[0] == "iffull":
            words.append("if not folded (a label in it): not halved")
        elif st[0] == "contfold":
            words.append("after if( c ) continue; /2+1")
        elif st[0] == "case":
            words.append("case arm of %d /%d+1" % (st[1], st[1]))
    return ", ".join(words) or "top"


def fmt_uses(w):
    """A weight in uses at function level: `13`, `5.01`."""
    return "%.2f" % (w / UNIT) if w % UNIT else "%d" % (w // UNIT)


def mentions(toks, name):
    """Indices of the tokens that mention `name` as a variable (not a member after `.`, `->`, `::`)."""
    return [k for k, t in enumerate(toks) if t == name and (k == 0 or toks[k - 1] not in (".", "->", "::"))]


def param_names(toks, body):
    """The parameter names of the signature toks[:body]."""
    try:
        op = toks.index("(", 0, body)
    except ValueError:
        return []
    d, parts, cur = 0, [], []
    for t in toks[op:body]:
        if t == "(":
            d += 1
            if d == 1:
                continue
        elif t == ")":
            d -= 1
            if d == 0:
                parts.append(cur)
                break
        if t == "," and d == 1:
            parts.append(cur)
            cur = []
        else:
            cur.append(t)
    out = []
    for p in parts:
        if "=" in p:
            p = p[:p.index("=")]
        ids = [t for t in p if re.match(r"[A-Za-z_]\w*$", t)]          # a type, then the name, if named
        if (len(ids) >= 2 or (ids and ("*" in p or "&" in p))) and ids[-1] not in trial._KEYWORDS:
            out.append(ids[-1])
    return out


# ---------------------------------------------------------------------------------------------
# the model over a text alone (a variant's: no listing, no compile)

class Weighed:
    """One name's weight by the model over a text: uses (units of 1/256), the priority the sort takes (an address-
    taken one quartered less 767, -1 at or below 0), whether a loop assigns it (the loop pass makes its entry first),
    its first mention (declaration order) and whether its address is taken."""
    __slots__ = ("uses", "prio", "looped", "first", "addr", "hits", "decl")

    def __init__(self, uses, prio, looped, first, addr, hits, decl=None):
        self.uses, self.prio, self.looped, self.first, self.addr, self.hits = uses, prio, looped, first, addr, hits
        self.decl = first if decl is None else decl          # the first mention: the record list's order (homes)

    def __repr__(self):
        return "Weighed(%s%s%s)" % (fmt_uses(self.uses), ", looped" if self.looped else "", ", addr" if self.addr else "")


def assigned_in_loop(toks, body, level, v, hits):
    """v is assigned inside a loop (`v = `, a compound assignment, `++`/`--`): the counting walk's loop pass makes
    its entry before the record list's (as Fn.loop_assigned, over any token list) -> the token of the first such
    assignment (the loop pass meets them in source order), or None."""
    for k in hits:
        if k < body or not level[k]:
            continue
        nxt = toks[k + 1] if k + 1 < len(toks) else ""
        prv = toks[k - 1] if k else ""
        if prv in (".", "->"):
            continue
        if nxt in ("=", "+=", "-=", "*=", "/=", "|=", "&=", "^=", "<<=", ">>=", "%=", "++", "--") or prv in ("++", "--"):
            return k
    return None


def implicit_this(toks, body, names, members=None, globals_=()):
    """`this`'s implicit uses in a token list: unqualified member names (by `members` when known; else every
    identifier that is not a keyword, a name of `names`, a global, a call's function, a type in a declaration or an
    upper-case macro: Fn.implicit's two readings)."""
    out = []
    for k in range(body, len(toks)):
        t = toks[k]
        if not re.match(r"[A-Za-z_]\w*$", t) or t in names or t in trial._KEYWORDS or t == "this":
            continue
        if (k and toks[k - 1] in (".", "->", "::", "~")) or (k + 1 < len(toks) and toks[k + 1] == "::"):
            continue
        if members is not None:
            if t in members:
                out.append(k)
            continue
        nxt = toks[k + 1] if k + 1 < len(toks) else ""
        if (t in globals_ or "_" + t in globals_ or t.isupper() or nxt == "(" or nxt in ("*", "&")
                or re.match(r"[A-Za-z_]\w*$", nxt)):
            continue
        out.append(k)
    return out


def weigh(lines, names, members=None, agg=(), globals_=(), this=True):
    """The model over one text of a function (its lines, signature first) -> {name: Weighed} for each of `names` the
    text mentions (and `this` when `this` is true): each mention's block weight (`block_weights`: the fold, switch
    arms, loops), a bare scalar declaration counting nothing, an address-taken name quartered less 767.  `agg`: names
    that are no register candidate (an array or object: prio None).  The same rule as Fn.weights, on any text, so a
    variant is weighed without a compile (ssm/wsolve.py)."""
    toks = tokens(lines)
    body, level, weight = block_weights(toks)
    out = WeighedMap()
    nameset = set(names)
    at = {}                                         # every mention of a name of `names`, indexed once (mentions())
    for k, t in enumerate(toks):
        if t in nameset and (k == 0 or toks[k - 1] not in (".", "->", "::")):
            at.setdefault(t, []).append(k)
    # a name declared in two scopes is two records (two entries of the table): its mentions split by the declaration
    # in scope, the second and later as `name#2`, `name#3` in source order
    insts = []
    for v in names:
        every = at.get(v, [])
        decls = [k for k in every if k >= body and _declares(toks, k)] if v != "this" else []
        if len(decls) < 2:
            insts.append((v, v, every))
            continue
        scopes = [(d, _scope_end(toks, d)) for d in decls]
        parts = {d: [] for d in decls}
        lead = [k for k in every if k < body]             # a parameter's own mention, shadowed later
        for k in every:
            if k < body:
                continue
            own = [d for d, e in scopes if d <= k < e]
            if own:
                parts[max(own)].append(k)
            else:
                lead.append(k)
        if lead:
            insts.append((v, v, sorted(lead)))
        for j, d in enumerate(decls):
            insts.append((v, v if not lead and j == 0 else "%s#%d" % (v, j + (1 if lead else 0) + 1), parts[d]))
    for v, key, every in insts:
        hits = [k for k in every if k >= body]
        if v == "this":
            if not this:
                continue
            hits = sorted(hits + implicit_this(toks, body, nameset, members, globals_))
        if not hits and not every:
            continue
        first = every[0] if every and v != "this" else (-1 if v == "this" else 1 << 30)
        if BARE_DECL_FREE and v not in agg:
            hits = [k for k in hits if not bare_declarator(toks, k)]
        uses = sum(weight[k] for k in hits)
        addr = v != "this" and any(address_taken(toks, k) for k in hits if toks[k] == v)
        if v in agg:
            prio = None
        elif addr:
            prio = (uses >> 2) - 0x2ff
            prio = -1 if prio <= 0 else prio
        else:
            prio = uses
        looped = assigned_in_loop(toks, body, level, v, hits)
        # creation: a loop's assignment where the loop pass meets it, else the declaration (the record list)
        out[key] = Weighed(uses, prio, looped is not None, looped if looped is not None else first, addr, len(hits), first)
    # each call's block weight, by (callee, its occurrence): where an inline is expanded its temporaries are counted
    # at that weight (wsolve scales a temporary of the table by its call's change)
    out.calls, seen = {}, {}
    for k in range(body, len(toks) - 1):
        t = toks[k]
        if toks[k + 1] == "(" and re.match(r"[A-Za-z_]\w*$", t) and t not in trial._KEYWORDS:
            n = seen.get(t, 0)
            seen[t] = n + 1
            out.calls[(t, n)] = weight[k]
    out.toks = toks
    return out


def _declares(toks, k):
    """toks[k] is the name in a declaration (`T x;`, `T *x = e;`, `T x( a );`, `for( T x = 0; ..`): a type word or
    a `*`/`&` after one before it, a declarator's end after it."""
    if k == 0 or k + 1 >= len(toks) or toks[k + 1] not in ("=", ";", ",", "(", "[", ")"):
        return False
    j = k - 1
    while j >= 0 and toks[j] in ("*", "&", "const"):
        j -= 1
    if j < 0 or not re.match(r"[A-Za-z_]\w*$", toks[j]):
        return False
    if toks[j] in trial._KEYWORDS and toks[j] not in _TYPEWORDS:
        return False
    if toks[k + 1] == "(" and j == k - 1 and (j == 0 or toks[j - 1] in (".", "->", "::")):
        return False
    p = toks[j - 1] if j else ""
    return p in (";", "{", "}", "(", ":", ",", "const", "static", "unsigned", "signed", ">") or p in _TYPEWORDS or \
        (re.match(r"[A-Za-z_]\w*$", p) is not None and p not in trial._KEYWORDS) or p == "::"


def _scope_end(toks, k):
    """The token after the block (or for statement) the declaration at k belongs to."""
    d = 0
    for j in range(k, len(toks)):
        if toks[j] == "{":
            d += 1
        elif toks[j] == "}":
            if d == 0:
                return j
            d -= 1
    return len(toks)


class WeighedMap(dict):
    """`weigh`'s result: {name: Weighed}, with `calls` ({(callee, occurrence): block weight}) and `toks`."""
    calls = None
    toks = None


# ---------------------------------------------------------------------------------------------
# one function

def untruncate(text, src, start=0, window=400):
    """The listing's source lines with each one bcc32 -S cut short replaced by the source line it is the start of
    (found in order, from the last line found on); lines not found are kept as they are."""
    if not src or not UNTRUNCATE:
        return text
    out, cur = [], max(0, start)
    for l in text:
        key = l.rstrip()
        if not key.strip():
            out.append(l)
            continue
        hit = None
        for j in range(cur, min(len(src), cur + window)):
            s = src[j].rstrip("\r").rstrip()
            if s == key:
                hit = (j, l)
                break
            if s.startswith(key) and len(s) > len(key):
                hit = (j, src[j].rstrip("\r"))
                break
        if hit is None:
            out.append(l)
            continue
        cur = hit[0] + 1
        out.append(hit[1])
    return out


class Fn:
    def __init__(self, name, body, syms, names, source_lines, types=None, globals_=()):
        self.name = name
        self.segs = segments(body)
        self.vars = variables(syms, names)
        self.agg = {v: aggregate(types, var.type) for v, var in self.vars.items()} if types else {}
        self.members = members(types, names, self.vars["this"].type) if types and "this" in self.vars else None
        self.globals = set(globals_)
        self.src = source_lines
        # the function's own text, as the listing interleaves it; the listing cuts long lines (an unclosed
        # parenthesis then swallows the statements after it): each cut line is the source's line it starts
        first = min((s.line for s in self.segs if s.line), default=1)
        self.text = untruncate([l for s in self.segs for l in s.text], source_lines, first - 60)
        self.toks = tokens(self.text)
        self.why = [()] * len(self.toks)
        self.body, self.level, self.weight = block_weights(self.toks, self.why)
        self.ind_drop, self.ind_ptrs = set(), []
        if INDUCTION:
            self.ind_drop, self.ind_ptrs = induction(self.toks, self.body, self.weight,
                                                     lambda v: v in self.vars and v != "this")
        self.params = param_names(self.toks, self.body)
        for p in self.params:
            if p in self.vars:
                self.vars[p].param = True
        if "this" in self.vars:
            self.vars["this"].param = True
        # registers at each statement (a statement with no comment keeps the previous occupants)
        prev = OrderedDict()
        self.at = []
        for s in self.segs:
            if s.regs is not None:
                prev = s.regs
                s.said = True
            self.at.append(prev)
        for regs in self.at:
            for r, v in regs.items():
                var = self.vars.get(v)
                if var is not None and not any(FAMILY.get(x.lower(), x) == r for x in var.regs):
                    var.regs.append(r)

    def tail(self):
        """Bytes of data the listing lays down after the function's last instruction (its constants)."""
        n = 0
        for s in reversed(self.segs):
            n += sum(b for at, b in s.data if at == len(s.code))
            if s.code:
                break
        return n

    def seg_text(self, k):
        s = self.segs[k]
        if any(trial._plain(l).strip() for l in s.text):
            return s.text
        return [self.src[s.line - 1]] if self.src and 0 < s.line <= len(self.src) else []

    def life(self):
        """{name: (first, last) statement index} for the named variables the text mentions; a
        parameter's life starts at the function's head, `this`'s spans the function."""
        out = {}
        for k in range(len(self.segs)):
            toks = tokens(self.seg_text(k))
            for v in self.vars:
                if mentions(toks, v):
                    a, b = out.get(v, (k, k))
                    out[v] = (min(a, k), max(b, k))
        for v, var in self.vars.items():
            if var.param and v in out:
                out[v] = (0, out[v][1])
        if "this" in self.vars and self.segs:
            out["this"] = (0, len(self.segs) - 1)
        return out

    def implicit(self):
        """`this`'s implicit uses: the body's tokens that name a member without `this->`, a local or
        parameter of that name excepted -> (token indices, how they were found).  The members come
        from the class's type records (data members and methods, its bases' included); without
        them, every identifier that is not a keyword, a local, a parameter, a name the listing
        declares as a global, a type in a declaration, a call's function or an upper-case macro."""
        toks, out = self.toks, []
        for k in range(self.body, len(toks)):
            t = toks[k]
            if not re.match(r"[A-Za-z_]\w*$", t) or t in self.vars or t in trial._KEYWORDS or t == "this":
                continue
            if (k and toks[k - 1] in (".", "->", "::", "~")) or (k + 1 < len(toks) and toks[k + 1] == "::"):
                continue
            if self.members is not None:
                if t in self.members:
                    out.append(k)
                continue
            nxt = toks[k + 1] if k + 1 < len(toks) else ""
            if (t in self.globals or "_" + t in self.globals or t.isupper() or nxt == "(" or nxt in ("*", "&")
                    or re.match(r"[A-Za-z_]\w*$", nxt)):
                continue
            out.append(k)
        how = ("unqualified member names, by the class's type records" if self.members is not None else
               "no type records: identifiers that are not locals, parameters, globals, types or calls")
        return out, how

    def weights(self):
        """[(name, kind, [weight per mention], uses, priority, arrival, got, first)] by bcc32's own rule
        (reference/BCC32-ALLOCATOR.md, "Counting" and "Priorities and the sort"), in units of 1/256 of a
        use: each mention in the body adds its block weight (`block_weights`); an address-taken
        variable's count is quartered less 767 (-1, no candidate, at or below 0).  Sorted as the
        compiler sorts, by priority, the first used first on a tie.  `this`'s mentions include its
        implicit uses (an estimate: `implicit`).  Not counted, so not here: inline expansions,
        optimizer temporaries (whose priority the compiler doubles), uses the optimizer removed."""
        rows = []
        for v, var in self.vars.items():
            hits = mentions(self.toks, v)
            if v == "this":
                hits = sorted(hits + self.implicit()[0])
            if not hits and v != "this":
                var.inline = True
            hits = [k for k in hits if k >= self.body and k not in self.ind_drop]   # a parameter's declaration is no use
            if BARE_DECL_FREE and not self.agg.get(v):
                # a scalar's or pointer's (an object's declaration is counted: ssAiComputeBearingToTarget's `Point3F fwd;`)
                hits = [k for k in hits if not bare_declarator(self.toks, k)]
            ws = [self.weight[k] for k in hits]
            uses = sum(ws)
            addr = v != "this" and any(address_taken(self.toks, k) for k in hits if self.toks[k] == v)
            if self.agg.get(v):
                kind, score = self.agg[v], None                  # an array or object: no register candidate
            else:
                kind = "param" if var.param else "other" if var.inline else "local"
                score = uses
                if addr:
                    score = (uses >> 2) - 0x2ff
                    score = -1 if score <= 0 else score
            got = list(var.regs)
            if var.slot is not None:
                got.append("slot %+d" % var.slot)
            rows.append((v, kind, ws, uses, score, var.arrive, ", ".join(got) or "-", hits[0] if hits else 1 << 30, addr))
        for name, ws in self.ind_ptrs:
            # an optimizer temporary: its priority doubled (reference/BCC32-ALLOCATOR.md, "Loop strength reduction")
            rows.append((name, "temp", ws, sum(ws), 2 * sum(ws), None, "-", 1 << 29, False))
        if TIE_CREATION:
            # the table's creation order on a tie: values assigned in a loop first, then declaration order
            looped = {r[0] for r in rows if self.loop_assigned(r[0])}
            rows.sort(key=lambda r: (r[4] is None, r[1] == "other", -(r[4] or 0), r[0] not in looped, r[7]))
        else:
            rows.sort(key=lambda r: (r[4] is None, r[1] == "other", -(r[4] or 0), r[7]))
        return rows

    def loop_assigned(self, v):
        """v is assigned inside a loop (`v = `, a compound assignment, `++`/`--`): the counting walk's loop
        pass makes its entry before the record list's."""
        toks = self.toks
        for k in mentions(toks, v):
            if k < self.body or not self.level[k]:
                continue
            nxt = toks[k + 1] if k + 1 < len(toks) else ""
            prv = toks[k - 1] if k else ""
            if prv in (".", "->"):
                continue
            if nxt in ("=", "+=", "-=", "*=", "/=", "|=", "&=", "^=", "<<=", ">>=", "%=", "++", "--") or prv in ("++", "--"):
                return True
        return False

    def chain(self, v):
        """v's mentions grouped by the steps that weigh them -> [(count, weight, words)]."""
        hits = mentions(self.toks, v)
        if v == "this":
            hits = sorted(hits + self.implicit()[0])
        groups = OrderedDict()
        for k in hits:
            if k < self.body or k in self.ind_drop:
                continue
            key = (self.weight[k], self.why[k])
            groups[key] = groups.get(key, 0) + 1
        return [(c, w, chain_words(ch)) for (w, ch), c in groups.items()]

    def temps(self):
        """{@tempN: (statements live in, [registers])}."""
        out = OrderedDict()
        for regs in (s.regs for s in self.segs if s.regs is not None):
            for r, v in regs.items():
                if v.startswith("@"):
                    n, rr = out.get(v, (0, []))
                    if r not in rr:
                        rr = rr + [r]
                    out[v] = (n + 1, rr)
        return out

    def slots(self):
        """[set of names alive and in their stack home] per statement."""
        life = self.life()
        out = []
        for k in range(len(self.segs)):
            held = set(self.at[k].values())
            out.append([v for v, var in self.vars.items() if var.slot is not None and v in life and not self.agg.get(v)
                        and life[v][0] <= k <= life[v][1] and v not in held])
        return out

    def inside(self, k):
        """Callee-saved registers statement k writes that no occupant list names there (a value
        born and dead inside the statement: an inline's argument, a shared subexpression)."""
        named = set(self.at[k]) | (set(self.at[k + 1]) if k + 1 < len(self.at) else set())
        out = []
        for ins in self.segs[k].code:
            m = re.match(r"(\w+)\s+([^,]+)", ins)
            if not m or m.group(1) in ("push", "pop", "cmp", "test", "call", "ret") or m.group(1).startswith("j"):
                continue
            dst = m.group(2).strip()
            f = FAMILY.get(dst.lower())
            if f in SAVED and f not in named and f not in out:
                out.append(f)
        return out


def weights_table(fn):
    rows = fn.weights()
    out = ["   " + HEAD,
           "   " + HEAD2,
           "   uses = each mention's block weight in uses (1 at the top, x4 per loop level, w/2+1 in an if's own statement"
           " (not its else, ?: arms or the right of && ||), w/k+1 in a switch's k arms); prio = uses, or uses/4 - 3 for an address-taken one (none at 0 or below); only the 31"
           " highest of the compiler's table (temporaries too) take part; registers go lowest free first: EAX EDX ECX EBX ESI EDI EBP",
           "   %-22s %-6s %5s %5s  %-7s %-16s  %s" % ("candidate", "kind", "uses", "prio", "arrives", "got", "mentions")]
    for name, kind, ws, uses, score, arrive, got, _, addr in rows:
        ms = "+".join(fmt_uses(w) for w in ws) or "-"
        if addr:
            ms += " (address taken)"
        if name == "this" and score is not None:
            ms = (ms if len(ms) <= 40 else ms[:37] + "...") + " (estimate: %s)" % fn.implicit()[1]
            out.append("   %-22s %-6s %5s %5s  %-7s %-16s  %s" % (name, kind, "~" + fmt_uses(uses), "~" + fmt_uses(score),
                                                              arrive or "stack", got, ms))
            continue
        if kind == "other":
            out.append("   %-22s %-6s %5s %5s  %-7s %-16s  %s" % (name, kind, "-", "-", "", got,
                                                              "not in the function's text (a macro's, or a hidden parameter)"))
            continue
        if score is None:
            out.append("   %-22s %-6s %5s %5s  %-7s %-16s  %s" % (name, kind, fmt_uses(uses), "-", "", got, "not a register candidate"))
            continue
        out.append("   %-22s %-6s %5s %5s  %-7s %-16s  %s" % (name, kind, fmt_uses(uses), fmt_uses(score) if score > 0 else "-1",
                                                          arrive or ("stack" if kind == "param" else ""),
                                                          got, ms if len(ms) <= 60 else ms[:57] + "..."))
    for t, (n, rr) in fn.temps().items():
        out.append("   %-22s %-6s %5s %5s  %-7s %-16s  %s" % (t, "temp", "-", "-", "", ", ".join(rr),
                                                          "live into %d statement%s" % (n, "" if n == 1 else "s")))
    return out


# ---------------------------------------------------------------------------------------------
# beside the original

def _shape(ins):
    """Instruction text with registers, numbers, labels and names taken out, for alignment."""
    t = re.sub(r"<[^>]*>|\bL[0-9a-f]+\b|0x[0-9a-f]+|\b\d+\b", "N", ins.lower())
    t = re.sub(r"\b(dword|word|byte) ptr\b|\bshort\b|\boffset\b|\bds:", "", t)
    t = re.sub(r"\[esp\b", "[S", t)                  # a stack slot pairs with a stack slot, not with [reg+N]
    t = _REG.sub("R", t)
    return re.sub(r"\s+", " ", t).strip()


def against(cfg, src, fn, text=None):
    """Per statement, {our register: Counter(original's register)} from the instructions the
    register-blind alignment pairs, or (None, reason).  Our instructions are the object's (the
    listing's code is the object's, checked by count), split by statement as the listing splits them."""
    al, why = aligned(cfg, src, fn, text)
    if al is None:
        return None, why
    theirs, ours, opcodes, u, paired = al
    owner, lineup = _owners(fn, ours)
    bs = Beside(fn, theirs, ours, owner, opcodes)
    return bs, "%s at 0x%08x, %s%s" % (u.status, u.va, "%d of %d instructions paired" % (paired, len(theirs)), lineup)


def arm_of(blob, lines, va, size):
    """[the switch arm of each instruction, as (table number, frozenset of the cases that reach it)] from the
    function's jump tables (asm._tables); None before the first arm (an arm runs to the next arm's start, a table,
    or the function's end)."""
    from . import asm
    tables = asm._tables(blob, lines, va, size)
    starts = {}
    for n, (_, ts) in enumerate(tables):
        for i, x in enumerate(ts):
            starts.setdefault(x, set()).add((n, i))
    cuts = sorted(set(starts) | {t for t, _ in tables})
    out, k, cur = [], 0, None
    for addr, _ in lines:
        while k < len(cuts) and cuts[k] <= addr:
            cur = frozenset(starts[cuts[k]]) if cuts[k] in starts else None
            k += 1
        out.append(cur)
    return out


def aligned(cfg, src, fn, text=None, arms=None):
    """Our object's instructions of `fn` (compiled as the scan compiles, or a variant's `text`) beside
    the original's, aligned register-blind -> ((theirs, ours, opcodes, unit, instructions paired), None)
    or (None, reason)."""
    import difflib
    from . import asm, cli, scan as scanmod
    from .match import MATCH, REF
    label = cli.label_of(cfg, src)
    base = os.path.join(cfg.work, "live" if not bcc.lane(cfg) else "live-%d" % bcc.lane(), "obj")
    at, copy, root = None, src, base
    out = os.path.join(base, label + ".obj")             # the scan names an object by its path below root
    if text is not None:                       # a variant: its copy's `//@` markers place it, as in `ssm try`
        copy, at, out = trial.layout(cfg, src, text, base, cli.label_of)
        root = os.path.join(base, "obj")
    obj, log, _ = bcc.compile_pair(cfg, src, [bcc.prefix_up(cfg, bcc.lane_prefix(PREFIX)), bcc.prefix_up(cfg, bcc.lane_prefix(PREFIX + 1))], out=out, at=at)
    if obj is None:
        return None, "the object does not compile: " + log.strip()[:200]
    symbols = cli.load_symbols(cfg)
    res = scanmod.scan(cfg.exe, [obj], seeds=symbols, root=root, image=scanmod.pe.Image(cfg.exe),
                       sources={label: copy})
    hit = ([u for u in res["units"] if u.is_code and u.name == fn.name]
           or [u for u in res["units"] if u.is_code and not u.sec.virtual and unit_named(fn.name, u.name)])
    if not hit:
        return None, "no unit %s in the object" % fn.name
    u = hit[0]
    if u.va is None:
        return None, "no address known for %s (LOST): nothing to set beside it" % asm.pretty(u.name)
    rr = res["resolver"]
    rr.ends = scanmod.load_starts(cfg.functions)
    size = u.size if u.status in (MATCH, REF) else rr.extent(u.va)
    rev = {}
    for n, va in symbols.items():
        rev.setdefault(va, asm.pretty(n))
    blob, names = asm.linked(u, u.va, rr.symbols, rr)
    allnames = dict(rev)
    allnames.update(names)
    tail = fn.tail()
    lo = _code_lines(blob, u.va, u.size, allnames, tail)
    tblob = res["image"].bytes_at(u.va, size)
    lt = _code_lines(tblob, u.va, size, allnames, tail)
    ours = [t for _, t in lo]
    theirs = [t for _, t in lt]
    if arms is not None:
        # each instruction's switch arm, as the cases that reach it (asm.arms's jump tables): None outside the arms
        arms["theirs"] = arm_of(tblob, lt, u.va, size)
        arms["ours"] = arm_of(blob, lo, u.va, u.size)
    sm = difflib.SequenceMatcher(None, [_shape(x) for x in theirs], [_shape(x) for x in ours], autojunk=False)
    return (theirs, ours, sm.get_opcodes(), u, sum(b.size for b in sm.get_matching_blocks())), None


def pairs(pt, po, opcodes):
    """The instruction pairs in order, [(theirs index or None, ours index or None)], from the register-blind
    opcodes, and inside an unequal run by operation (`pt`, `po`: _parse()d instructions)."""
    import difflib
    seq = []
    for tag, a0, a1, b0, b1 in opcodes:
        if tag == "equal":
            seq += list(zip(range(a0, a1), range(b0, b1)))
            continue
        if tag == "replace":
            inner = difflib.SequenceMatcher(None, [p[0] for p in pt[a0:a1]], [p[0] for p in po[b0:b1]], autojunk=False)
            for t2, c0, c1, d0, d1 in inner.get_opcodes():
                if t2 == "equal":
                    seq += [(a0 + i, b0 + j) for i, j in zip(range(c0, c1), range(d0, d1))]
                else:
                    seq += [(a0 + i, None) for i in range(c0, c1)] + [(None, b0 + j) for j in range(d0, d1)]
            continue
        seq += [(i, None) for i in range(a0, a1)] + [(None, j) for j in range(b0, b1)]
    return seq


# instruction effects, for following what each register holds through a statement
_PURE = {"mov", "movzx", "movsx", "lea", "pop"}                      # the destination's old value is not read
_RMW = {"add", "sub", "adc", "sbb", "and", "or", "xor", "shl", "shr", "sar", "rol", "ror", "rcl", "rcr", "inc", "dec",
        "neg", "not", "imul", "bswap"}
_COMM = {"add", "and", "or", "xor", "imul", "test"}                   # operands that may be written either way round
_NOWRITE = {"cmp", "test", "push", "call", "ret", "nop"}


def _operand(o):
    """('reg', family) | ('mem', [registers], displacement or None, base) | ('imm', text) for one
    objdump operand."""
    o = o.strip()
    if "[" in o:
        inner = o[o.index("[") + 1:o.rindex("]")] if "]" in o else ""
        regs = [FAMILY[m.group(1).lower()] for m in _REG.finditer(inner)]
        d = re.search(r"([+-])0x([0-9a-f]+)$", inner)
        disp = (int(d.group(2), 16) * (-1 if d.group(1) == "-" else 1)) if d else (0 if re.match(r"^\w+$", inner) else None)
        base = FAMILY.get(inner.split("+")[0].split("-")[0].lower()) if inner else None
        return ("mem", regs, disp, base)
    if o.lower() in FAMILY:
        return ("reg", FAMILY[o.lower()])
    if o.startswith("ds:") or o.startswith("<"):
        return ("mem", [], None, None)
    return ("imm", o)


def _parse(ins):
    """(operation, [operand]) of an objdump instruction (a `rep` prefix joined to its operation)."""
    parts = ins.strip().split(" ", 1)
    mn, rest = parts[0].lower(), (parts[1] if len(parts) > 1 else "")
    if mn in ("rep", "repz", "repe", "repnz", "repne", "lock") and rest:
        sub = rest.split(" ", 1)
        mn, rest = mn + " " + sub[0], (sub[1] if len(sub) > 1 else "")
    ops, cur, depth = [], "", 0
    for ch in rest:
        depth += ch in "[("
        depth -= ch in "])"
        if ch == "," and not depth:
            ops.append(cur)
            cur = ""
        else:
            cur += ch
    if cur.strip():
        ops.append(cur)
    return _MN.get(mn, mn), [_operand(o) for o in ops]


class _Frame:
    """Where a stack operand is in the frame: [esp+X] counted from ESP after the prologue (the
    TD32 records' S_BPREL32 offsets for a function without EBP), or [ebp-X] where the prologue sets
    up EBP.  Follows pushes, pops, ESP adjustments and the arguments a callee pops."""

    def __init__(self, parsed):
        self.ebp = any(mn == "mov" and ops[:2] == [("reg", "EBP"), ("reg", "ESP")] for mn, ops in parsed[:8])
        self.depth, self.args, n = 0, 0, 0
        for mn, ops in parsed:                     # the prologue: register pushes, register moves, the frame
            if (mn == "push" and ops and ops[0][0] == "reg") or (mn == "mov" and all(o[0] == "reg" for o in ops)) \
                    or (mn in ("add", "sub") and ops and ops[0] == ("reg", "ESP")):
                n += 1
                continue
            break
        self.prologue = n

    def slot(self, op):
        """The frame offset of a stack operand, or None."""
        if op[0] != "mem" or op[2] is None or len(op[1]) != 1:
            return None
        if op[3] == "ESP" and not self.ebp:
            return op[2] - self.depth
        if op[3] == "EBP" and self.ebp:
            return op[2]
        return None

    def text(self, off):
        return ("[ebp%s0x%x]" if self.ebp else "[esp%s0x%x]") % ("-" if off < 0 else "+", abs(off))

    def step(self, k, mn, ops, nxt):
        """After instruction k (the prologue's are not counted: offsets are from its end)."""
        if k < self.prologue:
            return
        if mn == "push":
            self.depth += 4
            self.args += 1
        elif mn == "pop":
            self.depth -= 4
        elif mn in ("add", "sub") and ops and ops[0] == ("reg", "ESP") and len(ops) > 1 and ops[1][0] == "imm":
            try:
                n = int(ops[1][1], 16) if ops[1][1].startswith("0x") else int(ops[1][1])
            except ValueError:
                n = 0
            n = n - (1 << 32) if n >= 1 << 31 else n
            self.depth += -n if mn == "add" else n
        elif mn == "call":
            if not (nxt and nxt[0] == "add" and nxt[1] and nxt[1][0] == ("reg", "ESP")):
                self.depth -= 4 * self.args                  # the callee popped what was pushed for it
            self.args = 0
        elif mn == "ret":
            self.depth, self.args = 0, 0                     # what follows is reached by a jump, inside the frame
        self.depth = max(self.depth, 0)


class Beside:
    """Our instructions (by statement) beside the original's, as the register-blind alignment pairs
    them (and, where it does not, by operation inside an unequal run), each instruction's operands
    paired position by position, while following what each of our registers holds through the
    statement: the occupants its `?live` comment names, a value loaded from or stored to a stack
    slot, a temporary.  Per statement:
      occ[k]     {our register: Counter(original's register)} for each occupant, from the instructions
                 that read it in its register (never one that has already overwritten it)
      named[k]   {original's register: Counter(what of ours it pairs with)}: occupants and slots
      holds[k]   Counter((original's register, slot offset)): a register of the original paired with
                 one of our stack operands, or with a value ours loaded from a slot where the original
                 loads nothing
      keeps[k]   Counter((occupant, our register, original's slot text)): the reverse
      inside[k]  Counter((our register, original's)) of temporaries that sit in another register
      order[k]   (ours, original's) when the statement's instructions are the original's in another order"""

    def __init__(self, fn, theirs, ours, owner, opcodes):
        self.fn = fn
        n = len(fn.segs)
        self.occ = [dict() for _ in range(n)]
        self.named = [dict() for _ in range(n)]
        self.holds = [Counter() for _ in range(n)]
        self.keeps = [Counter() for _ in range(n)]
        self.inside = [Counter() for _ in range(n)]
        self.order = [None] * n
        pt, po = [_parse(x) for x in theirs], [_parse(x) for x in ours]
        self.of, self.tf = _Frame(po), _Frame(pt)
        names = {var.slot: v for v, var in fn.vars.items() if var.slot is not None and not fn.agg.get(v)}
        self.slotname = names
        # the pairs in order: (theirs index or None, ours index or None)
        seq = pairs(pt, po, opcodes)
        self.tk = {}                                   # the original's instruction -> the statement it is put with
        oc, tc, seen = {}, {}, {}
        cur = None
        for pos, (i, j) in enumerate(seq):
            if j is not None:
                k = owner[j]
            else:
                nj = next((jj for _, jj in seq[pos:] if jj is not None), None)
                pj = next((jj for _, jj in reversed(seq[:pos]) if jj is not None), None)
                k = owner[pj] if pj is not None else (owner[nj] if nj is not None else 0)
            if i is not None:
                self.tk[i] = k
            if k != cur and j is not None:               # a statement starts: its occupants, as its comment names them
                cur = k
                oc = {FAMILY.get(r.lower(), r): ("occ", v, FAMILY.get(r.lower(), r)) for r, v in fn.at[k].items()}
                if not fn.segs[k].said and all(owner[jj] == k for jj in range(j)):
                    # the head, before any comment: the parameters in their arrival registers
                    for v, var in fn.vars.items():
                        r = FAMILY.get((var.arrive or "").lower())
                        if r:
                            oc.setdefault(r, ("occ", v, r))
                seen = {}
            a = pt[i] if i is not None else None
            b = po[j] if j is not None else None
            if (a is not None and b is not None and a[0] == b[0] and len(a[1]) == len(b[1])
                    and j >= self.of.prologue and a[0] != "pop"):     # saving and restoring registers is the frame's
                self._pair(k, j, a, b, oc, tc, seen)
            if b is not None:
                self._effect(j, b, oc, self.of, po[j + 1] if j + 1 < len(po) else None, paired=a)
                self.of.step(j, b[0], b[1], po[j + 1] if j + 1 < len(po) else None)
            if a is not None:
                self._effect(i, a, tc, self.tf, pt[i + 1] if i + 1 < len(pt) else None, paired=b, theirs=True)
                self.tf.step(i, a[0], a[1], pt[i + 1] if i + 1 < len(pt) else None)
        self._orders(fn, theirs, ours, owner)

    # what a register holds
    @staticmethod
    def _key(c):
        return c[:2] if c else None

    def _pair(self, k, j, a, b, oc, tc, seen):
        mn = b[0]
        pairs = list(zip(b[1], a[1]))
        if mn in _COMM and len(pairs) == 2 and all(x[0] == "reg" and y[0] == "reg" for x, y in pairs):
            def fit(ps):
                n = 0
                for x, y in ps:
                    s = seen.get(self._key(oc.get(x[1])))
                    n += (s == y[1]) - (s is not None and s != y[1])
                return n
            swapped = [(pairs[0][0], pairs[1][1]), (pairs[1][0], pairs[0][1])]
            if fit(swapped) > fit(pairs):
                pairs = swapped
        for n, (x, y) in enumerate(pairs):
            write = n == 0 and (mn in _PURE or mn.startswith("set") or mn == "fnstsw"
                                or (mn in ("xor", "sub") and b[1][0] == b[1][-1]))     # `xor r,r` reads nothing
            if x[0] == "reg" and y[0] == "reg":
                self._vote(k, j, x[1], y[1], oc, tc, seen, write)
            elif x[0] == "mem" and y[0] == "mem":
                if len(x[1]) == len(y[1]):
                    for rx, ry in zip(x[1], y[1]):
                        self._vote(k, j, rx, ry, oc, tc, seen, False)
            elif x[0] == "mem" and y[0] == "reg":          # ours a stack operand, the original a register
                off = self.of.slot(x)
                if off is not None and y[1] != "ESP":
                    self.holds[k][(y[1], off)] += 1
                    self.named[k].setdefault(y[1], Counter())[("slot", off)] += 1
            elif x[0] == "reg" and y[0] == "mem":          # ours a register, the original a stack operand
                off = self.tf.slot(y)
                c = oc.get(x[1])
                if off is not None and c and c[0] == "occ" and not write:
                    self.keeps[k][(c[1], x[1], self.tf.text(off))] += 1
        x, y = b[1][0] if b[1] else None, a[1][0] if a[1] else None
        if mn in _RMW and x and y and x[0] == y[0] == "reg" and "ESP" not in (x[1], y[1]):
            # the result is a new temporary, in each side's destination (whichever way round the operands were)
            if x[1] != y[1]:
                self.inside[k][(x[1], y[1], j)] += 1
            seen[("tmp", j)] = y[1]

    def _vote(self, k, j, x, y, oc, tc, seen, write):
        if x == "ESP" or y == "ESP":
            return
        if write:                                        # the destination of a pure write: a new temporary
            c = ("tmp", j)
        else:
            c = oc.get(x) or ("tmp", "in%d:%s" % (k, x))
            oc.setdefault(x, c)
        t = tc.get(y)
        if t and t[0] == "slot" and t[2] and c[0] == "occ":
            # the original loaded it from a slot just before (a load ours does not make): its register
            # there is a copy of the slot, not where the original keeps the occupant
            self.keeps[k][(c[1], x, self.tf.text(t[1]))] += 1
            seen[self._key(c)] = y
            return
        if c[0] == "occ":
            if c[2] == x:
                self.occ[k].setdefault(x, Counter())[y] += 1
            self.named[k].setdefault(y, Counter())[("occ", c[1])] += 1
        elif c[0] == "slot":
            if c[2]:                                     # ours loaded it where the original loads nothing
                self.holds[k][(y, c[1])] += 1
                self.named[k].setdefault(y, Counter())[("slot", c[1])] += 1
        elif c[0] == "tmp" and x != y:
            self.inside[k][(x, y, c[1])] += 1
        seen[self._key(c)] = y

    def _effect(self, j, p, cont, frame, nxt, paired=None, theirs=False):
        """What instruction j does to `cont` ({register: what it holds})."""
        mn, ops = p
        dst = ops[0] if ops else None
        tmp = ("tmp", "t%d" % j if theirs else j)
        if mn == "call":
            for r in ("EAX", "ECX", "EDX"):
                cont[r] = tmp
            return
        if mn in ("cdq", "mul", "div", "idiv") and mn != "imul":
            cont["EDX"] = tmp
            cont["EAX"] = tmp
            return
        if mn == "fnstsw" or mn.startswith(("rep", "movs", "stos", "lods", "scas", "cmps")):
            for r in (("EAX",) if mn == "fnstsw" else ("ESI", "EDI", "ECX")):
                cont[r] = tmp
            return
        if mn == "xchg" and len(ops) == 2 and ops[0][0] == ops[1][0] == "reg":
            a, b = ops[0][1], ops[1][1]
            cont[a], cont[b] = cont.get(b), cont.get(a)
            return
        if mn == "mov" and len(ops) == 2 and ops[0][0] == "mem" and ops[1][0] == "reg":
            off = frame.slot(ops[0])
            c = cont.get(ops[1][1])
            if off is not None and paired is None and (c is None or c[0] == "tmp"):
                # a store the other side does not make: the register now holds what the slot does
                cont[ops[1][1]] = ("slot", off, True)
                if not theirs and c is not None:
                    self._stored(c, off)
            return
        if not dst or dst[0] != "reg" or mn in _NOWRITE or mn.startswith("j"):
            return
        r = dst[1]
        if mn in ("mov", "movzx", "movsx") and len(ops) == 2:
            src = ops[1]
            if src[0] == "reg" and mn == "mov":
                cont[r] = cont.get(src[1])
                return
            off = frame.slot(src)
            if off is not None:
                # loaded from a slot: by the other side too (a load there) or only here
                other_loads = paired is not None and len(paired[1]) == 2 and paired[1][1][0] == "mem"
                cont[r] = ("slot", off, not other_loads and paired is None)
                return
        if mn in _PURE or mn.startswith("set") or mn in _RMW:
            cont[r] = tmp

    def _stored(self, c, off):
        """Our temporary c went into slot off where the original stores nothing: whatever register of
        the original it was paired with holds that slot's value there."""
        for k, cnt in enumerate(self.inside):
            for (x, y, t), n in list(cnt.items()):
                if t == c[1]:
                    del cnt[(x, y, t)]
                    self.holds[k][(y, off)] += n

    def _orders(self, fn, theirs, ours, owner):
        """A statement whose instructions are the original's in another order (an argument loaded
        before another): the two orders, from where they part to where they meet again."""
        from . import asm
        by = {}
        for i, k in self.tk.items():
            by.setdefault(k, []).append(i)
        for k in range(len(fn.segs)):
            ob = [ours[j] for j in range(len(ours)) if owner[j] == k]
            tb = [theirs[i] for i in sorted(by.get(k, []))]
            so, st = [asm._shape(x) for x in ob], [asm._shape(x) for x in tb]
            if not ob or so == st or sorted(so) != sorted(st):
                continue
            a = 0
            while so[a] == st[a]:
                a += 1
            z = 0
            while so[-1 - z] == st[-1 - z]:
                z += 1
            self.order[k] = (ob[a:len(ob) - z], tb[a:len(tb) - z])

    def slot_text(self, off):
        name = self.slotname.get(off)
        return "slot %s%s" % (self.of.text(off), " (%s)" % name if name else "")


_MN = {"jz": "je", "jnz": "jne", "jnb": "jae", "jnc": "jae", "jc": "jb", "jnae": "jb", "jna": "jbe", "jnbe": "ja",
       "jnl": "jge", "jnge": "jl", "jng": "jle", "jnle": "jg", "setz": "sete", "setnz": "setne", "sal": "shl",
       "retn": "ret"}


def _mnemonic(ins):
    """An instruction's operation, as the listing (TASM syntax) and objdump both name it."""
    m = ins.lower().split(None, 1)[0] if ins.strip() else ""
    m = _MN.get(m, m)
    return re.sub(r"^(movs|stos|lods|scas|cmps)[bwd]$", r"\1", m)


def _code_lines(blob, va, size, names, tail=0):
    """[(address, text)] of the instructions of the function at va, its jump tables and the `tail`
    bytes of constants after its last instruction left out: disassembled as code they are nonsense,
    and a table in the middle desynchronises what follows it."""
    from . import asm
    whole = asm.disasm(blob[:size], va)
    end = va + max(size - tail, 0)
    cuts = sorted((t, t + 4 * len(ts)) for t, ts in asm._tables(blob, whole, va, size))
    # a switch's byte table (`mov al,BYTE PTR [eax+table]`) lies before its jump table, up to it
    for _, text in whole:
        m = re.search(r"^mov(?:zx)? \w+,BYTE PTR \[\w+\+0x([0-9a-f]+)\]", text)
        t = int(m.group(1), 16) if m else None
        if t is not None and va <= t < end and not any(lo <= t < hi for lo, hi in cuts):
            nxt = min([lo for lo, _ in cuts if lo > t] + [end])
            cuts = sorted(cuts + [(t, nxt)])
    out, at = [], va
    for lo, hi in cuts + [(end, va + size)]:
        lo = min(lo, end)
        if lo > at:
            d = whole if (at, lo) == (va, va + size) else asm.disasm(blob[at - va:lo - va], at)
            run = list(zip([x for x, _ in d], asm._render(d, names, va, va + size)))
            if lo < va + size:
                # a table or the constants start at a multiple of 4 (`align 4`): what lies between them and
                # the ret or jmp before them is padding
                while len(run) > 1 and run[-1][0] >= lo - 3 and _mnemonic(run[-2][1]) in ("ret", "jmp"):
                    run.pop()
            out += run
        at = max(at, hi)
    return out


def _owners(fn, ours):
    """The statement each of our object's instructions belongs to, from the listing, and a note.
    The listing's instructions are the object's, one for one, once the data it lays down in the
    code is left out of both; where the counts still differ (a macro or an inline assembly body
    the listing writes otherwise) the two are lined up by operation, and the note names the
    statements whose instructions could not all be paired."""
    import difflib
    lst = [(k, ins) for k, s in enumerate(fn.segs) for ins in s.code]
    if len(lst) == len(ours):
        return [k for k, _ in lst], ""
    sm = difflib.SequenceMatcher(None, [_mnemonic(x) for _, x in lst], [_mnemonic(x) for x in ours], autojunk=False)
    owner = [None] * len(ours)
    for blk in sm.get_matching_blocks():
        for d in range(blk.size):
            owner[blk.b + d] = lst[blk.a + d][0]
    paired = Counter(owner)
    loose = Counter(k for k, _ in lst)
    nxt = next((k for k in owner if k is not None), 0)
    for j in range(len(owner)):                         # an instruction the listing does not show: its neighbour's statement
        if owner[j] is None:
            owner[j] = owner[j - 1] if j else nxt
    short = ["line %d (%d of %d)" % (fn.segs[k].line, paired.get(k, 0), n) for k, n in loose.items() if paired.get(k, 0) < n]
    extra = len(ours) - sum(blk.size for blk in sm.get_matching_blocks())
    return owner, ("; the listing has %d instructions and the object %d: lined up by operation; %s%s"
                   % (len(lst), len(ours),
                      "statements not paired one for one: " + ", ".join(short[:8]) + (" ..." if len(short) > 8 else "")
                      if short else "every listed instruction paired",
                      "; %d of the object's put with the statement before them" % extra if extra else ""))


def _orig_line(fn, k, bs):
    """`original: EDX = i, EBX = e [ours ECX]` for statement k: the original's register paired with
    ours where an instruction reads the occupant in its register, in statement k, else in the
    nearest statement (forward first) over which ours keeps the same occupant; `unused` when none
    of them reads it in a paired instruction; `not paired one to one` when the original's register
    pairs, there, with something else of ours too."""
    regs = fn.at[k]
    if not regs:
        return None
    per = bs.occ
    parts, unused, unclear = [], [], []
    for r, v in regs.items():
        r = FAMILY.get(r.lower(), r)
        run = [k]
        j = k + 1
        while j < len(fn.segs) and fn.at[j].get(r) == v:
            run.append(j)
            j += 1
        j = k - 1
        while j >= 0 and fn.at[j].get(r) == v:
            run.append(j)
            j -= 1
        src = next((j for j in run if per[j].get(r)), None)
        got = per[src][r].most_common(1)[0][0] if src is not None else None
        # the original's register also paired, there, with another of ours (an occupant, a slot): the
        # positional pairing is not one to one, so it does not say this occupant is in it
        other = [w for w in bs.named[src].get(got, ()) if w != ("occ", v)] if got is not None else []
        if got is None:
            unused.append(v)
        elif other:
            unclear.append("%s [ours %s; the original's %s pairs with %s too]" % (
                v, r, got, ", ".join(w[1] if w[0] == "occ" else bs.slot_text(w[1]) for w in other)))
        elif got == r:
            parts.append("%s = %s" % (got, v))
        else:
            parts.append("%s = %s [ours %s]" % (got, v, r))
    said = [", ".join(parts)] if parts else []
    if unused:
        said.append("not used here: %s" % ", ".join(unused))
    if unclear:
        said.append("not paired one to one: %s" % ", ".join(unclear))
    return "   original: " + "; ".join(said)


def _more_lines(bs, k):
    """Statement k's lines beyond the occupants: what the original holds in a register that ours
    keeps in a slot and the reverse, temporaries in other registers, the same instructions in
    another order."""
    out = []
    for (y, off), _ in sorted(bs.holds[k].items(), key=lambda x: -x[1]):
        out.append("   original: %s holds what ours keeps in %s" % (y, bs.slot_text(off)))
    for (v, r, where), _ in sorted(bs.keeps[k].items(), key=lambda x: -x[1]):
        out.append("   original: keeps %s in a slot %s where ours has %s" % (v, where, r))
    if bs.order[k]:
        o, t = bs.order[k]
        out.append("   order: ours [%s], original [%s] (the same instructions)" % ("; ".join(o), "; ".join(t)))
    else:
        pairs = []
        for (x, y, _), _ in bs.inside[k].most_common():
            if (x, y) not in pairs:
                pairs.append((x, y))
        if pairs:
            out.append("   inside: %s (temporaries: the original's register differs)"
                       % ", ".join("%s [original %s]" % xy for xy in pairs))
    return out


# ---------------------------------------------------------------------------------------------
# the command

# ---------------------------------------------------------------------------------------------
# scope labels (reference/BCC32-ALLOCATOR.md, "Scope labels"): a block that declares a local, a `for( T i = ..)`
# header too, puts a label at its start and its end; the Pentium scheduler never moves an instruction across a
# label.  The listing shows them as `@N:` lines that no jump and no switch table names.

def label_events(body):
    """A proc's body lines -> (instructions [(text, line)] in the listing's order, the order `segments` gives them;
    labels [(name, index of the instruction after it, line)]; the labels a jump or table names)."""
    ins, labels, targets, line = [], [], set(), 0
    for l in body:
        t = l.strip()
        m = re.match(r"\?debug\s+L\s+(\d+)", t)
        if m:
            if m.group(1) != "0":
                line = int(m.group(1))
            continue
        m = re.match(r"^(@\d+):$", t)
        if m:
            labels.append((m.group(1), len(ins), line))
            continue
        if not t or t.startswith(("?", ";", "align")):
            continue
        targets.update(re.findall(r"(@\d+)\b", t))
        if re.match(r"(db|dw|dd|df)\s", t):
            continue
        ins.append((re.sub(r"\s+", " ", t), line))
    return ins, labels, targets


def scope_constructs(source_text, line):
    """The declaring scopes of the function holding source line `line`: [(kind, first line, last line, names,
    depth, the shape kind that takes it away)] for bare blocks, braced bodies that declare, and `for` headers that
    declare; or ([], why)."""
    from . import shapes, units
    try:
        it = next((i for i in units.items(source_text) if i.kind == "func" and i.core[0] <= line <= i.core[1]), None)
        if it is None:
            return [], "no function of the text holds line %d" % line
        f = shapes.Fn(source_text, it.core[0], it.core[1])
    except (shapes.ParseError, IndexError, ValueError) as e:
        return [], "the function does not parse (%s)" % e
    t = f.t
    out = []

    def depth(n):
        k = 0
        while n is not None:
            k += 1
            n = n.parent
        return k
    for n in f.nodes:
        if n.kind == "block" and n.parent is not None:
            names = [t[d[0]].text for m in n.kids if m.decl for d in m.decl.decls]
            if not names:
                continue
            p = n.parent
            if p.kind == "block" and p.parent is not None and p.parent.kind == "switch":
                kind, fix = "the case arm's braces", "bodydecl"
            elif p.kind == "block":
                kind, fix = "a bare block", "unwrapblock"
            elif p.kind == "if":
                kind, fix = ("the else body" if p.els is n else "the if body"), "bodydecl"
            else:
                kind, fix = "the %s body" % p.kind, "bodydecl"
            # the scope node is made at the first declaration, not at the brace (WaitRoomDelegate::load: an if body's
            # `nextMovementMode = ..; float savedZ = ..;` has its label before the second statement)
            first = next(m for m in n.kids if m.decl)
            out.append((kind, f.line(t[n.t0].s), f.line(t[n.t1 - 1].s), names, depth(n), fix, f.line(t[first.t0].s)))
        elif n.kind == "for":
            fi = f.for_init(n)
            if fi:
                out.append(("the for header", f.line(t[n.t0].s), f.line(t[n.t1 - 1].s),
                            [t[d[0]].text for d in fi.decls], depth(n), "forscope", f.line(t[n.t0].s)))
    return out, None


def _barrier(ins):
    """An instruction that ends a scheduling window: a call, ret, jmp, jcc, or an x87 instruction with an absolute
    memory operand (reference/BCC32-ALLOCATOR.md, "The instruction scheduler")."""
    m = _mnemonic(ins)
    if m in ("call", "ret", "retn", "jmp") or (m.startswith("j") and m != "jmp"):
        return True
    if m.startswith("f") and ("ds:" in ins or "<" in ins or re.search(r"\[0x[0-9a-f]+\]", ins)):
        return not re.search(r"\[[^\]]*\b(e?[abcd]x|e?[sd]i|e?[bs]p)\b", ins, re.I)
    return False


def _order_pairs(theirs, ours):
    """{our index: the original's index}: the same instructions (stack offsets, labels and addresses aside), aligned,
    then each one left over with the nearest left-over one of the same text, then of the same register-blind shape
    (an instruction the scheduler moved is a deletion at one place and an insertion at another to an alignment)."""
    import difflib
    from . import asm
    a = [asm._shape(x) for x in theirs]
    b = [asm._shape(x) for x in ours]
    out = {}
    for blk in difflib.SequenceMatcher(None, a, b, autojunk=False).get_matching_blocks():
        for d in range(blk.size):
            out[blk.b + d] = blk.a + d
    for key in (lambda x: x, _shape):
        free = sorted(set(range(len(theirs))) - set(out.values()))
        for j in range(len(ours)):
            if j in out:
                continue
            # where this instruction would sit in the original: next to its paired neighbours
            k = next((out[x] for x in range(j - 1, -1, -1) if x in out), -1)
            cand = [i for i in free if key(a[i] if key is not _shape else theirs[i]) == key(b[j] if key is not _shape else ours[j])
                    and abs(i - (k + 1)) <= 40]
            if cand:
                i = min(cand, key=lambda i: abs(i - (k + 1)))
                out[j] = i
                free.remove(i)
    return out


def _windows(ours, cuts):
    """[(start, end)] of our scheduling windows: cut after each barrier and at each position in `cuts` (labels)."""
    bounds = {0, len(ours)} | {p for p in cuts if 0 <= p <= len(ours)} | {j + 1 for j, x in enumerate(ours) if _barrier(x)}
    b = sorted(bounds)
    return [(x, y) for x, y in zip(b, b[1:]) if y > x]


def _crossing(pairs, w0, p, w1):
    """An instruction of ours in [w0, p) that the original has after one of ours in [p, w1) -> (ours before, ours
    after) or None."""
    best = None
    for j1 in range(w0, p):
        for j2 in range(p, w1):
            if j1 in pairs and j2 in pairs and pairs[j1] > pairs[j2]:
                if best is None or (pairs[j1] - pairs[j2]) > (pairs[best[0]] - pairs[best[1]]):
                    best = (j1, j2)
    return best


def _out_of_order(pairs, w0, w1):
    """Whether the original has the paired instructions of our window [w0, w1) in another order."""
    seq = [pairs[j] for j in range(w0, w1) if j in pairs]
    return any(x > y for x, y in zip(seq, seq[1:]))


def scope_report(cfg, src, fn, body, source_text, text=None, compare=True):
    """The `scope labels:` section for live's Fn `fn` (its proc's body lines `body`, from `text`'s listing or the
    file's) -> lines.  `compare`: set beside the original (one compile and scan more, and the -O-S listing)."""
    out = ["scope labels: (labels no jump targets: the start or end of a block that declares, a for header that "
           "declares; the scheduler moves nothing across one)"]
    ins, labels, targets = label_events(body)
    first = next((ln for _, ln in ins if ln), 0)
    cons, why = scope_constructs(source_text, first) if source_text else ([], "no source text")
    if why:
        out.append("  (constructs not read: %s)" % why)
    scope = [(name, p, ln) for name, p, ln in labels if name not in targets and p > 0]
    lines = [ln for _, ln in ins]

    def at(k):
        return lines[k] if 0 <= k < len(lines) else None

    def what(p):
        """The constructs whose start or end lies at instruction position p: [(start or end, construct)]."""
        prev = next((lines[k] for k in range(p - 1, -1, -1) if lines[k]), None)
        nxt = next((lines[k] for k in range(p, len(lines)) if lines[k]), None)
        got = []
        for c in cons:
            inside = lambda ln, lo: ln is not None and lo <= ln <= c[2]
            if inside(nxt, c[6]) and not inside(prev, c[6]):
                got.append(("start", c))
            elif inside(prev, c[1]) and not inside(nxt, c[1]):
                got.append(("end", c))
            elif c[5] == "forscope" and nxt == c[1] and prev is not None and c[1] < prev <= c[2]:
                got.append(("end", c))                       # before the loop's test, which is emitted at the bottom
        got.sort(key=lambda x: (x[0] == "start", x[1][4] if x[0] == "start" else -x[1][4]))
        return got
    # several labels at one place: the constructs there, in order
    by_pos = {}
    for name, p, ln in scope:
        by_pos.setdefault(p, []).append(name)
    said = {}
    for p, names in by_pos.items():
        cs = what(p)
        for k, name in enumerate(names):
            said[name] = cs[k] if k < len(cs) else (cs[-1] if cs else None)
    # ours beside the original
    al, why = aligned(cfg, src, fn, text) if compare else (None, "--scope or --against compares")
    pairs = ours = theirs = None
    if al is None:
        out.append("  (not set beside the original: %s)" % why)
    else:
        theirs, ours, _, u, _ = al
        if len(ours) != len(ins):
            out.append("  (the listing has %d instructions and the object %d: positions not compared)" % (len(ins), len(ours)))
            ours = None
        else:
            pairs = _order_pairs(theirs, ours)
    wins = _windows(ours if ours is not None else [x for x, _ in ins], [p for _, p, _ in labels])
    flagged = set()
    for p in sorted(by_pos):
        names_here = by_pos[p]
        cs = []
        for name in names_here:
            c = said.get(name)
            if c is not None and c not in cs:
                cs.append(c)
        ln = next(l for n, q, l in scope if q == p)
        descs = ["%s of %s L%d-%d declaring %s" % (se, kind, lo, hi, ", ".join(names)) for se, (kind, lo, hi, names, _, _, _) in cs]
        if len(cs) < len(names_here):
            descs.append("(%s: an inline's local, a temporary with a destructor, or the function's own scope)" % (
                "one more edge here" if cs else "no declaring block of the text starts or ends here"))
        out.append("  %-6s before instruction %d (L%s)  %s" % (" ".join(names_here), p, ln, "; ".join(descs)))
        if pairs is None:
            continue
        if cs:
            dn = ", ".join(x for c in cs for x in c[1][3])
            fix = " / ".join(sorted({c[1][5] for c in cs}))
            how = "declare %s outside: %s" % (dn, fix)
        else:
            how = "the declaration that makes it is not read here: an inline's local cannot be moved by a kind"
        w0 = max([a for a, b in wins if b == p] or [p])
        w1 = min([b for a, b in wins if a == p] or [p])
        cr = _crossing(pairs, w0, p, w1)
        if cr:
            j1, j2 = cr
            out.append("         ! the original's order crosses this label: it is not in the original (%s)" % how)
            out.append("           ours `%s` (L%s) before the label and `%s` (L%s) after it; the original has them the "
                       "other way round" % (ours[j1], at(j1), ours[j2], at(j2)))
            flagged.add(p)
        elif _out_of_order(pairs, w0, p) or _out_of_order(pairs, p, w1):
            side = "ends" if _out_of_order(pairs, w0, p) else "starts"
            # a candidate only: an emitted order that differs looks the same (WeaponArray::processQuery: every form
            # without these labels compiles to the same code); compiling the form decides
            out.append("         * the window that %s at this label (instructions %d-%d) is in another order than the original's: "
                       "without the label the scheduler sees one window from %d to %d; a candidate, not proof (an emitted "
                       "order looks the same): compile the form without it (%s)"
                       % (side, (w0 if side == "ends" else p), (p if side == "ends" else w1) - 1, w0, w1 - 1, how))
            flagged.add(p)
    if not scope:
        out.append("  none")
    if pairs is None:
        return out
    # the reverse, weaker: a window of ours the scheduler reordered where the original kept the emitted order
    un, _ = listing(cfg, src, text, ["-O-S"])
    uins = None
    if un:
        for pname, body, _ in procs(un):
            if pname == fn.name:
                uins = [x for x, _ in label_events(body)[0]]
    if uins is None or len(uins) != len(ours):
        out.append("  (the unscheduled listing does not line up: the reverse hint not given)")
        return out
    sched = [x for x, _ in ins]
    hints = []
    for w0, w1 in wins:
        if sched[w0:w1] == uins[w0:w1] or w0 in flagged or w1 in flagged:
            continue
        # the unscheduled order of this window as our scheduled indices, then as the original's
        free = list(range(w0, w1))
        order = []
        for x in uins[w0:w1]:
            j = next((j for j in free if sched[j] == x), None)
            if j is None:
                break
            free.remove(j)
            order.append(j)
        if len(order) != w1 - w0:
            continue
        upos = {j: k for k, j in enumerate(order)}            # our instruction -> its place in the emitted order
        # two instructions our scheduler swapped (B above A, A emitted first) that the original has in the emitted
        # order (A before B): its window may have been cut between them
        swaps = [(ja, jb) for jb in range(w0, w1) for ja in range(jb + 1, w1)
                 if upos[ja] < upos[jb] and ja in pairs and jb in pairs and pairs[ja] < pairs[jb]]
        if swaps:
            ja, jb = max(swaps, key=lambda x: x[0] - x[1])
            hints.append("  ? instructions %d-%d (L%s-L%s): our scheduler moved `%s` (L%s) above `%s` (L%s), emitted after it; "
                         "the original has the emitted order: it may have a label between them (a declaration: forscope's "
                         "or bodydecl's declaring form, wrapblock; weak: a cost can decide it too)"
                         % (w0, w1 - 1, at(w0), at(w1 - 1), ours[jb], at(jb), ours[ja], at(ja)))
    out += hints or ["  no window of ours that the scheduler reordered where the original kept the emitted order"]
    return out


def addresses(cfg):
    """{symbol: address} from state/: symbols.tsv (what the matched code agrees on) and the
    functions.tsv rows that have an address (DIFF and REF functions too)."""
    from . import cli
    out = dict(cli.load_symbols(cfg))
    try:
        for va, _, _, _, name, _ in cli.read_state(os.path.join(cfg.state, "functions.tsv")):
            if va is not None:
                out.setdefault(name, va)
    except OSError:
        pass
    return out


def unit_named(pname, uname):
    """Whether an object's unit name is the listing's proc name: the same, or, for a file-static
    function, the plain name the object's debug record gives it (`ssIrcCompareEntries` for the
    listing's `@ssIrcCompareEntries$qpxvt1`) or a C name's (`_name`)."""
    if uname == pname:
        return True
    from . import asm
    return uname in (asm.pretty(pname), pname.lstrip("_")) or uname.lstrip("_") == pname.lstrip("_")


def marked(text, va):
    """The name of the function a `//@ 0xVA` or `//@WRITTEN 0xVA ..` marker in `text` stands above (the marker is
    the source of truth for an edited file, as it is for `ssm try` and `diff`), or None."""
    from . import units
    if not text:
        return None
    from . import match
    pat = re.compile(r"^\s*//@%s\s+0x0*%x\b" % (re.escape(match.MARK_TAG) if match.MARK_TAG else "(?:WRITTEN)?", va), re.I)
    lines = text.split("\n")
    for it in units.items(text):
        if it.kind != "func" or not it.name:
            continue
        if any(pat.match(lines[k - 1]) for k in range(it.first, it.core[0] + 1) if 0 < k <= len(lines)):
            return it.name
    return None


def select(cfg, pnames, what, text=None):
    """The procs `what` names, as `ssm diff` reads a name -> (names, None) or ([], why).  An address
    takes every name state/ has there, else the function the source's `//@ 0xVA` marker stands above (`text`:
    the file's text as compiled; an edited file whose names state/ does not know yet).  Otherwise a proc whose
    assembly name contains every part of `what` (split at `::` and blanks); of those, the ones whose name is
    `what` exactly (its last components, or with a parameter list its signature) are preferred.  Several left:
    none is taken, the reason lists them with their addresses."""
    from . import asm
    if re.match(r"0x[0-9a-fA-F]+$", what):
        va = int(what, 16)
        exact = {n for n, v in addresses(cfg).items() if v == va}
        # a file-static function is named in state/ as the object's unit names it (its debug record's plain
        # name, `ssAddVehicleQuotaAtTier`), not as the listing's proc (`@ssAddVehicleQuotaAtTier$q..`):
        # the pairing `ssm diff FILE 0xVA` relies on, unit_named
        got = [p for p in pnames if p in exact or any(unit_named(p, n) for n in exact)]
        if not got:
            name = marked(text, va)
            if name:
                got, why = select(cfg, pnames, name)
                if len(got) == 1:
                    return got, None
                return [], "the marker for %s stands above %s: %s" % (what, name, why or "%d procs match" % len(got))
        return got, None if got else "no function of this file has a name state/ gives %s, and no `//@ %s` marker " \
                                     "stands above one; name it" % (what, what)
    if "(" in what:
        flat = re.sub(r"\s+", "", what)
        sig = [p for p in pnames if re.sub(r"\s+", "", asm.demangle(p)).endswith(flat)]
        if len(sig) == 1:
            return sig, None
    want = [w for w in re.split(r"::|\s+|\(.*", what) if w]
    hit = [p for p in pnames if all(w in p for w in want)]
    exact = [p for p in hit if asm.pretty(p) == what.split("(")[0].strip() or asm.pretty(p).endswith("::" + what.split("(")[0].strip())]
    hit = exact or hit
    if not hit:
        return [], "no function whose assembly name contains %s" % " and ".join(repr(w) for w in want)
    if len(hit) > 1:
        at = addresses(cfg)
        return [], ("%d functions match %r; name one by its address or its signature (\"%s\"):\n%s"
                    % (len(hit), what, asm.demangle(hit[0]),
                       "\n".join("  %s  %s" % ("0x%08x" % at[p] if p in at else "    ?     ", asm.demangle(p)) for p in hit)))
    return hit, None


def render(cfg, src, asm_text, what, source_text, code=False, against_=False, text=None, scope=False):
    """The listing of the function `what` names (parts of its assembly name, a signature, or an
    address: `select`); -> (lines, hits, why none)."""
    all_procs = procs(asm_text)
    chosen, why = select(cfg, [p[0] for p in all_procs], what, text if text is not None else source_text)
    names = names_of(asm_text)
    types = omf.Types(segment_bytes(asm_text, "$$BTYPES"))
    src_lines = source_text.split("\n") if source_text is not None else []
    globals_ = set()                       # names the listing declares that belong to no class
    for m in re.finditer(r"^\s*(?:extrn|public)\s+([^\s:]+)", asm_text, re.M):
        g = m.group(1)
        if g.startswith("@"):
            g = g[1:].split("$")[0]
            if "@" in g:
                continue
        globals_.add(g.lstrip("_"))
    out, hits = [], 0
    for pname, body, syms in all_procs:
        if pname not in chosen:
            continue
        hits += 1
        fn = Fn(pname, body, syms, names, src_lines, types, globals_)
        out.append("== %s" % pname)
        if scope:
            out += scope_report(cfg, src, fn, body, source_text, text)
            continue
        out += weights_table(fn)
        bs = None
        if against_:
            bs, note = against(cfg, src, fn, text)
            out.append("   against the original: %s" % note)
        slots = fn.slots()
        shown = []
        for k, s in enumerate(fn.segs):
            for l in s.text:
                c = l.strip()
                if c:
                    out.append("      // " + c)
            if s.said:
                out.append("   %s: ; %s" % (s.label, ", ".join("%s = %s" % rv for rv in s.regs.items())))
            if slots[k] != shown:
                out.append("   slot: %s" % (", ".join(slots[k]) or "(none)"))
                shown = slots[k]
            if bs is None:
                ins = fn.inside(k)
                if ins:
                    out.append("   inside: %s (written in this statement; no occupant list names it)" % ", ".join(ins))
            else:
                if s.said:
                    o = _orig_line(fn, k, bs)
                    if o:
                        out.append(o)
                out += _more_lines(bs, k)
            if code:
                out += s.code
        out += scope_report(cfg, src, fn, body, source_text, text, compare=against_)
    return out, hits, why


def variant_text(cfg, a, src):
    """The text `ssm live` is to compile: None for the file as it is, else (text, label).  --with
    replaces the whole text; --sub and the --variants block --pick names are applied to it."""
    with open(src) as f:
        text = f.read()
    subs, label = [], []
    rev = getattr(a, "text_rev", None)
    if rev:
        # the file as committed at a revision (or an alternative file), compiled in the real file's place
        if os.path.exists(rev):
            with open(rev) as f:
                text = f.read()
        else:
            rel = os.path.relpath(src, cfg.root)
            r = subprocess.run(["git", "-C", cfg.root, "show", "%s:%s" % (rev, rel)], capture_output=True, text=True)
            if r.returncode:
                raise SystemExit("ssm: --text %s is neither a file nor a revision holding %s: %s" % (rev, rel, r.stderr.strip()))
            text = r.stdout
        label.append("the text of %s" % rev)
    from .cli import sub_newlines, old_newlines
    for old, new in a.sub or []:
        old, new = old_newlines(old, text), sub_newlines(new)
        subs.append((old, new))
        label.append("%s -> %s" % (old.strip()[:30], new.strip()[:30]))
    if a.variants:
        found = []
        blocks, ambiguous = trial.read_variant_files(a.variants)
        for name, vs, _ in blocks:
            for lab, ss in trial.expand(name, vs):
                found.append((lab, ss))
        if a.pick is None:
            pick = found if len(found) == 1 else []
        else:
            pick = [x for x in found if x[0] == a.pick] or [x for k, x in enumerate(found) if str(k + 1) == a.pick]
            amb = trial.ambiguous_label(a.pick, ambiguous) if not pick else None
            if amb:
                raise SystemExit("ssm: --pick %r: more than one --variants file has a block of that label; name "
                                 "one of: %s" % (a.pick, ", ".join(repr(x) for x in amb)))
        if len(pick) != 1:
            raise SystemExit("ssm: --variants needs --pick LABEL naming one variant: %s"
                             % ", ".join(repr(x[0]) for x in found[:12]))
        subs += pick[0][1]
        label.append(pick[0][0])
    if a.with_:
        with open(a.with_) as f:
            text = f.read()
        label.insert(0, os.path.basename(a.with_))
    if not subs:
        return (text, label[0]) if label else None
    span = tuple(int(x) for x in a.within.split("-")) if a.within else None
    body, why = trial.apply(text, subs, span)
    if body is None and not span and " occurs 0 times" not in why:
        # the text occurs elsewhere too: look for it in the function's lines, found as `ssm try` finds them
        from .cli import function_span
        span, _, why2 = function_span(cfg, src, text, a.what)
        if span is None:
            raise SystemExit("ssm live: %s; %s" % (why, why2))
        body, why = trial.apply(text, subs, span)
    if body is None:
        raise SystemExit("ssm live: %s" % why)
    return body, "; ".join(label)


def occupancy(cfg, src, what, text=None):
    """The register-occupancy score of `text` (None: the file): over every statement, the occupants
    (named values and temporaries the `?live` comments list) whose register is the one the original
    uses for them most often there.  A variant that moves the allocation toward the original scores
    higher although no instruction agrees yet.  -1 when it cannot be measured."""
    source_text = text
    if text is None:
        with open(src) as f:
            source_text = f.read()
    asm_text, _ = listing(cfg, src, text)
    if asm_text is None:
        return -1
    all_procs = procs(asm_text)
    chosen, _ = select(cfg, [p[0] for p in all_procs], what, source_text)
    if len(chosen) != 1:
        return -1
    names = names_of(asm_text)
    types = omf.Types(segment_bytes(asm_text, "$$BTYPES"))
    for pname, body, syms in all_procs:
        if pname == chosen[0]:
            fn = Fn(pname, body, syms, names, source_text.split("\n"), types)
            bs, _ = against(cfg, src, fn, text)
            if bs is None:
                return -1
            n = 0
            for per in bs.occ:
                for ours, theirs in per.items():
                    if theirs and theirs.most_common(1)[0][0] == ours:
                        n += 1
            return n
    return -1


def show(cfg, src, what, text, code=False, against_=False, scope=False):
    """Print the listing of `what` compiled from `text` (None: the file as it is); returns the exit code."""
    if text is None:
        with open(src) as f:
            source_text = f.read()
    else:
        source_text = text
    asm_text, log = listing(cfg, src, text)
    if asm_text is None:
        print("ssm live: no listing\n" + log)
        return 2
    lines, hits, why = render(cfg, src, asm_text, what, source_text, code, against_, text, scope)
    if not hits:
        print("ssm live: %s" % why)
        return 2
    print("\n".join(lines))
    return 0


def cmd_live(cfg, a):
    src = os.path.abspath(a.file)
    v = variant_text(cfg, a, src)
    if v is not None:
        print("variant: %s (compiled from a copy; the source file is not changed)" % v[1])
    return show(cfg, src, a.what, v[0] if v else None, a.code, a.against, getattr(a, "scope", False))
