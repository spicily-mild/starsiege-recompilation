# Working in this repo

Goal: C++ that reads as Dynamix wrote it and that Borland C++ 5.02 compiles to the bytes of the
shipped `Starsiege.exe`. Read `README.md` and `PROCESS.md` once. This file is for work on `src/`.
`HANDOFF.md` is for work on the tool itself and for running worker rounds (current state, what is
verified, what is open, "How to run a round"): read it before doing either; it is not needed for
work on `src/`.

**Two builds.** The tree builds 1.003 (every command as written here) and 1.004, each byte for byte:
`bin/ssm --build 1004 CMD` is the same command against 1.004's original, with its own state (`builds/1004/`),
and what 1.004 changed is written under `#if STARSIEGE_VERSION >= 1004`. `rounds/build-1004.md` has the rules;
a change must leave both builds exactly as they are (`bin/ssm scan --check` and `bin/ssm --build 1004 scan
--check`: 0 open, +0, -0).

## Your loop

    bin/ssm next --module <file>          # what is open in your file
    bin/ssm tu src/.../file.cpp           # compile, verdict per function (1 s)
    bin/ssm diff FILE NAME                # original vs ours: the score and the first 6 hunks
    bin/ssm diff FILE NAME --layout       # the same with stack offsets, labels, addresses taken out
    bin/ssm diff FILE NAME --arms         # a switch, one case arm at a time (--arm N: that arm's diff)
    bin/ssm diff FILE NAME --summary      # the score only; --hunks N or --full for more
    bin/ssm diff FILE NAME --class        # what kind of difference: calls, branches, registers, spills,
                                          # referents or order; whether it is a register renaming, operand
                                          # swaps or moved instructions only; what each side computes that the
                                          # other does not; a switch's case-to-arm mapping
    bin/ssm diff FILE NAME --flow         # does ours COMPUTE what the original does (data-flow hashes, blind to
                                          # registers, order and layout): `same computation`, or each value one
                                          # side computes and the other not, first those computed a different
                                          # number of times (`original 2 x LOAD( (EAX + 0x200) ); ours 1`: it
                                          # re-reads the member where we keep a local), with the original's
                                          # address and our source line; below such a count a `reread:` line
                                          # names our local defined on that line, its uses and the `--shapes
                                          # reread` command.  Trust counts of member and array
                                          # reads (LOAD) and `only` lines; a count of arithmetic (`EAX +
                                          # 0x314`) says which address the source names once; `indirect call
                                          # arguments` and `unresolved referents` are set aside, not findings
    bin/ssm try FILE NAME ...             # compile variants and rank them; the source is not touched
    bin/ssm live FILE NAME                # what the compiler kept in which register after each statement
                                          # (bcc32 -S: temporaries included); read it before a register grid.
                                          # Heads it with each candidate's weight by the model (lessons/
                                          # registers.md) and the register it got; `slot:` lines name the
                                          # locals alive in their stack home; `inside:` a callee-saved register
                                          # a statement uses for a value no list names (an inline's argument,
                                          # a shared subexpression).  --sub OLD NEW, --variants F --pick L,
                                          # --with ALT: a variant's, file untouched (--text REV: an old version).
                                          # --against: per statement the original's register for each occupant
                                          # (`EBX = e [ours ECX]`).  Last, `scope labels:` (--scope: only it): the
                                          # labels of a block that declares (and a for header's), which the
                                          # scheduler never crosses, each with its construct; `!` where the
                                          # original's order crosses one (declare outside: unwrapblock, bodydecl,
                                          # forscope); `*` where a window it bounds is in another order (a
                                          # candidate: an emitted order looks the same; compile the form); `?`
                                          # (weak) where ours reordered what the original left as emitted
    bin/ssm diff FILE NAME --unscheduled  # also ours with the scheduler off for it (`#pragma option -O-S`), and
                                          # per hunk: emission (that order is ours's) or the scheduler
    bin/ssm alloc FILE NAME [--against]   # the allocator's own table, read out of bcc32 under a debugger: each
                                          # candidate's counted uses, priority, flags (addr = address taken),
                                          # register; the model's count and the original's register beside it.
                                          # --sub OLD NEW, --variants F --pick L, --with ALT:
                                          # a variant's, in every mode.  --solve: reorders the table in the
                                          # compiler's memory and says which priority change gives the original
                                          # ("self must outrank n: it is 2.00 short"): then find the source form
                                          # that adds those uses (reference/BCC32-ALLOCATOR.md has the weights);
                                          # --source --target 'self>n' (or --target-from-rewrite SPEC, after a
                                          # --rewrite proof): the weight-only rewrites COMBINED (no one of them
                                          # changes the code alone), chosen by the model, compiled; its "left:"
                                          # line is what no combination gives, in units: the OPEN line's words;
                                          # --table: the table in creation order (cN), the tie at the cut, the
                                          # weight chain of each candidate, PHANTOM entries (a definition never
                                          # read: weight, no code; a pad's source); --rewrite 'c13@25,-c56,-con,pad@4':
                                          # PROVE a target table by writing it in the compiler (scored as try;
                                          # --show N; pad@P is one entry more at P that takes no register and
                                          # is nothing else; `--rewrite -c41,-c42` works); --propose: that SPEC
                                          # from the frame and the pairing, the strong evidence and with the
                                          # single uses (a slot stored once, loaded once), both scored;
                                          # --cut (run it first on a table over 31): every entry inside the
                                          # cut out, pads, entries below it in, one batch, "ONE ENTRY FEWER /
                                          # MORE / A TIE"; then the pairs of locals to merge (one register
                                          # first, then into the heaviest entry; Int32/int/long are one type)
                                          # and GROUPS of three or more with their summed weight (samereg
                                          # writes each as one variable), which `--shapes samereg` takes first;
                                          # --ranges: live ranges, conflicts, constraints, why a register,
                                          # each statement's demand (registers needed, refused);
                                          # --text REV: an old version of the file (with --sub on top)
                                          # --solve --solve-budget 150: a large table (onRender: 1043 changes)
                                          # in minutes, the candidates whose register differs first.
                                          # --scratch: the scratch registers (a loaded member, a zero, a vtable
                                          # pointer) as the code generator requests them, in code order, with
                                          # the round, the source line and the original's register beside each;
                                          # the first request where they part and what the round says: a value
                                          # to name as a local, one request more or fewer, a restart,
                                          # or the same requests in another order around a callee-saved
                                          # restart (`T t = a - b;` against `T t = a; t -= b;`).
                                          # --frame: the stack frame bcc32 lays out, each home (why it is in
                                          # memory: address-taken, aggregate, float, evicted, BELOW THE CUT)
                                          # and expression temporary beside the original's offset; the first
                                          # slot where they part: "the original has a 4-byte home before X",
                                          # "ours has one record more: Z", "Y is an expression temporary in
                                          # the original and a home in ours", or "the frames agree"
    bin/ssm similar FILE NAME             # the matched functions whose original code is most like this one's,
                                          # with the longest shared run and the matched one's file and lines, then
                                          # every run of 8+ instructions shared with matched code and the lines
                                          # that made it: a twin's text, an inline's expansion (-n, --min-run);
                                          # a second ranking by callees, fields and constants, blind to registers
                                          # and order, finds the twin a run does not (--by runs|features|both);
                                          # --by flow: matched functions computing the same rare expressions,
                                          # with the lines there that compute them (an inline's expansion)
    bin/ssm target 0xVA [bytes]           # the original's code at an address
    bin/ssm data 0xVA [bytes]             # the original's data at an address
    bin/ssm data FILE                     # your file's data beside the original's: where the layout departs
    bin/ssm data FILE --why [ALTFILE]     # each literal and static of _DATA: the line and #include chain that
                                          # emitted it, the original's beside it, why the first difference is
    bin/ssm outline FILE                  # a file's items in order (functions, statics, macros, includes,
                                          # other) with lines, address and verdict; marks out-of-order ones;
                                          # --order: the `ssm move FILE FILE` commands that sort it
    bin/ssm outline FILE --emitted        # template instances and compiler-generated code the object emits;
                                          # last, the destructor question: a generated destructor the original
                                          # has no room for, an explicit empty `X::~X() {}` its neighbours leave
                                          # no room for (15 fixes added or removed one)
    bin/ssm outline FILE --placement      # only the items not at their place inside the module (--emitted: the
                                          # virtual segments among them; --json)
    bin/ssm map 0xLO 0xHI                 # what of ours sits in an address range, by file; unclaimed gaps,
                                          # series and unit ends (state/ + files changed since; --fresh: rescan)
    bin/ssm link [--no-stamp]             # the linked PE; its link-time fields get the original's values (--no-stamp: not)
    bin/ssm image FILE --why [--seg S]    # after `ssm link`: what the file's .text, _DATA, _BSS size differences are made of
    bin/ssm image --relocs [FILE]         # after `ssm link`: the relocation entries' order against the original's,
                                          # read with ilink32's rule: a function the original refers to through its
                                          # own symbol (a vtable override defined in the class body), one object or
                                          # one unit where we have two (reference/LINK.md, "The relocation table's order")
                                          # `tu` and `outline` also print a `placement:` line (no link needed): functions
                                          # the original has at another point INSIDE the module: `order` (a .cpp
                                          # function: `ssm move`), `outline` (the original has it as an inline in the
                                          # class body: define it there), `inline` (the reverse: define it in the .cpp
                                          # where named), `vorder` (template instances: their class's first
                                          # instantiation, the include order); `outline FILE` lists each with its fix;
                                          # `ssm image --functions [FILE]` is the same over the link
                                          # (reference/LINK.md)
    bin/ssm move SRC DEST NAME...         # whole functions to another file (SRC = DEST: within it), at their
                                          # place in address order; NAME, 0xVA or LO-HI; --with HELPER...,
                                          # --after NAME|0xVA, --at-end, --dry-run
    bin/ssm scan --quick                  # seconds: the files you changed, each alone against the last state; it
                                          # sees a series or _STCON0_ that no longer places (so does `tu`: GONE),
                                          # not an untouched file whose calls now point at something moved
    bin/ssm scan --check --base HEAD      # at the end: everything, against where you started; writes nothing
                                          # (--out DIR also writes the would-be state/ files to DIR)

`ssm tu` lists only what is not MATCH; `--all` lists everything. `ssm next` ranks by size, so run
`ssm diff --summary` on each open function first to see how close it is. `ssm diff` prints
what you need without `| head`: ask for more with `--hunks N`.

**Try, do not edit-and-revert.** `ssm try` takes alternatives for pieces of text and reports each
variant's score, in parallel, from copies:

    bin/ssm try FILE NAME --sub "x += 1.0f" "x = x + 1.0f"            # one variant (`\n` in NEW, outside
                                                                      # quotes: a newline)
    bin/ssm try FILE NAME --alt "Int32 n" "UInt32 n" "int n" \
                          --alt "p->x" "pos.x" --within 212-260       # a grid: every combination of
                                                                      # one choice per --alt, in those lines
    bin/ssm try FILE NAME --variants v.txt       # multi-line text; a block may list alternatives:
                                                 #   == label / <<<< old ==== new |||| new2 >>>>
                                                 # (several --variants: all blocks; a shared label is `v.txt:label`)
    bin/ssm try FILE NAME --permute 212-216      # every order of those lines (2 to 6 statements)
    bin/ssm try FILE NAME --variants v.txt --apply "label"            # write the one you want (a grid's
                                                 # variant is "label ab"; each `==` block is one variant:
                                                 # --combine also tries them together; a block that
                                                 # compiles only with another, a definition and its
                                                 # use, is listed on one `needs another block` line)
    bin/ssm try FILE NAME ... --show N [--layout] [--hunks K]        # also print variant N's diff (the
                                                 # ranking's # column), as `ssm diff` does; nothing applied
    bin/ssm try FILE NAME ... --live N           # also print variant N's `ssm live` listing
    bin/ssm try FILE NAME --with alt1.cpp --with alt2.cpp             # whole alternative versions of
                                                 # the file, for a rewrite no substitution expresses:
                                                 # produce the candidate any way you like, then score it
    bin/ssm try FILE NAME --each 'REGEX' 'REPL'  # the rewrite at each place it matches, one at a time
    bin/ssm try FILE NAME --shapes               # the function's equivalent forms, generated: if chains
                                                 # (continue runs, || joins, && gates, nested ifs, !( || )),
                                                 # early returns, ternaries, struct copies and set(),
                                                 # compound ops, shared loop variables, declaration places
                                                 # and order (C style at the top, split in place), cached
                                                 # expressions, Int32/int, chains of returns as one ?:,
                                                 # while/for( ;; ) and break placement, size()/empty(),
                                                 # a walking pointer/an index, `( x = e ) == 0` in the
                                                 # condition; and the kinds of reference/SWEEP-TECHNIQUES.md
                                                 # (onceuse, swapstmt, splitasgn, commute, chainasgn,
                                                 # splitvar, mergevar, movetouse, callternary, retvar,
                                                 # elsereturn, paramcopy, derefhoist, scopeblock,
                                                 # constlocal, reversecond, caseblock, tailjoin,
                                                 # inlineapply, addrinline, loophoist, expandpartial,
                                                 # returnbreak, boolset, addrindex, preinc, negate,
                                                 # demorgan, switchchain (a small switch against an
                                                 # if chain, an empty case arm), forwhile (each loop
                                                 # in its for, while, do, tail-break and head-break
                                                 # forms: a do body weighs x1, a for body x4, a loop
                                                 # holding a break keeps its if unfolded), namedstring (a literal against
                                                 # a local naming it), boollocal (an int read only as
                                                 # a truth value against bool), shadowdecl (`x = e;` in
                                                 # a loop, x declared outside, as `T x = e;`), callargs
                                                 # (two or more once-used locals inlined together into
                                                 # the one call they are arguments of), condternary
                                                 # (`bool s; if( c ) s = A; else s = B; if( s && D )`
                                                 # as `if( ( c ? A : B ) && D )`), namedtemp (`f( T( a ),
                                                 # e )` against `T name( a ); f( name, e );`), retlocal
                                                 # (a same-file inline's `return T( a );` against `T r(
                                                 # a ); return r;`: an edit above the function),
                                                 # sharedcounter (two loops' counters as one `Int32 i;`
                                                 # above both, a helper declared in two loop bodies
                                                 # as one; and back), splitcounter (`int i;` .. `for(
                                                 # i = 0 ..)` -> the loop's own `for( int i = 0 ..)`, the
                                                 # declaration after it), ifchain also turns `if( !a ) {
                                                 # if( !b ) continue; if( c ) continue; }` into `if( a
                                                 # || ( b && !c ) ) { rest }` and back, compound also
                                                 # `x += e` into `x = e + x` (+ and * only), casesink
                                                 # (the work after a switch in a loop into the one
                                                 # arm that breaks, `default: continue;` dropped; and
                                                 # back), getterlocal (a getter a ?: calls twice as a
                                                 # pointer local), earlyret also inside the function's
                                                 # last arm and before a closing `return K;`, addrtemp
                                                 # (`T p( a ); f( &p );` against `f( &T( a ) );`, and
                                                 # back), readlocal (`m->f = o->g;` -> `T g = o->g;
                                                 # m->f = g;`, a call's argument, both arguments, a
                                                 # compared operand; the first 24 sites), chainsplit
                                                 # (`a->b()->c` split at `T *b = a->b();`, and joined
                                                 # back), asgncond (also `T *x; if( ( x = e ) != 0 )`
                                                 # -> `T *x = e; if( x )`), ctorinit (a constructor's
                                                 # leading member stores against its initialiser
                                                 # list), deadreturn (`return (true); return
                                                 # (false);`), zeroinit (`T x;` against a dead `T x =
                                                 # 0;` / `= NULL` / `= false`; a body's `T x = e;` as
                                                 # `T x = 0;` before the loop and `x = e;`, with the
                                                 # loop's last `if( a ) {..}` as `if( !a ) continue;
                                                 # else {..}`), elsereturn also `if( c ) continue;
                                                 # rest` -> `.. else { rest }` (the rest after a bare
                                                 # continue weighs half, the else whole), pointerwalk (`T *p = &a[ k ];` .. `*p`, `p++`
                                                 # beside the counter against `a[ i + k ]`; the for
                                                 # header's pointers; a while or do loop), shiftmul
                                                 # (`x + x` against `x * 2`; `( h + 4 ) * 2` against
                                                 # `<< 1`), predlocal (`bool v = p->pred(); if( v )`),
                                                 # readlocal's call object (`T *m = x->member;
                                                 # m->f();`), resultlocal (`T *r = (T *) f( p ); p =
                                                 # r;`), fieldlocal (`UInt8 v = ( a == b ); o->f =
                                                 # v;`), calllocal (`Int32 length = strlen( buf );
                                                 # .. length - 1`: a call's result in arithmetic
                                                 # named; a call compared in an if, `server = f(); if(
                                                 # server != g() ..`, one top local for every if
                                                 # comparing it; a call argument, `{ T *m = g();
                                                 # f( m ); }`; the names are the tool's), floatrecip (`x / K` against `x * ( 1.0f /
                                                 # K )`), floatassoc (`x * a * b` against `x * ( a *
                                                 # b )`), structcopy's corners (`q = r.lowerR;`
                                                 # against `q.set( r.right(), r.bottom() )`), gatenest
                                                 # (`if( a && z ) {..}` -> `if( a ) { if( z ) {..} }`),
                                                 # earlyblock (`if( c ) return; rest` -> `if( !c ) {
                                                 # rest } return;` in a case arm), chainsplit back at a
                                                 # cast, ctorargs (`Point2F p( f(), g() )`), declswap,
                                                 # accessortemp (`( (T *) f() )->getM()`), forscope
                                                 # (`for( int i = 0; ..)` against `int i; for( i = 0; ..)`:
                                                 # the for's scope labels stop the scheduler; `T *p = a,
                                                 # *q = b` and pointer iterators too), unwrapblock (a
                                                 # bare `{ T x; .. }` block's contents in the enclosing
                                                 # scope, a clashing later name `x2`: rename it), wrapblock
                                                 # (declarations and their uses in a bare block), bodydecl
                                                 # (a declaring if/loop body's `T *p = e;` -> `T *p;` at
                                                 # the function's top and `p = e;`; and back), declmove
                                                 # (one declaration moved anywhere in its run), incuse
                                                 # (`a * ( n + 1 )`, n dead after, against `n++;` before:
                                                 # one scratch request fewer), reread
                                                 # (`T *t; if( ( t = type ) != 0 ) .. t->x` -> `if( type )
                                                 # .. type->x`: a local holding a member read, the
                                                 # member read again at each use, the read first in a +;
                                                 # Reactor::capacity; also `T *d = &p->m;` and `T &d =
                                                 # p->m;`, unsafe only with the base assigned between,
                                                 # and `if( !A ) continue; if( B )` reading it joined
                                                 # as `if( A && B )`), samereg (two locals of one type
                                                 # whose lives are apart, any names, as the first one;
                                                 # a reference as a pointer; `alloc --cut`'s pairs
                                                 # first; two bare counters `Int32 i; int k;` whose
                                                 # loops interleave, k, i, k, i, as one, judged by the
                                                 # loops that set them, a nested pair refused;
                                                 # splitcounter gives the reverse), getteruse (`T *p =
                                                 # s->getM(); p->f( .. );` -> `s->getM()->f( .. );`, the
                                                 # local kept for its later uses: the original loads
                                                 # the getter's result to a scratch register and copies
                                                 # it, `mov edx,[eax+N]; mov edi,edx`), deaddef (`T
                                                 # unused = param;` after the parameter's last read:
                                                 # a definition nothing reads emits no code and
                                                 # counts as a use, so the parameter stays in its
                                                 # stack home, `mov [ebp-4],edx` .. `mov ebx,[ebp-4]`;
                                                 # a hit says where the original has a local it never
                                                 # reads, the twin what it computed: repack's `Int32
                                                 # count = last - first + 1;`), boolcmp (`if( !p->f( ..
                                                 # ) )` against `if( p->f( .. ) == false )`, a bool's
                                                 # `if( flag )` against `if( flag == true )`, one operand
                                                 # of the condition at a time: `cmp bl,1` against `test
                                                 # bl,bl`, and other scratch registers after a call), ...:
                                                 # INERT, by name only: compoundint, mulfold (integer
                                                 # `+=` forms, `x * 2` / `x << 1`, constant factors:
                                                 # bcc32 folds them alike);
                                                 # `ssm try --shapes x` lists them all; `register` is
                                                 # no kind: bcc32 ignores it);
                                                 # `all,cacheunsafe,swapunsafe,guardpullunsafe,
                                                 # getterlocalunsafe,decrcmpunsafe,rereadunsafe,
                                                 # forwhileunsafe` adds rewrites whose
                                                 # meaning a person checks (each label says what;
                                                 # guardpullunsafe pulls the statements after `if( c )
                                                 # x = k;` into its arm; getterlocalunsafe: a getter
                                                 # that is no plain member read, or two getter locals
                                                 # before both uses; decrcmpunsafe: `x < 1` against
                                                 # `x - 1 < 0`, equal unless x is INT_MIN; rereadunsafe:
                                                 # a reread with a call or store between the reads;
                                                 # forwhileunsafe: a do or tail-break form that assumes
                                                 # the loop runs at least once);
                                                 # locators (emptyblock, addrderef) are never source;
                                                 # --shapes ifchain,ternary for some kinds; --depth 2: the
                                                 # best ones in pairs; --climb: search them (the rewrites
                                                 # on the differing lines first, stops at a MATCH, prints
                                                 # the minimal chain, labelled `locator:` when a step's rise
                                                 # comes with instructions it adds at its own lines: the
                                                 # gain is elsewhere, never keep it; --chain-out F writes it, and
                                                 # `--variants F --apply min` applies it); --beam 3: keep
                                                 # three bodies a step, even one that only lowers the
                                                 # `dist` column (graded: a register-only difference costs
                                                 # less than an extra instruction, a branch of the inverse
                                                 # condition more); a rise of the layout column alone is
                                                 # no step when the length moves away from the original's
                                                 # or `dist` does not fall; --walks N, --occupancy,
                                                 # --budget N; `--apply climb` writes the best; --text REV:
                                                 # of an old version
    bin/ssm try FILE NAME --probe                # `(void) x;` per variable, at the function's end and
                                                 # after x's first and last mention, and `(void) &x;`
                                                 # after each declaration and at the top for each pointer
                                                 # or scalar parameter (--probe-address: only those; a
                                                 # `const T &` parameter gets a note instead: nothing marks
                                                 # it, try the pointer form `const T *p` by hand):
                                                 # a rise says the original takes x's address or binds a
                                                 # reference to it (a locator, never applied; try `( x =
                                                 # e ) == 0` first); a `(void) x;` that helps (loop and
                                                 # block variables are tried too) is a variable the
                                                 # original uses once more than you do
    bin/ssm try FILE NAME --probe-accessor       # each `p->m` read, `p->m = e;` store and `p->v[ i ]`
                                                 # read of another object's member (the first 30) through
                                                 # an injected one-line member inline: a rise says the
                                                 # original went through an accessor there (its parameter
                                                 # or result is a candidate: the scratch round moves);
                                                 # it names the class's own (`getTeam()`: use it) or says
                                                 # there is none (look in Tribes); also each call with
                                                 # arguments on another object (`rec.f( a, b )`, `( &rec
                                                 # )->f( .. )`, `p->f( .. )`; the first 30) through an
                                                 # inline of the object's class taking the arguments
                                                 # by value: a rise says the original calls a wrapper
                                                 # there, whose constants may be inside it (`Damage::
                                                 # applyAmount( entry, amount )`); never applied

OLD must occur once in the file, or once in the named function's lines (`--within FIRST-LAST` sets other lines;
with `--shapes`, and `--climb`, it keeps only the rewrites that change nothing outside those lines),
trailing `// 0x..` comments and blanks included (`\n` in --sub/--alt reads as a line break; when OLD is not there the
message names the nearest text and the first character that differs). Do not generate variants with your own scripts
or copy source files aside: a grid does it.

A file listed under `ssm.json`'s `after` is compiled after its predecessor in one bcc32 run, by every
command (`tu` and `try` say so); workers do not add pairs (reference/BCC32-ALLOCATOR.md, "The `after` key").

Edit source with the Edit tool. A one-line substitution may go through `sed -i 's|old|new|' FILE`
with the compile in the same command; nothing longer, and no inline Python: an edit you cannot
read back in the command is an edit nobody reviewed. Run `git diff --stat` before each commit and
check it is what you meant. Do not copy files aside as backups: commit instead. The one use for a
copy is a candidate for `ssm try --with`.

Moving whole functions from one file to another (regrouping units) goes through `bin/ssm move SRC
DEST NAME...` (or `LO-HI` addresses): it carries each function with its comment block, `//@`
marker, `// OPEN:` line and `#pragma` pair, byte for byte, to its place in address order in DEST,
compiles both files, and prints what changed (verdicts, `GONE` addresses, data, the string pool's
order) and which of SRC's statics, `#define`s and types the moved text uses, as a `--with` list:
`--with NAME...` carries those too (copied when SRC still uses them). It also names the include
lines and configuration `#define`s of SRC that DEST lacks and the moved text may need, and where a
static table it uses sits in the original. Includes and declarations you add by hand. `--dry-run`
shows the plan first. `ssm move FILE FILE NAME` reorders within a file; `ssm outline FILE --order`
prints the commands that put it in address order. Do not write your own move script.

Ghidra (read only; if the daemon is down, carry on and say so in your report):

    python3 <starsiege-rebuild>/tools/ghidra_live.py decompile 0xVA   # also name-at, function-at, xrefs-to

The same studio's next game is on this machine as source, and it is the best guide to how they
wrote things (read only; it is a later version, so the bytes decide, not the text):

    <tribes>/darkstar/        # the engine: Sim, SimGui, Ts3, Core, Ml, console, ...
    <tribes>/program/code/    # Tribes' game code: the counterpart of src/game/code

Before inventing a helper, a loop form or a class, grep there for how they did the same job: set
iteration is `for( SimSet::iterator itr = set->begin(); itr != set->end(); itr++ )`, an unused
parameter is a bare `argc;`, console callbacks, `packUpdate`/`unpackUpdate` pairs, plugins and
delegates all have close relatives there.

A tag number without a name: `python3 <starsiege-rebuild>/tools/tag_lookup.py NUMBER` gives the
original's `IDxxx_` name; add it to `ssTags.h` and use it.

Use Ghidra when there is no source to start from (an unclaimed address, a missing override), to find
what an unknown callee is, or to see who refers to an address. For a function that already has
source, `ssm diff` is faster and is the judge: Ghidra's names and types are guesses, the bytes are
not. Never use the `ghidra-rpc` command and never write to the Ghidra project.

## Done means MATCH

- `DIFF`: read the diff. Extra or missing instructions mean the logic or a type is wrong. The same
  instructions in another order or other registers mean the source shape is wrong: try the form a
  programmer would naturally write.
- `REF`: your bytes match but you call or reference the wrong thing. The verdict names it.
- `LOST`: put `//@ 0xVA` in the comment above the definition. `ssm next --module <file>` says
  what is known: work on the ones marked `real` and leave the rest until a matched caller gives
  them an address.
- `EXTRA`: the original has no such function. `ssm next` prints why. Check the reason, then remove
  it or fold it into its callers; if the callers then differ, the helper was the wrong shape.

## Lessons

`lessons/` holds what earlier workers found, by topic, each entry keyed by what the diff shows.
**Before spending time on a difference, grep for it:**

    grep -rn "fstp st(0)" lessons/

Run `bin/ssm lesson` when you start and again when you are stuck: it prints what workers running
now have found. Add a line with `bin/ssm lesson '<text>'` (single quotes: the shell runs backticks inside double
quotes) whenever a function reaching MATCH
confirms something that is not there yet (`lessons/README.md` has the format; never add it here).
Grep again each time a new difference stops you, not only at the start. The ten that pay most often:

1. A twin (Tank/Herc/Flyer) or a Tribes counterpart (`fearGui*`, the engine) exists: diff its *text*
   line by line and copy what differs before reading any hunk (`lessons/structure.md`).
2. Hand-written arithmetic, field stores or an event built by hand is usually an engine or class
   inline; a by-value copy before a call is an inline's parameter (`lessons/inlines.md`).
3. A free function over an object (`self`, `vehicle`, a `void *` record) is a member of that class;
   a static inline over it copies the pointer where a member does not (`lessons/structure.md`).
4. Fix the frame before the instructions: draw the original's slots, then arrays, declaration
   order, inline temporaries; the register cap is per function (`lessons/frames.md`).
5. A local the original lacks (read once, cached pointer, `bool` for a predicate) or one it has (a
   named argument, a reference): add or remove it before chasing registers (`lessons/registers.md`).
6. Control shape: `&&` against nested `if`s, `||` joins and `continue` chains, early returns and
   dead `jmp`s for `else`, ternaries, `switch` arm order (`lessons/control-flow.md`).
7. Types: `bool` against `UInt8` (`movsx; cmp 1; sbb; neg`), `int` against `Int32`, a typed member
   for a `void *` or a view struct, a float literal for a bit pattern (`lessons/types.md`).
8. Struct copies and temporaries: a whole-point copy, `p.set(...)` against `p = T(...)`, a temporary
   in the argument list against a named local, `rep movs` for an assignment (`lessons/inlines.md`).
9. Constants and the pool: write the division, not a decimal; dead `= 0.0f` initialisers; include
   order sets `.sae .dtb .dtf`; header constants land in `_DATA` (`lessons/data.md`, `lessons/units.md`).
10. REF means data or structure (the unit, a static, a literal), not the code; a form that only a
    contortion matches is not the original's: leave it DIFF (`lessons/units.md`, `lessons/registers.md`).

A lesson that is a mechanical rewrite belongs in `lessons/rules.tsv` as well (name, regex,
replacement): `bin/ssm sweep NAME` then tries it at every site in every function that does not
match yet, tree-wide, and `--apply` writes the ones that help. Say so in your report when you find
one; the coordinator runs the sweeps.

## Scope

- You may edit shared headers and the other files a header change forces. Afterwards run
  `ssm scan --check --base HEAD` and compare the functions it lists: a function elsewhere can get
  worse without any verdict changing.
- Leave alone, and note in your report: helpers the original does not have but other files call,
  functions that sit in the wrong file (their address is far from the file's others), and
  `_STCON0_`/`_STDES0_` (compiler-generated; they follow the file's statics).
- **"Only register allocation is left" is a claim to test, not a finding.** Of eight functions
  left with those words, five matched on a second pass, each from a source shape (where a local is
  declared, an index against a walking pointer, a missing inline). Before you write it, run a grid
  or a permutation over the statements that differ, and say in the `OPEN:` line what you ran.
  When two registers are swapped, run `ssm try FILE NAME --probe` first. If `(void) x;` matches,
  the original uses `x` once more than you do, and the probe tells you which variable, not what
  to write. The hits explained so far were all one of these; try each before anything else:
  (a) control shape: `if( a && b )` against nested `if`s; two consecutive `if( .. ) continue;`
  tests joined with `||`; a `continue;` chain against `if( x ) {...} else if( c ) {...}`; a
  `break;` after the last `case`. These change the weights with no change in code.
  (b) `x` is `self`, `vehicle`, a `void *task` or another object passed first to a free function:
  the function is a member of that class (update the callers).
  (c) `x` is a cached pointer or copy: the original re-reads the expression, through the engine or
  class inline (`Sfx::Manager::find( manager )`, `PlayerManager::get( manager )`, `getManager()`);
  or `x` feeds one cast or call and does not exist as a local at all.
  (d) `x` is assigned in an `if`/`else`: a ternary initialiser (`T x = p ? f( p ) : k;`); or the
  reverse.
  (e) `x` is a `void *` member or parameter whose real type is known: type it.
  (f) hand-written code beside `x` that an engine or class inline does (the unit's matched
  functions show which: `m_dot`, `m_dist`, `getRow`, `engineRate`, `normalize`).
  (g) position: move the `(void) x;` before and after each call: if only "after" works the
  original keeps `x` alive past that call.
  Asserts are compiled out and never explain a hit. A `(void) x;` is kept only in a function it
  brings to MATCH, with a comment naming which of (a) to (g) were ruled out, and listed in your
  report; never `(void) this;`; never in a function that still does not match.
- When you stop on a function that is still DIFF, leave one comment line above it:
  `// OPEN: <what still differs>; tried: <forms that did not help>`. The next worker starts there
  instead of repeating you. Remove the line when the function matches.

## Style is part of done

- Objects through their real class, fields by name, virtual calls as virtual calls.
- Real parameter and member types. Casts only where the original would have one.
- Named constants for values that mean something.
- No offset arithmetic, `void *` receivers, view structs, unions, `goto` mirroring jumps, `asm`,
  or names built from addresses.
- No compile-time layout assertions (`typedef char XLayoutCheck[ ( offsetof( .. ) == 0x20 ) ? 1 : -1 ];`,
  `sizeof` checks, `*_OFFSETOF` helper macros): the matched functions are the check. They were
  removed tree-wide on 2026-11-25; do not add new ones, even temporarily.
- If only a contorted form matches, leave the function `DIFF` with its `OPEN:` line. Do not commit
  the contortion.

## Limits

- Edit `src/` only, and commit `src/` only: `state/` is written when your branch is merged, so do
  not run a scan that writes it and do not commit it. Commit often, when `ssm tu` shows your file
  no worse. Finish with `bin/ssm scan --check --base <the commit you started from>`: it must show
  no regression.
- Scratch files (variants for `ssm try`, notes) go in the scratch directory your session gives
  you, in the subdirectory named after your worktree directory (`basename "$(pwd)"`: unique to
  you; other workers share the parent). Write them with the Write tool. Never name that directory
  in the same command as `git`.
- **One plain command per call, run from your checkout's root.** The harness refuses a command it
  cannot prove stays inside your worktree, and it gives up on anything compound that involves
  `git`: no `cd <path> &&` prefix (you are already there), no `;`, `&&`, pipes, `$(...)`, shell
  variables or heredocs around a `git` command, and no `git -C`. `git add -A`, `git commit -m "..."`
  and `git diff --stat` on their own always pass. For several lines of Python, write a file in
  your scratch directory and run it; do not pass it inline.
- A command that takes more than ten minutes cannot run in the foreground: start it in the
  background and wait for the notification that it finished. No `sleep` loops, no polling of its
  output file, and never `pgrep -f` for your own command: the loop matches itself and never ends.
- Do not add tools, tables or notes other than the above. If the matcher is wrong, say so.
