# Every `ssm` command

The full listing, every option, moved here from `README.md` (which keeps the everyday ones).
`AGENTS.md`, "Your loop", has the same commands written for someone working on `src/`.

    bin/ssm scan                                  # build everything, verify, write state/  (~60 s cold, ~25 s warm)
    bin/ssm next -n 20                            # what is open
    bin/ssm tu src/game/code/turret.cpp           # one file: verdict per function  (~1 s)
    bin/ssm diff src/game/code/turret.cpp addOwner   # original vs ours, by instruction
    bin/ssm target 0x00448270 120                 # the original's code at an address
    bin/ssm data 0x00719fc8 24                    # the original's data at an address
    bin/ssm data src/game/code/tank.cpp --why     # each literal and static of a file's _DATA: origin, include chain, the original's
    bin/ssm diff FILE NAME --layout | --arms | --summary   # layout-blind diff, per switch arm, score only
    bin/ssm try FILE NAME --alt OLD NEW1 NEW2     # compile variants of a function (pairs, grids, orders) and rank them
    bin/ssm try FILE NAME --shapes [--climb]      # its equivalent source forms (if chains, early returns, ternaries,
                                                  # struct copies, compound ops, loop variables, declarations,
                                                  # cached expressions, Int32/int, return chains, loop forms,
                                                  # size()/empty(), walking pointers, assignments in conditions,
                                                  # and reference/SWEEP-TECHNIQUES.md's kinds A: locals inlined
                                                  # or named, statement order and moves, splits and chains of
                                                  # assignments, operand order, split/merged variables, call
                                                  # ?: against if/else, result variables, else after return,
                                                  # parameter copies, scopes, literals in locals, arms swapped,
                                                  # case breaks, shared tails, header inlines applied, &a->b
                                                  # in place, loop declarations hoisted, the small
                                                  # spellings; a small switch against an if chain, a for
                                                  # against its while, a literal against a named local,
                                                  # an int flag against bool, a loop's assignment to an
                                                  # outer variable as a fresh declaration, the once-used
                                                  # arguments of one call inlined together, a flag's ?:
                                                  # in the if that reads it, a temporary argument against
                                                  # a named local, a same-file inline's returned temporary
                                                  # against a named local (callargs, condternary,
                                                  # namedtemp, retlocal), one counter for two loops
                                                  # and one helper for two loop bodies (sharedcounter),
                                                  # a function's counter as one loop's own (splitcounter),
                                                  # a nest of continue tests against one gate (ifchain),
                                                  # `x += e` against `x = e + x` (compound), the work
                                                  # after a switch in a loop in the one arm that breaks
                                                  # (casesink), a getter a ?: calls twice as a pointer
                                                  # local (getterlocal), an early return inside the
                                                  # function's last arm (earlyret), a local passed once
                                                  # as `&name` against `&T( args )` in the call (addrtemp),
                                                  # a member or element read for a store, a call's
                                                  # argument or a compare named as a local just before
                                                  # (readlocal), a call chain split at an intermediate
                                                  # pointer local typed from the callee, and joined
                                                  # (chainsplit); a constructor's leading member stores
                                                  # against its initialiser list (ctorinit), a dead
                                                  # `return K;` after the last (deadreturn), `T x;` against
                                                  # `T x = 0;` for a local assigned before it is read,
                                                  # a body's `T x = e;` hoisted as `T x = 0;` + `x = e;`
                                                  # (zeroinit), a pointer stepped beside a counter against
                                                  # `a[ i + k ]` (pointerwalk: `&a[ k ]` starts, the for
                                                  # header's pointers, a while or do with `i++; p++;`),
                                                  # `x + x` against `x * 2` and `( h + 4 ) * 2` against
                                                  # `<< 1` (shiftmul), `bool v = p->pred(); if( v )` for
                                                  # an inline predicate (predlocal); a call's object
                                                  # named (readlocal), `p = f( p )` through a local
                                                  # (resultlocal), a comparison stored to a field
                                                  # through a local of its type (fieldlocal); a call's
                                                  # result in arithmetic named (calllocal: `Int32 length
                                                  # = strlen( buf ); for( Int32 i = length - 1; ..`;
                                                  # also a call compared in an if, named in place, at
                                                  # the top, or ONE top local for every if comparing
                                                  # it, `server = SimGame::get()->getManager( .. ); if(
                                                  # server != ..`, and a call passed as an argument,
                                                  # `{ T *m = getManager(); Play( m, .. ); }`),
                                                  # float `x / K` against `x * ( 1.0f / K )` (floatrecip)
                                                  # and `x * a * b` against `x * ( a * b )` (floatassoc),
                                                  # a RectI's corner against set() of its accessors
                                                  # (structcopy: `q = r.lowerR;`); the last test of
                                                  # an && as an if of its own (gatenest), `if( c )
                                                  # return; rest` against `if( !c ) { rest } return;`
                                                  # in a case arm (earlyblock), a chain split back at a
                                                  # cast (chainsplit), constructor arguments named or
                                                  # in place (ctorargs), adjacent declarations swapped
                                                  # (declswap), an inline accessor on the expression
                                                  # instead of a named pointer (accessortemp), a for-init
                                                  # declaration hoisted before the loop (forscope: its scope
                                                  # labels stop the scheduler; lists and pointer iterators too),
                                                  # a bare declaring block unwrapped, clashing names `x2`
                                                  # (unwrapblock), declarations and their uses wrapped in a
                                                  # block (wrapblock), a declaring body's declarations at the
                                                  # function's top, assigned in place, and back (bodydecl),
                                                  # one declaration moved within its run (declmove),
                                                  # a local holding a member read replaced by the member
                                                  # read again at each use, `if( ( t = type ) != 0 )` ->
                                                  # `if( type )`, the read first in a + (reread; also
                                                  # `T *d = &p->m;` and `T &d = p->m;`, only the base
                                                  # assigned between making it unsafe, and two tests
                                                  # reading it joined: `if( !A ) continue; if( B )` ->
                                                  # `if( A && B )`); two locals of one type whose lives
                                                  # are apart as one variable (samereg; `alloc --cut`'s
                                                  # pairs first; two bare counters `Int32 i; int k;`
                                                  # judged by the loops that set them, interleaving
                                                  # k, i, k, i as apart, nested refused; splitcounter
                                                  # the reverse, `T i;` as `T i; T k;`); a getter
                                                  # local's first use, opening the next statement,
                                                  # through the getter again, the local kept
                                                  # (getteruse: `T *p = s->getM(); s->getM()->f();`);
                                                  # a parameter read once more by a definition
                                                  # nothing reads, after its last read (deaddef:
                                                  # `Int32 count = last - first + 1;`, no code, the
                                                  # parameter keeps its stack home); `!e` against
                                                  # `e == false` and a bool's `e` against `e == true`,
                                                  # per operand of a condition (boolcmp);
                                                  # `shapes.UNSAFE` (guardpullunsafe: statements after a
                                                  # clamp pulled into its arm; getterlocalunsafe;
                                                  # decrcmpunsafe: `x < 1` against `x - 1 < 0`;
                                                  # rereadunsafe: a call or store between the reads;
                                                  # forwhileunsafe: a loop's first- and last-tested forms
                                                  # where the first test is not provably true),
                                                  # `INERT` (compoundint, mulfold: integer forms bcc32
                                                  # folds alike) and `LOCATORS` by name),
                                                  # generated and ranked; --climb searches them (ssm/search.py: lazy,
                                                  # learned kind order, the differing lines first, stops at the first
                                                  # MATCH; --beam K, --walks N, --metropolis T, --occupancy, --seed,
                                                  # --budget N, --patience N; prints and writes (--chain-out) the
                                                  # minimal chain; a rise whose rewrite adds instructions at its own
                                                  # lines is labelled `locator:`); --probe-address: `(void) &x;` per local and parameter, the address locator (a reference
                                                  # parameter: a note, the pointer form to try);
                                                  # --probe-accessor: each read, store or element read of another
                                                  # object's member through an injected one-line member inline (the
                                                  # first 30 sites): a rise says the original went through the
                                                  # class's inline (`setWatchedVehicle`), named when the class has it;
                                                  # and each call with arguments on another object through an inline
                                                  # of its class taking them by value (the first 30 calls)
    bin/ssm diff FILE NAME --unscheduled          # also ours with `#pragma option -O-S` above it (the scheduler off), and
                                                  # each hunk read with it: emission or the scheduler
    bin/ssm diff FILE NAME --class                # what kind of difference: the wall (calls, branches, registers, spills,
                                                  # referents, order), an effective match (renaming, operand swaps, moved
                                                  # instructions), the computations, the jump tables' case-to-arm mapping
    bin/ssm next --classes [OUT.tsv]              # that for every open function: totals, the allocation-only ones
    bin/ssm diff FILE NAME --flow                 # does ours COMPUTE what the original computes (BSim's hashes by
                                                  # `kuna signatures`, ours signed at the original's address, both
                                                  # sides under every function's exact Borland prototype): `same
                                                  # computation`, or the values one side computes and the other does
                                                  # not or a different number of times, with addresses and our lines;
                                                  # features over a symbol with no original address set aside
    bin/ssm next --flow [OUT.tsv]                 # that for every open DIFF function, with the top three differences;
                                                  # `reread`/`reread_locals`: members the original reads more often
                                                  # than ours / of them those a local of ours holds (the `reread:`
                                                  # line `diff --flow` prints under such a count), ranked last
    bin/ssm similar FILE NAME --by flow           # matched functions computing the same rare expressions, and the
                                                  # source lines that compute them there
    bin/ssm live FILE NAME                        # the compiler's own account of which variable or temporary sits in which register,
                                                  # who is in a stack slot, the model's weights; --sub/--variants/--with: of a
                                                  # variant (--text REV: an old version); --against: the original's
                                                  # register beside each; try --live N; `scope labels:` (--scope: only
                                                  # it): each label no jump targets (a declaring block's or for header's
                                                  # edge: the scheduler crosses none), its construct, and where the
                                                  # original's order crosses it (`!`) or a window it bounds is in
                                                  # another order (`*`, a candidate)
    bin/ssm alloc FILE NAME [--against] [--solve] # bcc32's own register-candidate table (under winedbg's gdb): counts,
                                                  # priorities, flags, registers (every mode of a variant: --sub, --variants
                                                  # F --pick L, --with, --text REV); --solve: the priority change that
                                                  # gives the original's bytes, found by rewriting the table in memory;
                                                  # --source --target 'x>y,z<@3,-w,+1@30' | --target-from-rewrite
                                                  # SPEC (or --solve --source: its answer): combinations of the
                                                  # weight-only rewrites (elsebreak, elsereturn, earlyblock, zeroinit,
                                                  # forwhile, mergevar, movetouse, ..) scored by the live model, no
                                                  # compile (ssm/wsolve.py), the best --compile K compiled, then rounds
                                                  # adding one rewrite to the best; --depth N, --chain-out F; "left:"
                                                  # says what no combination gives, in units (--source-rewrites: the
                                                  # one-rewrite search before it)
                                                  # --table: the table in creation order (cN, loop pass / list /
                                                  # counting), the tie group the cut falls in, a full table's
                                                  # records with no entry, each candidate's weight chain, the
                                                  # PHANTOM entries (counted, a dead definition: no code);
                                                  # --rewrite 'c13@25,c40@30,-c56,-con' (names, cN, cN@P, -x,
                                                  # pad@P: one entry more at P, no register, no record, the cut
                                                  # one lower; a SPEC may start with `-`): a target table written
                                                  # in the compiler and scored (--show N); --propose: the SPEC the
                                                  # original's homes and registers ask for, from two paired uses
                                                  # and, weaker, a home stored once and loaded once, each scored
                                                  # (outs that are the last above the cut as pads); --cut: every
                                                  # entry inside the cut out, pads, the entries below it in, one
                                                  # batch: ONE ENTRY FEWER / MORE / A TIE; and the merge candidates
                                                  # (one type, Int32/int/long alike, lives apart, one register first,
                                                  # the heaviest entry first; groups of three or more with their
                                                  # summed weight, samereg's N-way variants), written as hints
                                                  # for samereg; --ranges: live ranges,
                                                  # conflicts, constraints, the colouring re-run and why the
                                                  # first differing register is what it is, each statement's
                                                  # demand (registers its tree needs, those it refuses); --text REV
                                                  # --solve-budget N: the candidates whose register differs from
                                                  # the original's first, at most N compiles, best so far printed;
                                                  # --scratch: the scratch registers' requests (0x412464, -O-S) in
                                                  # code order beside the original's registers, and the first where
                                                  # they part, in the round's words; NAME '*': every request of the
                                                  # file checked against the rule; --frame: the stack frame
                                                  # as bcc32 lays it out (every home: offset, size, record, why
                                                  # it lives in memory, BELOW THE CUT; the expression
                                                  # temporaries; the total) beside the original's offsets, and
                                                  # the first slot where they part
    bin/ssm similar FILE NAME [-n 5] [--min-run 8] # the matched functions whose ORIGINAL code is most like an open
                                                  # function's (normalised instructions, rare runs weigh more), the
                                                  # longest shared run with both address ranges and the matched one's
                                                  # file and lines; then each run of 8+ instructions it shares with
                                                  # matched code and the source lines that made it (a twin, an inline);
                                                  # --by features: a second score blind to registers and order (callees,
                                                  # field offsets, constants, instructions by register class); default both
    bin/ssm sweep RULE                            # one rewrite at every site in the unmatched functions, tree-wide
    bin/ssm scan --quick                          # gate only the files changed since state/ was written, each alone  (~2 s)
    bin/ssm outline FILE [--json|--order]         # a file's items in source order: lines, kind, address, verdict, size
    bin/ssm outline FILE --emitted                # the template instances and compiler-generated code its object emits;
                                                  # its constructors and destructors: a generated one, whether the
                                                  # original has code where it would sit; an explicit empty `X::~X()
                                                  # {}`, whether the matched neighbours leave room for it
    bin/ssm outline FILE --placement [--emitted|--json]  # only the items not at their place inside the module
    bin/ssm map 0xLO 0xHI [--fresh]               # what of ours sits in a range of the original, gaps, series, unit ends
    bin/ssm move SRC DEST NAME... [--dry-run]     # whole functions to another file (or within one), in address order;
                                                  # --with HELPER... carries file-local items; both files checked
                                                  # a getClass a registration macro emits: the macro line moves,
                                                  # after the statics that follow the function before it
    bin/ssm lesson ["text"]                       # print, or add to, the lessons inbox the checkouts share
    bin/ssm link [--out DIR] [--derive-order]     # link the cached objects with ilink32 in link.order's order, then
                                                  # stamp the link-time fields with the original's (--no-stamp: not)  (~5 s)
    bin/ssm image [EXE]                           # the linked PE beside the original: every field and byte, nothing masked
    bin/ssm image FILE --why [--seg S]            # one module's size difference per segment, item by item, adding up to it
    bin/ssm image --relocs [FILE]                 # relocation blocks in another order than the original's and what
                                                  # that order says: which unit defines which variable
    bin/ssm image --relocs --one 'a,b,..'         # our table predicted with those externals as ONE target (one
                                                  # object; repeatable): the blocks that differ from the original's
                                                  # as linked and joined
    bin/ssm after FILE PRED [--write]             # FILE compiled alone and after PRED in one bcc32 run: what changes;
                                                  # "accept" when something gets better and nothing worse (--write: ssm.json)
    bin/ssm stop                                  # stop the background wineservers when done
    bin/ssm --build 1004 CMD ...                  # any command against another build's original (ssm.json `builds`):
                                                  # its own state (builds/1004/), link order, scratch, `//@1004 0xVA` markers
