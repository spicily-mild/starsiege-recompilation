"""`ssm try FILE NAME --shapes`: the equivalent source forms of one function, generated.

Borland C++ 5.02 compiles source forms that mean the same thing to different code: the shape of an
`if` chain moves the register allocation of the whole function.  This module finds, in one
function, every site where one of a fixed set of meaning-preserving rewrites applies and returns
each rewrite as a list of text edits; `ssm try` compiles and ranks them.

It parses one function, not C++: tokens (comments, strings and preprocessor lines skipped),
statements and blocks (`{}`, `if`/`else`, `for`, `while`, `do`, `switch`, labels, statements
ending in `;`), and expressions only as far as their top-level operators.  A rewrite whose
validity depends on something that cannot be read from that (a side effect, a type, a name in
the way) is refused at that site and counted, with the reason.

The kinds (`KINDS`): ifchain, earlyret, ternary, structcopy, compound, loopvar, decl, cache, and
  inttype     a local declared Int32 / UInt32 against int / unsigned (an `int &` parameter binds
              an int without a converted copy)
  decl        also: every declaration of the outer block at the top, C style (constants kept,
              the rest assigned in place; source order and reversed), a point or colour split in
              place (`T x; x = e;`), one declaration for a name declared in sibling scopes
  retternary  three or more returns of an if chain against one nested `?:`, and back (two are
              earlyret's)
  loopform    `while( c )` against `for( ;; ) { if( !c ) break; .. }`; a loop body's last
              `if( a ) {..} else {..; break; }` against `if( !a ) {..; break; } ..`; the walk
              `while( a && b ) s; if( a ) continue; rest` against `for( ;; ) { if( a ) { if( !b )
              break; s } else { rest break; } }`
  emptysize   `v.size() == 0`, `!v.size()` against `v.empty()` (and the negations), where the
              class has both members
  indexwalk   a pointer walked in the loop header (`p++`) against `a[ i ]` with the counter
  asgncond    `x = e; if( x == 0 )` (or a return's ?:, a while with the assignment at its end)
              against `if( ( x = e ) == 0 )`
  cacheunsafe an indexed (or cast) value read in place against one local, a local substituted
              back, a copy propagated to its next use, with calls between allowed: it may change
              the meaning, so it is not in DEFAULT and is asked for by name
  switchchain a switch of up to four case labels, no arm falling through, against `if( n == K || .. )
              .. else ..` (and back, for an integer value and constant labels); an empty `case K:
              break;` removed (no default, or an empty one), `default: break;` added or removed
  forwhile    `for( x = e; x; x = e )` against `while( ( x = e ) != 0 )`; and every loop in each of its forms, one
              variant per form, from any of them: `for( init; c; step ) { B }`, `init; while( c ) { B step; }`,
              `init; do { B step; } while( c );`, `for( init; ; ) { B step; if( !c ) break; }`, `for( init; ; step )
              { if( !c ) break; B }`, and the last two as `init; for( ;; ) {..}` and `init; while( true ) {..}`
              (bcc32 multiplies a for/while body by 4 and a do body not at all; a loop holding a break keeps an
              enclosing if from folding).  Between a first-tested and a last-tested form only when the first test
              is provably true (constant bounds; else forwhileunsafe, "assumes the loop runs at least once"); a
              `continue` in B refuses every form that runs the step (or the test) differently; a brace-less body
              is braced when the result is more than one statement
  forscope    `for( T i = e; ..)` against `T i; for( i = e; ..)` (a fresh name when i is declared again or used
              after the loop), and back: the for-init declaration opens a scope, whose labels stop the
              scheduler (the same instructions, another order around the loop's start); also `for( T *p = a, *q = b;
              ..)` -> `T *p, *q; for( p = a, q = b; ..)`, and an iterator declared in the header when its type is a
              pointer (`X::iterator` followed through the class's typedefs: Vector's `T*`, SimSet's); a class type
              (a nested `class iterator`, MHashMap's) is refused: default construction and assignment are not a copy
  unwrapblock a bare `{ decls; stmts }` block -> its contents in the enclosing scope (one variant per block, and every
              block at once); a name declared again later (or by a block unwrapped before) is renamed `name2` (the
              tool's name: the label says so); refused for a local whose class has a destructor (the block's end
              times it), a type the headers do not show, a goto, label or enclosing case label inside
              (Herc::locoTestImage, GuiEncyEntry::drawControlBorderBox matched so)
  wrapblock   the reverse: a run of declarations and the statements up to their last use -> a bare block, where
              nothing after it uses the names (scopeblock moves a declaration into a block that exists)
  bodydecl    a braced if/else/loop body or case arm that declares -> all its declarations at the function's top,
              uninitialised (`T *p;`), the initialisers left as assignments (`p = e;`): the body has no scope then;
              scalars and pointers only, a clashing name renamed; one variant per body and one for every body.  The
              reverse (`T x;` used only in one body, assigned first at its top level -> `T x = e;` there) is written
              by bodydecl and movetouse
  namedstring a string literal used once against `char name[] = ".."` (or `const char *name` where
              the use takes a const string) declared before its statement, and back
  boollocal   `int x = e;` (Int32, const) whose every later use is a truth value (`if( x )`, `!x`, an
              operand of && or ||, a ?: condition) and that is assigned only tests -> `bool x = e;`, and
              back where the initialiser is a test
  shadowdecl  `x = e;` in a loop, x declared outside, not read before it in the loop nor after the loop
              -> `T x = e;`, a fresh variable in that block (the outer declaration removed when nothing
              else uses it); the reverse for a loop body's declaration is loophoist's
  guardpullunsafe  `if( c ) x = k; s1; .. sj;` -> `if( c ) { x = k; s1; .. sj; }` for up to five
              statements that use x or what an earlier one assigned: they then run only when c holds,
              so it is in UNSAFE and a person checks the meaning (the label names what moved)
  callargs    two or more locals, each initialised and used once, all as whole arguments of the one call
              of the next statement -> all inlined there together (onceuse does one at a time, and each
              alone can score worse); refused where two initialisers (or another argument) call something
  condternary `bool s; if( c ) s = A; else s = B;` (or `T s = c ? A : B;`) read once, for its truth, in
              the next if's condition -> `if( ( c ? A : B ) && D )`, the flag gone; with a call in A, B or
              c only where the flag is the first thing the condition evaluates
  namedtemp   a constructor temporary of a value class as a whole call argument, `f( T( a, b ), e );` ->
              `T name( a, b ); f( name, e );` (name: the callee's parameter's, else the type's), and back
  addrtemp    a value-class local (`T name( args );` or `T name = T( args );`) whose one later mention is `&name`,
              a whole argument of a call in the next statement -> `&T( args )` there, the declaration gone; and
              back (a local declared before the statement, named as namedtemp names it).  bcc32 5.02 takes a
              temporary's address with a warning; the temporary is no named variable (one candidate fewer)
  retlocal    a same-file inline's `return T( args );` -> `T r( args ); return r;` and back; the edit is in
              the inline above the measured function (no named-return-value optimisation in bcc32 5.02:
              the named local is one more object in the caller)
  sharedcounter  two or more loops with counters of their own (`for( Int32 i ..)` .. `for( Int32 j ..)`, each
              used only in its loop, the loops not nested) -> one `Int32 i;` above the first and `for( i = 0 ..)`
              in each, the others renamed; a helper local declared in two or more loop bodies (`Int32 right =
              e;` in both) -> one bare declaration above the first loop, or after the leading declarations;
              and back, a counter shared by loops -> one per loop (as loopvar's reverse).  loopvar joins
              counters of one name only; mergevar never sees a for's own declaration and refuses i and j
              as "different things"
  splitcounter  a function's `T i;` that a loop counts with and later code uses again -> that loop's own
              `for( T i = 0; ..)`: the first loop with `T i;` moved to just after it, or a later loop with
              the declaration kept (one record more, made where the loop is: WaitRoomDelegate::load 1006 ->
              1011 of 1012); refused when i is read before the loop or after it before it is assigned again.
              Also samereg's counter merge reversed: `T i;` only loops apart count with -> `T i; T k;`, k counting
              one loop, a run to the last, or two loops (at most 6 loops for the pairs)
  ifchain     also: a run of continue tests nested one level, `if( !a ) { if( !b ) continue; if( c )
              continue; } rest`, against the rest under the one condition `if( a || ( b && !c ) ) { rest }`
              (same order of evaluation, same truth table), and back where the if ends a loop body
  compound    also: `x += e` -> `x = e + x` (and `*`; never `-` or `/`), as well as `x = e + x` -> `x += e`
  casesink    the statements after a switch that ends a loop body (or a void function) moved into the one arm
              that breaks, where every other path leaves by continue (return): `switch( k ) { case A: if( x )
              continue; case B: break; default: continue; } WORK` -> `.. case B: WORK break; default: continue; }`,
              and with `default: continue;` dropped; and back (a `default:` added where there is none).  bcc32
              counts a switch arm at 1/k of the weight around it (k arms), so this lightens what WORK mentions.
              Refused: two breaks leave the switch, no default, a break of WORK's own, a name the arms declare
              used in WORK, a declaration in WORK with a case label after its arm
  getterlocal a getter a `?:` calls in its condition and again in an arm -> a pointer local before the
              statement, its type from the getter's declaration (`T *x = p->getX(); Int32 id = x ? x->getId() :
              0;`, named after the getter); only where the getter is an inline whose body is `return member;`
              (getterlocalunsafe, in UNSAFE: any other getter in view, and two such statements in a row as both
              locals first, then both uses, where the second read moves past calls that are not plain reads)
  earlyret    also: an if that ends the last arm of the function, or is followed only by a closing `return;`
              or `return K;` (K a literal: the same value on both paths), with K&R braces as well
  ctorinit    a constructor's leading `member = constant-or-parameter;` stores (scalar and pointer members of
              its own class) -> the member-initialiser list, written in the class's declaration order; and
              back (those initialisers as the body's first statements); the list put in declaration order
  deadreturn  an unreachable `return K;` after the function's last return (the other bool, else 0), added
              and removed (`return (true); return (false);`: bcc32 emits it).  `else` before a final return
              is elsereturn's
  elsereturn  also, at the end of a loop body: `if( c ) break; S;` (S one plain statement, the body's last) <->
              `if( !c ) S; else break;` (a statement in an if's arm weighs half: sendScoreboardColumns); in a loop
              body `if( c ) continue; rest` <-> `.. else { rest }` (bcc32 halves the rest after the bare continue, not
              the else: the fold, reference/BCC32-ALLOCATOR.md), and `if( a ) { body }` ending a loop body <->
              `if( !a ) continue; else { body }`
  zeroinit   `T x;` <-> `T x = 0;` for a scalar or pointer local whose first mention after it is `x = e;` in the same
              block (the initialiser is dead, and emitted): `NULL` for a pointer where the file writes NULL, `false`
              for a bool and for a byte assigned a truth value, `0.0f`/`0.0`; and `T x = e;` in an inner block ->
              `T x = 0;` before an enclosing loop or at the function's top (const dropped) and `x = e;` in place
              (bodydecl and zeroinit in one), also with the loop body's last `if( a ) { .. }` holding it as `if( !a )
              continue; else { .. }` (readObjectFields, playingAnimationsChanged).  The climb tries first the
              variants naming a local one dead definition could lift into the original's register (alloc.near_misses)
  pointerwalk a pointer started at `&a[ k ]` / `a + k` (or `a`) just before a counted loop and stepped beside
              the counter (in the increment, or `p++;` as the body's last statement) -> `a[ i + k ]`, the
              pointer gone; and back for `a[ i + k ]` (and `a[ i ]` with the step at the body's end; the
              increment's step of `a[ i ]` is indexwalk's).  A `do { } while( ++p < end )` is not generated
  shiftmul    `x + x` <-> `x << 1` / `x * 2` / `2 * x` for integer operands without side effects, and a shift
              against a product where x is a sum with a constant (`( h + 4 ) * 2` distributes, `<< 1` does not);
              never a float.  The rest is mulfold's (INERT: bcc32 compiles them alike): `x << 1` <-> `x * 2` <->
              `2 * x` (also `<< 2`/`* 4`, `<< 3`/`* 8`), a product's integer literal factors folded, before or
              after the rest, and the chain reversed (`2 * p * 3` -> `p * 6`, `6 * p`, `p * 3 * 2`)
  compound    on an integer destination is compoundint's (INERT: `x = x + d`, `x += d`, `x = d + x` are one `add`)
  calllocal   a call's result as an operand of arithmetic in an initialiser, an assignment or a for's start ->
              `T n = f( .. );` before the statement, `n` in its place (`strlen` -> length, `size` -> count,
              `getStrWidth` -> width, else the callee's last word; T from the callee's declaration, through a
              `Resource<T>` too, Int32 for strlen/atoi/atol); for `T i; for( i = f( .. ) - k; ..)` also with i
              declared in the for.  A register variable's `n - 1` is a `lea`, a call's result `mov; dec`
              (drawHeaderCell, drawWrappedText).  Refused: another call, an increment, a decision, a reference
              or class result.  The reverse is onceuse's
  floatrecip  float `x / K` <-> `x * ( 1.0f / K )` (`( 1.0 / K )` for a double literal), K a literal that is not a
              power of two (a long double reciprocal against a folded constant)
  floatassoc  float `x * a * b` <-> `x * ( a * b )`, a and b literals (two fmuls against one folded constant)
  decrcmpunsafe  `x < 1`, `x <= 0` -> `x - 1 < 0`, `x >= 1`, `x > 0` -> `x - 1 >= 0`, and back, for a pure integer x
              (equal unless x is INT_MIN: UNSAFE).  `x < 1` <-> `x <= 0` is inequality's
  structcopy  also a RectI's (Box2I's) corner: `q.set( r.left(), r.top() )` <-> `q = r.upperL;`, `.right(), .bottom()`
              <-> `r.lowerR` (fMin/fMax); `p.set( a, b )` -> both orders of the two stores; `p.y = r.top(); p.x =
              ..;` (calls in the values, stores in reverse field order) -> `p.set( .., r.top() )`
              (GuiComboPopUp::onRender)
  predlocal   `if( p->pred() )` (or the first operand of && / ||) -> `bool v = p->pred(); if( v )` when pred is
              a bool member function defined in its class body (an inline in view); the reverse is onceuse's
  readlocal   also a call's object: `X->member->f( .. );` (X a member chain or `( (T *) e )`, in a block or an
              unbraced arm, then braced) -> `T *member = X->member; member->f( .. );` (applyWeaponLoadout)
  resultlocal `p = (T *) f( p );` (a call's result assigned to a local or parameter that is one of its
              arguments; a C++ cast or none) -> `T *r = (T *) f( p ); p = r;`, braced in an unbraced arm; r
              named after the callee's last word without ss/find/get, else `result` (setTrackedTarget)
  fieldlocal  `obj->field = ( a == b );` (a comparison, `!x`, `a && b`, `c ? 1 : 0`; no call) -> `U v = ..;
              obj->field = v;`, U the field's type; a byte field gets both `UInt8` and `bool` (they compile
              differently), named after the field (OrderGuard::execute)
  gatenest    `if( a && .. && z ) { .. }` -> `if( a && .. ) { if( z ) { .. } }`: the LAST test as an if of its own,
              braced (ifchain splits at the first; its nested ifs joined into one && are the reverse)
              (ssAreaRunPartDestructionWalk 856 -> 899)
  earlyblock  `if( c ) J; rest` where the rest ends in a jump -> `if( !c ) { rest } J` (the jump kept after the
              block: a case arm, an else-if arm, a nested block, where earlyret's gate is refused), and back:
              `if( c ) { work; J } J` -> `if( !c ) J work` (ssParseSquadOrder's Attack and Guard arms); and `if( c )
              work; J` (no jump of its own) -> `if( !c ) J work; J`, the negation also in De Morgan's spelling
              (ChatPlugin::consoleCallback's Say arm)
  elsebreak   the else after an arm that leaves, anywhere (a case arm, a loop body, a block): `if( c ) { ..; J }
              S..` -> `.. else { S.. }` / `else S` / `else { S.. } J` (S.. up to the next case label); `if( c ) { A }
              else { B } J` <-> the jump in both arms.  The same jumps; other labels, so other folds and weights
              (ChatPlugin::consoleCallback's flushChannel; ssm/wsolve.py's family)
  chainsplit  also the split moved back to a cast: `T *x = ( (C *) e )->f( .. ); x->g()` -> `C *c = (C *) e;
              c->f( .. )->g()` (ProfileDelegate::onMessage, with sharedcounter's one pointer for two loops)
  ctorargs    `float x = f(); float y = g(); Point2F p( x, y );` (scalars declared just before, used only there)
              -> `Point2F p( f(), g() );`, when the arguments' right-to-left evaluation keeps the initialisers'
              order or none calls anything; the reverse, one argument at a time, is calllocal's
  declswap    two adjacent declarations in any block swapped when neither reads the other and at most one calls
              anything (`Int32 n = atoi( .. ); PlayerRep *rep;`); decl swaps only the top run, both pure
  declmove    one declaration of a run (the top block's, or any block's run of three or more) moved to each other
              place of the run, a list `T a, b;` split into its declarators (rejoined where they stay together);
              over 8: by up to 4 places, to the ends, beside one of its type; declswap's refusals per crossing
              (GuiCompList::loadPlaceholderSlotBitmaps: the frame's slots and the scratch round follow it)
  accessortemp  `T *c = (T *) f(); c->member ..` (c used once, in the next statement) -> `( (T *) f() )->getMember()`
              when T has an inline accessor whose body is `return member;` (the reverse of naming)
  reread      a scalar or pointer local defined once from a plain member read (`T x = p->m;`, `T x; x = m;`, `T x;
              if( ( x = this->a.b ) != 0 )`, `o->list[ K ]`) and read two or more times (the test counts) -> the
              member read again at each use, the local gone; a condition keeps its test both ways (`if( type )`,
              `if( type != 0 )`); with the read first in a + or * where a use was the right operand; one variant per
              local and one for all.  Nothing between the definition and the last use may change the member: no
              call but a plain inline getter, no store through memory or to a member, no assignment to the base;
              else rereadunsafe (in UNSAFE: the label names the call or store between).  The second read emits no
              code when the first dominates it, but keeps its base live there (Reactor::capacity).  Also a
              member's address, `T *x = &p->m;` (`&m`, `&p->a.b`: `x->f` -> `p->m.f`, `*x` -> `p->m`, a bare `x`
              -> `&p->m`), and a reference, `T &x = p->m;` (`x` -> `p->m` everywhere): no call or store moves a
              member, so only an assignment to the base between makes these unsafe.  With the reread, two
              consecutive tests reading the local, `if( !A ) continue; if( B ) S;` (a jump equal to what follows
              the second) or `if( A ) { if( B ) S; }`, also joined as `if( A && B ) S;`: the optimizer shares the
              address inside one condition only (ssAreaRunPartDestructionWalk, 15af4de3)
  calllocal   also a call (or call chain) compared in an if's first operand (`if( f() != g() && ..`) -> `T *v =
              f(); if( v != g() ..` in place, `T *v;` at the function's top and `v = f();` before the if, and, when
              two or more ifs compare the same call, ONE top local assigned before each (updateArtilleryState's
              `server`); and a call statement's one calling argument -> `T *v = g(); f( v, .. );`, in a case arm
              also `{ T *v = g(); f( v, .. ); }` (its case 7).  The name is the tool's: a constant argument's
              (`SimGame::SERVER` -> `server`), else the callee's last word, numbered past the class's members
  samereg     two locals of one type whose lives do not meet (any names; the second declared in the first's scope or
              in another block; a use of the first in the other arm of an if/else is no meeting) -> one variable: the
              first's declaration kept (bare, in the innermost block holding both, when it sits deeper), the second's
              an assignment, its uses renamed; a reference and a reference or pointer to one class as one reassigned
              pointer (`T &a = e;` -> `T *a = &e;`, `a.f` -> `a->f`).  bcc32's colouring gives two such locals one
              register; one variable is one candidate entry fewer (`ssm alloc --cut`: "ONE ENTRY FEWER").  mergevar
              keeps its narrower contract (names of one stem, one declaration at the function's top), so samereg is a
              kind of its own: it names nothing (the first's name stays; the tool's) and is ordered by `--cut`'s pairs.
              Two bare counters (`Int32 i; int k;`, each used only in loops that set it on entry: `for( k = 0; ..)`,
              or `k = 0;` right before a while/do) are judged by those loops, not by first and last line: loops that
              interleave (k, i, k, i, i, i) are apart, one loop inside the other's is not; `int k;` dropped, k -> i
              (ESCSDelegate::onConnectionAccepted 547 -> 689 of 689).  Here, not in sharedcounter: those counters
              are the function's, declared bare, and the pair is `--cut`'s.  The reverse is splitcounter's
Generated text keeps the function's conventions: the spacing inside `if( .. )`, the indentation
unit, Allman or Whitesmiths braces, one-line or two-line `if( c ) continue;`.  Statements that are
moved keep their lines (comments included); statements that are rebuilt lose their comments.
"""
import bisect
import itertools
import math
import os
import re
from collections import Counter, OrderedDict

from .match import MATCH

KINDS = ("ifchain", "earlyret", "ternary", "structcopy", "compound", "loopvar", "decl", "cache",
         "inttype", "retternary", "loopform", "emptysize", "indexwalk", "asgncond", "cacheunsafe",
         # reference/SWEEP-TECHNIQUES.md section A, in the ranked table's order
         "onceuse", "swapstmt", "swapunsafe", "splitasgn", "commute", "chainasgn", "splitvar", "mergevar",
         "movetouse", "callternary", "retvar", "elsereturn", "paramcopy", "derefhoist", "scopeblock", "constlocal",
         "reversecond", "caseblock", "tailjoin", "inlineapply", "addrinline", "loophoist", "inequality",
         "expandpartial", "returnbreak", "boolset", "addrindex", "preinc", "incdec", "negate", "demorgan", "condzero",
         "structref", "parens", "switchchain", "forwhile", "namedstring", "boollocal", "shadowdecl", "guardpullunsafe",
         "callargs", "condternary", "namedtemp", "addrtemp", "retlocal", "sharedcounter", "casesink", "getterlocal", "getterlocalunsafe", "readlocal", "chainsplit", "ctorinit", "deadreturn", "zeroinit",
         "pointerwalk", "shiftmul", "predlocal", "resultlocal", "fieldlocal", "compoundint", "mulfold", "calllocal", "floatrecip", "floatassoc", "decrcmpunsafe",
         "gatenest", "earlyblock", "ctorargs", "declswap", "accessortemp", "splitcounter", "forscope",
         "unwrapblock", "wrapblock", "bodydecl", "declmove", "reread", "rereadunsafe",
         "forwhileunsafe", "incuse", "elsebreak", "samereg", "getteruse", "deaddef", "boolcmp",
         "emptyblock", "addrderef")
# kinds that may change the meaning under a condition the parser cannot check (named in each label):
# off in `--shapes all`, on in the sweep (`SWEEP`)
UNSAFE = ("cacheunsafe", "swapunsafe", "guardpullunsafe", "getterlocalunsafe", "decrcmpunsafe", "rereadunsafe",
          "forwhileunsafe")
# locators: never source, never offered to `--apply` (their labels carry "[locator]"); asked for by name
LOCATORS = ("emptyblock", "addrderef")
# measured byte-identical to the base on Borland C++ 5.02: kept, asked for by name.  Measured 2026-12-01 with
# `ssm try FILE NAME --shapes KIND` on the ten smallest MATCH functions with sites; a kind is inert when every
# variant stays MATCH (the base's bytes):
#   incdec    28 variants, 28 MATCH (x++; ++x; x += 1; compile alike)
#   condzero  11 variants, 11 MATCH (if( p ) / if( p != 0 ), if( !n ) / if( n == 0 ))
#   parens    21 variants, 21 MATCH (redundant parentheses around a member operand)
#   structref 20 variants, 20 MATCH (( *p ).x, p[ 0 ].x and p->x)
#   returnbreak 11 variants, 11 MATCH (a dead break after a case's return)
#   addrindex 16 variants, 16 MATCH (&p[ i ] / p + i, p = &p[ i ] / p += i)
#   demorgan  22 variants, 22 MATCH (!( a && b ) / !a || !b)
# changing bytes, so in the default set: negate (0 of 16 MATCH), preinc (3 of 6), boolset (0 of 7)
# and kept in the default set because they do change bytes: caseblock (9 of 10 MATCH: ShapeGroupRep::processQuery
# differs), inequality (0 of 13 MATCH: `x < 4` and `x <= 3` compile differently)
#   compoundint, mulfold: the folding research (reference/BCC32-ALLOCATOR.md, "Expression folding"): an integer
#             `x = x + d` / `x += d` / `x = d + x`, `x * 2` / `x << 1` / `2 * x` and the order of an integer product's
#             constant factors compile alike (compound and shiftmul keep the forms that show)
INERT = ("incdec", "condzero", "parens", "structref", "returnbreak", "addrindex", "demorgan", "compoundint", "mulfold")
# not a kind at all: the `register` keyword.  bcc32 5.02 ignores it (reference/BCC32-ALLOCATOR.md, Stage 3: `register
# T *x` gives the same candidate table as `T *x`), so adding or removing it can never change a byte; do not add it.
# what `--shapes` (no list, or `all`) generates; cacheunsafe (a call between the uses can change what the
# cached value reads) and the other UNSAFE kinds are asked for by name (`--shapes all,cacheunsafe`)
DEFAULT = tuple(k for k in KINDS if k not in UNSAFE and k not in LOCATORS and k not in INERT)
# what the tree-wide sweep generates: the default and the kinds whose meaning a person checks afterwards
SWEEP = DEFAULT + UNSAFE
_TYPED = {"structcopy", "compound", "cache", "cacheunsafe", "emptysize", "indexwalk", "onceuse", "splitasgn",
          "commute", "chainasgn", "derefhoist", "inlineapply", "addrinline", "inequality", "condzero", "switchchain",
          "namedtemp", "addrtemp", "retlocal", "getterlocal", "getterlocalunsafe", "readlocal", "chainsplit", "ctorinit",
          "pointerwalk", "shiftmul", "predlocal", "fieldlocal", "compoundint", "mulfold", "calllocal", "floatrecip", "floatassoc", "decrcmpunsafe", "ctorargs", "accessortemp", "declswap",
          "forscope", "unwrapblock", "wrapblock", "bodydecl", "movetouse", "reread", "rereadunsafe", "getteruse", "boolcmp"}


class ParseError(Exception):
    pass


SPLIT_PAIRS_MAX = 6     # splitcounter's two counters: pairs of loops given the second while there are at most this many
SAMEREG_NEAR = 6       # samereg: first locals tried for each second local, the nearest declared first
SAMEREG_CAP = 40        # samereg: pairs a function gives at most (the `alloc --cut` candidates come on top)
SAMEREG_GROUPS = 6      # samereg: N-way merges (groups of three or more) a function gives at most
SAMEREG_GROUP_CAP = 200     # samereg: pairs read to find the groups
SAMEREG_GROUP_NEAR = 12     # samereg: first locals tried for each second local when finding the groups


def fn_key(fn):
    """`Class::name` (or `name`) of a parsed function: the key of `ssm alloc --cut`'s hints."""
    return "%s::%s" % (fn.cls, fn.name) if fn.cls else fn.name


def cut_hint_path(cfg, key):
    return os.path.join(cfg.work, "cut", re.sub(r"[^\w:]", "_", key).replace("::", "-") + ".json")


def cut_hints(cfg, fn):
    """The pairs of locals `ssm alloc --cut` last named as one variable's candidates for this function ([(first,
    second)], first declared first), from the checkout's scratch; [] when it has not run."""
    if cfg is None or not getattr(cfg, "work", None):
        return []
    import json
    try:
        with open(cut_hint_path(cfg, fn_key(fn))) as f:
            d = json.load(f)
    except (OSError, ValueError):
        return []
    return [tuple(p[:2]) for p in d.get("pairs", [])]


# ---------------------------------------------------------------------------------------------
# tokens

class Tok:
    __slots__ = ("kind", "text", "s", "e")

    def __init__(self, kind, text, s, e):
        self.kind, self.text, self.s, self.e = kind, text, s, e

    def __repr__(self):
        return "Tok(%s %r)" % (self.kind, self.text)


_OPS = sorted(""">>= <<= ->* ... -> ++ -- << >> <= >= == != && || += -= *= /= %= &= |= ^= :: .*""".split(),
              key=len, reverse=True)
_ID = re.compile(r"[A-Za-z_]\w*")
_NUM = re.compile(r"0[xX][0-9a-fA-F]+[uUlL]*|(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?[fFlLuU]*")


def tokenize(text, lo=0, hi=None):
    """-> (tokens, comments [(s, e)], preprocessor lines [(s, e)]) of text[lo:hi]."""
    hi = len(text) if hi is None else hi
    toks, comments, pp = [], [], []
    i, bol = lo, True
    while i < hi:
        c = text[i]
        if c == "\n":
            bol = True
            i += 1
            continue
        if c in " \t\r\f\v":
            i += 1
            continue
        if bol and c == "#":
            k = i
            while True:
                k = text.find("\n", k, hi)
                if k < 0:
                    k = hi
                    break
                if text[:k].rstrip("\r").endswith("\\"):
                    k += 1
                    continue
                break
            pp.append((i, k))
            i = k
            continue
        bol = False
        if text.startswith("//", i):
            k = text.find("\n", i, hi)
            k = hi if k < 0 else k
            comments.append((i, k))
            i = k
            continue
        if text.startswith("/*", i):
            k = text.find("*/", i + 2, hi)
            k = hi if k < 0 else k + 2
            comments.append((i, k))
            i = k
            continue
        if c in "\"'":
            j = i + 1
            while j < hi and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j += 1
            toks.append(Tok("str" if c == '"' else "chr", text[i:j], i, j))
            i = j
            continue
        m = _ID.match(text, i)
        if m:
            toks.append(Tok("id", m.group(0), i, m.end()))
            i = m.end()
            continue
        m = _NUM.match(text, i)
        if m and m.end() > i:
            toks.append(Tok("num", m.group(0), i, m.end()))
            i = m.end()
            continue
        for op in _OPS:
            if text.startswith(op, i):
                break
        else:
            op = c
        toks.append(Tok("op", op, i, i + len(op)))
        i += len(op)
    return toks, comments, pp


# words that cannot start a declaration's type
_NOT_TYPE = set("""return if else for while do switch case default break continue goto sizeof new delete
this true false throw try catch operator public private protected typedef friend using namespace asm
template typename NULL""".split())
_QUAL = {"const", "static", "register", "volatile", "struct", "class", "enum", "extern", "inline", "mutable"}
_BUILTIN_WORDS = {"unsigned", "signed", "long", "short", "int", "char", "float", "double", "bool", "void"}
SCALARS = set("""int float double char bool long short unsigned signed Int8 UInt8 Int16 UInt16 Int32 UInt32
Bool BOOL BYTE WORD DWORD RealF RealD size_t SimObjectId SimTime DWORD UINT""".split())
VALUE_CLASS = re.compile(r"^(Point[234][FIDS]|EulerF|Box[23][FI]|[RT]Mat3F|SphereF|ColorF|RectI|RectF|QuatF)$")
_ASSIGN = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="}
_BIN = {",": 1, "?": 2, ":": 2, "||": 3, "&&": 4, "|": 5, "^": 6, "&": 7, "==": 8, "!=": 8, "<": 9, ">": 9,
        "<=": 9, ">=": 9, "<<": 10, ">>": 10, "+": 11, "-": 11, "*": 12, "/": 12, "%": 12, ".*": 13, "->*": 13}
for _o in _ASSIGN:
    _BIN[_o] = 2
_FLIP = {"<": ">=", ">=": "<", ">": "<=", "<=": ">", "==": "!=", "!=": "=="}
_NOT_OPERAND = {"return", "sizeof", "new", "delete", "case", "throw", "else", "do"}


class Node:
    """A statement: kind (block if for while do switch label simple return break continue goto empty
    other), its tokens t0..t1 (exclusive), parent, and the parts its kind has."""
    __slots__ = ("kind", "t0", "t1", "parent", "kids", "cond", "then", "els", "body", "decl")

    def __init__(self, kind, t0, parent):
        self.kind, self.t0, self.t1, self.parent = kind, t0, None, parent
        self.kids, self.cond, self.then, self.els, self.body, self.decl = [], None, None, None, None, None

    def __repr__(self):
        return "Node(%s %d-%d)" % (self.kind, self.t0, self.t1)


class Decl:
    """A declaration statement's parts: `type` (tokens a..b, the base type), and its declarators,
    each (name token index, pointer text, init token range or None, ctor range or None, array)."""
    __slots__ = ("a", "b", "decls")

    def __init__(self, a, b, decls):
        self.a, self.b, self.decls = a, b, decls


def match_close(t, i, hi=None):
    """t[i] opens ( [ {: the index of its closing token."""
    o = t[i].text
    c = {"(": ")", "[": "]", "{": "}"}[o]
    d = 0
    for j in range(i, len(t) if hi is None else hi):
        if t[j].kind == "op":
            if t[j].text == o:
                d += 1
            elif t[j].text == c:
                d -= 1
                if d == 0:
                    return j
    raise ParseError("unbalanced %s" % o)


def parse_decl(t, a, b):
    """Tokens a..b (without the `;`) as a declaration, or None."""
    i = a
    while i < b and t[i].text in _QUAL:
        i += 1
    if i >= b or t[i].kind != "id" or t[i].text in _NOT_TYPE:
        return None
    if t[i].text in _BUILTIN_WORDS:
        while i < b and t[i].text in _BUILTIN_WORDS:
            i += 1
    else:
        i += 1
        while i + 1 < b and t[i].text == "::" and t[i + 1].kind == "id":
            i += 2
        if i < b and t[i].text == "<":
            d = 0
            for j in range(i, b):
                if t[j].text == "<":
                    d += 1
                elif t[j].text == ">":
                    d -= 1
                elif t[j].text == ">>":
                    d -= 2
                elif t[j].text in (";", "(", "{", "&&", "||"):
                    return None
                if d <= 0:
                    break
            else:
                return None
            i = j + 1
    tb = i
    while i < b and t[i].text == "const":
        i += 1
    decls = []
    while True:
        p0 = i
        while i < b and t[i].text in ("*", "&", "const"):
            i += 1
        if i >= b or t[i].kind != "id" or t[i].text in _NOT_TYPE:
            return None
        name = i
        ptr = " ".join(x.text for x in t[p0:i])
        i += 1
        arr = False
        init = ctor = None
        while i < b and t[i].text == "[":
            i = match_close(t, i, b) + 1
            arr = True
        if i < b and t[i].text == "=":
            j = i + 1
            d = 0
            while j < b:
                x = t[j].text
                if x in "([{":
                    d += 1
                elif x in ")]}":
                    d -= 1
                elif x == "," and d == 0:
                    break
                j += 1
            init = (i + 1, j)
            i = j
        elif i < b and t[i].text == "(":
            c = match_close(t, i, b)
            ctor = (i + 1, c)
            i = c + 1
        decls.append((name, ptr, init, ctor, arr))
        if i == b:
            break
        if t[i].text == ",":
            i += 1
            continue
        return None
    if not decls:
        return None
    return Decl(a, tb, decls)


_MACRO = re.compile(r"^[A-Z][A-Z0-9_]*$")


def _starts_stmt(x):
    """A token that can begin a statement (and cannot continue an expression)."""
    return x.kind == "id" or (x.kind == "op" and x.text in ("{", "}", "++", "--"))


class Parser:
    def __init__(self, toks, text=None):
        self.t = toks
        self.text = text

    def _is(self, i, text):
        return i < len(self.t) and self.t[i].text == text and self.t[i].kind in ("op", "id")

    def stmt(self, i, parent):
        t = self.t
        if i >= len(t):
            raise ParseError("statement past the end")
        k = t[i]
        if k.kind == "op" and k.text == "{":
            n = Node("block", i, parent)
            j = i + 1
            while not (j < len(t) and t[j].kind == "op" and t[j].text == "}"):
                if j >= len(t):
                    raise ParseError("block not closed")
                c, j = self.stmt(j, n)
                n.kids.append(c)
            n.t1 = j + 1
            return n, j + 1
        if k.kind == "op" and k.text == ";":
            n = Node("empty", i, parent)
            n.t1 = i + 1
            return n, i + 1
        if k.kind == "id":
            w = k.text
            if w == "if":
                n = Node("if", i, parent)
                if not self._is(i + 1, "("):
                    raise ParseError("if without (")
                c = match_close(t, i + 1)
                n.cond = (i + 2, c)
                n.then, j = self.stmt(c + 1, n)
                if self._is(j, "else"):
                    n.els, j = self.stmt(j + 1, n)
                n.t1 = j
                return n, j
            if w in ("for", "while", "switch"):
                n = Node(w, i, parent)
                if not self._is(i + 1, "("):
                    raise ParseError("%s without (" % w)
                c = match_close(t, i + 1)
                n.cond = (i + 2, c)
                n.body, j = self.stmt(c + 1, n)
                n.t1 = j
                return n, j
            if w == "do":
                n = Node("do", i, parent)
                n.body, j = self.stmt(i + 1, n)
                if not self._is(j, "while") or not self._is(j + 1, "("):
                    raise ParseError("do without while")
                c = match_close(t, j + 1)
                n.cond = (j + 2, c)
                if not self._is(c + 1, ";"):
                    raise ParseError("do-while without ;")
                n.t1 = c + 2
                return n, c + 2
            if w in ("case", "default"):
                n = Node("label", i, parent)
                j = i + 1
                d = 0
                while j < len(t) and not (d == 0 and t[j].text == ":" and t[j].kind == "op"):
                    if t[j].text in "([":
                        d += 1
                    elif t[j].text in ")]":
                        d -= 1
                    j += 1
                n.t1 = j + 1
                return n, j + 1
            if w == "try":
                n = Node("other", i, parent)
                b, j = self.stmt(i + 1, n)
                while self._is(j, "catch"):
                    c = match_close(t, j + 1)
                    b, j = self.stmt(c + 1, n)
                n.t1 = j
                return n, j
            if w not in _NOT_TYPE and self._is(i + 1, ":") and not self._is(i + 2, ":"):
                n = Node("label", i, parent)
                n.t1 = i + 2
                return n, i + 2
            # a macro that stands as a statement without `;` (`FL_WRITE_ANGLE16( bs, x )` and a newline): an
            # upper-case name called, and the next token on a later line starts a statement
            if _MACRO.match(w) and self._is(i + 1, "("):
                c = match_close(t, i + 1)
                if c + 1 < len(t) and _starts_stmt(t[c + 1]) and self.text is not None and \
                        "\n" in self.text[t[c].e:t[c + 1].s]:
                    n = Node("macro", i, parent)
                    n.t1 = c + 1
                    return n, c + 1
        # a simple statement: up to the `;` outside brackets
        j = i
        d = 0
        while j < len(t):
            x = t[j]
            if x.kind == "op":
                if x.text in "([{":
                    d += 1
                elif x.text in ")]}":
                    d -= 1
                    if d < 0:
                        raise ParseError("unexpected %s" % x.text)
                elif x.text == ";" and d == 0:
                    break
            j += 1
        if j >= len(t):
            raise ParseError("statement without ;")
        kind = k.text if k.kind == "id" and k.text in ("return", "break", "continue", "goto") else "simple"
        n = Node(kind, i, parent)
        n.t1 = j + 1
        if kind == "simple":
            n.decl = parse_decl(t, i, j)
        return n, j + 1


# ---------------------------------------------------------------------------------------------
# expressions, by their top-level operators

def _operand_end(x):
    if x.kind in ("num", "str", "chr"):
        return True
    if x.kind == "id":
        return x.text not in _NOT_OPERAND
    return x.text in (")", "]")


_CASTS = {"static_cast", "dynamic_cast", "reinterpret_cast", "const_cast"}


def template_close(t, i, b):
    """t[i] is `<`: the index of the `>` that closes it as a template argument list (`static_cast<T *>`,
    `Resource<GFXFont>::get`, `Vector<int>( n )`), or None when it reads as a comparison."""
    if i == 0 or t[i - 1].kind != "id" or t[i - 1].text in _NOT_TYPE:
        return None
    d = 0
    for k in range(i, b):
        x = t[k].text
        if x == "<":
            d += 1
        elif x in (">", ">>"):
            d -= 1 if x == ">" else 2
            if d <= 0:
                if t[i - 1].text in _CASTS:
                    return k
                nxt = t[k + 1].text if k + 1 < b else ""
                return k if nxt in ("(", "::", "*", "&", ">", ",", ")") or (k + 1 < b and t[k + 1].kind == "id") else None
        elif not (t[k].kind in ("id", "num") or x in ("*", "&", "::", ",")):
            return None
    return None


def is_cast(t, o, c):
    """t[o] `(` .. t[c] `)` is a C cast: a type alone inside (`( Int32 )`, `( Foo * )`, `( unsigned char )`,
    `( A::B * )`), not after a name (a call) and followed by an operand."""
    if c <= o + 1 or c + 1 >= len(t) or (o > 0 and t[o - 1].text == "sizeof"):
        return False
    if o > 0 and (t[o - 1].kind in ("id", "num", "str") and t[o - 1].text not in _NOT_OPERAND or t[o - 1].text in (")", "]")):
        return False
    inner = t[o + 1:c]
    if not all(x.kind == "id" or x.text in ("*", "&", "::") for x in inner) or inner[0].kind != "id":
        return False
    words = [x.text for x in inner if x.kind == "id"]
    typey = inner[-1].text in ("*", "&") or any(w in SCALARS or w in _BUILTIN_WORDS for w in words) or \
        any(x.text == "::" for x in inner) or (len(words) > 1 and words[0] in _QUAL)
    if not typey:
        return False
    nx = t[c + 1]
    return nx.kind in ("id", "num", "str", "chr") or nx.text in ("(", "&", "*", "-", "!", "~", "+", "++", "--")


def top_ops(t, a, b):
    """[(index, operator, level)] of the binary operators of t[a:b] outside brackets (a template's
    argument list is a bracket: `static_cast<T *>( x )` holds no comparison)."""
    out = []
    d = 0
    prev = False
    skip = -1
    opened = a
    for i in range(a, b):
        if i <= skip:
            continue
        x = t[i]
        s = x.text
        if s == "<" and x.kind == "op" and not d:
            c = template_close(t, i, b)
            if c is not None:
                skip = c
                prev = False
                continue
        if x.kind == "op" and s in ("(", "[", "{"):
            if not d:
                opened = i
            d += 1
            prev = False
            continue
        if x.kind == "op" and s in (")", "]", "}"):
            d -= 1
            # `( Int32 ) &p`: a cast's parenthesis is not an operand, so the `&` after it is unary
            prev = not (d == 0 and s == ")" and is_cast(t, opened, i))
            continue
        if d:
            continue
        if x.kind != "op":
            prev = _operand_end(x)
            continue
        if s in ("++", "--"):
            continue                    # postfix keeps `prev`; prefix leaves it False
        if s in (".", "->", "::"):
            prev = False
            continue
        if prev and s in _BIN:
            out.append((i, s, _BIN[s]))
        elif s == ":":
            out.append((i, s, 2))
        prev = False
    return out


def level(t, a, b):
    """Precedence level of t[a:b]: the lowest of its top-level operators (1 comma .. 13), 14 for a
    unary or cast expression, 15 for a primary or postfix one."""
    ops = top_ops(t, a, b)
    if ops:
        return min(o[2] for o in ops)
    if a >= b:
        return 15
    x = t[a]
    if x.kind == "op" and x.text in ("!", "~", "-", "+", "*", "&", "++", "--"):
        return 14
    if x.kind == "id" and x.text in ("sizeof", "new", "delete"):
        return 14
    if x.kind == "op" and x.text == "(":
        c = match_close(t, a, b)
        if c < b - 1 and t[c + 1].kind in ("id", "num", "str", "chr") or (c < b - 1 and t[c + 1].text == "("):
            return 14
    return 15


def pure(t, a, b):
    """No assignment, increment, call, new or delete in t[a:b] (a cast or grouping is not a call)."""
    for i in range(a, b):
        x = t[i]
        if x.kind == "op" and (x.text in _ASSIGN or x.text in ("++", "--")):
            return False
        if x.kind == "id" and x.text in ("new", "delete", "throw"):
            return False
        if x.kind == "op" and x.text == "(" and i > a:
            p = t[i - 1]
            if (p.kind == "id" and p.text not in _NOT_TYPE) or p.text in (")", "]"):
                return False
    return True


def simple(t, a, b):
    """Identifiers, member accesses, literals: the side-effect-free operands a ternary may evaluate
    early (`T x = b; if( c ) x = a;`)."""
    for i in range(a, b):
        x = t[i]
        if x.kind in ("id", "num", "chr", "str"):
            if x.kind == "id" and x.text in ("new", "delete", "sizeof", "throw"):
                return False
            continue
        if x.text in (".", "->", "::"):
            continue
        if x.text == "-" and i == a and i + 1 < b and t[i + 1].kind == "num":
            continue
        return False
    return a < b


def idents(t, a, b):
    return {t[i].text for i in range(a, b) if t[i].kind == "id"}


def roots(t, a, b):
    """The identifiers of t[a:b] that are not member names (not after . -> ::)."""
    return {t[i].text for i in range(a, b) if t[i].kind == "id" and not (i > a and t[i - 1].text in (".", "->", "::"))}


# ---------------------------------------------------------------------------------------------
# types, from the headers: enough to say what `a->b.c` is

_CLASS = re.compile(r"\b(class|struct)\s+(?:[A-Z_]+\s+)?(\w+(?:::\w+)*)(?:\s|//[^\n]*)*(:[^;{()]*)?\{")
_TYPEDEF = re.compile(r"\btypedef\s+([^;{}()]+?)\s*\b(\w+)\s*;")
_NAMESPACE = re.compile(r"\bnamespace\s+(\w+)\s*\{")
_TEMPLATE = re.compile(r"template\s*<\s*(?:class|typename)\s+(\w+)\s*>\s*$")


class Types:
    """Class members and typedefs found in the project's headers (and the file itself)."""
    _cache = {}

    def __init__(self, cfg, text):
        key = cfg.src if cfg else None
        if key not in Types._cache:
            Types._cache[key] = self._index(cfg)
        self.classes, self.typedefs = Types._cache[key]
        self.local = self._scan(text, "<file>")
        # members resolved once per set of classes the file itself defines (headers are read once)
        lk = (key, tuple(sorted((n, hash(v[0][v[1]:v[1] + 4000])) for n, v in self.local[0].items())),
              tuple(sorted(self.local[1].items())))
        self.memo = Types._memo.setdefault(lk, {})

    _memo = {}

    @staticmethod
    def _scan(text, path):
        classes, typedefs = {}, {}
        spaces = []                     # (start, end, name) of each namespace body
        for m in _NAMESPACE.finditer(text):
            try:
                spaces.append((m.end() - 1, _brace_end(text, m.end() - 1), m.group(1)))
            except (IndexError, ValueError):
                continue
        for m in _CLASS.finditer(text):
            head = text[max(0, m.start() - 80):m.start()]
            tm = _TEMPLATE.search(head)
            bases = []
            for b in re.sub(r"//[^\n]*", "", m.group(3) or "").lstrip(":").split(","):
                b = re.sub(r"\b(public|private|protected|virtual)\b", "", b).strip()
                if b:
                    bases.append(b)
            ns = "::".join(n for a, e, n in spaces if a < m.start() < e)
            classes.setdefault(m.group(2), (text, m.end() - 1, tm.group(1) if tm else None, bases, ns))
            if "::" in m.group(2):
                # `class Vehicle::OrderGuard : public Vehicle::Order { .. }`, defined outside its outer class: also
                # by its own name, as a member function's class (`OrderGuard`) is written
                classes.setdefault(m.group(2).split("::")[-1], (text, m.end() - 1, tm.group(1) if tm else None, bases,
                                                                 "::".join(m.group(2).split("::")[:-1])))
        for m in _TYPEDEF.finditer(text):
            typedefs.setdefault(m.group(2), m.group(1).strip())
        return classes, typedefs

    def _index(self, cfg):
        classes, typedefs = {}, {}
        if cfg is None:
            return classes, typedefs
        for root, dirs, names in os.walk(cfg.src):
            dirs.sort()
            for n in sorted(names):
                if n.lower().endswith((".h", ".hpp", ".inl")):
                    try:
                        with open(os.path.join(root, n), errors="replace") as f:
                            c, td = self._scan(f.read(), os.path.join(root, n))
                    except OSError:
                        continue
                    for k, v in c.items():
                        classes.setdefault(k, v)
                    for k, v in td.items():
                        typedefs.setdefault(k, v)
        return classes, typedefs

    def _class(self, name):
        return self.local[0].get(name) or self.classes.get(name)

    def _nested(self, qname):
        """`Outer::Inner` (or `ns::Outer::Inner`): the class Inner declared inside Outer's body, as `_class`
        gives a class; None when Outer is unknown or has no such class."""
        parts = qname.split("::")
        outer = self._class(parts[-2]) if len(parts) >= 2 else None
        if outer is None:
            return None
        text, brace = outer[0], outer[1]
        m = re.compile(r"\b(?:class|struct|union)\s+%s(?:\s|//[^\n]*)*(:[^;{()]*)?(?:\s|//[^\n]*)*\{" % re.escape(parts[-1])).search(
            text, brace + 1, _brace_end(text, brace))
        if m is None:
            return None
        bases = [re.sub(r"\b(public|private|protected|virtual)\b", "", x).strip()
                 for x in (m.group(1) or "").lstrip(":").split(",")]
        return (text, m.end() - 1, None, [x for x in bases if x], "::".join(parts[:-1]))

    def members(self, cname):
        """{member: type} (data members, own then bases) and the operator[] return type, of a class
        named like `Vector<Foo>`; None when the class is not found."""
        if cname in self.memo:
            return self.memo[cname]
        self.memo[cname] = None
        base, args = cname, []
        m = re.match(r"^(\w+)\s*<(.*)>$", cname)
        if m:
            base, args = m.group(1), [x.strip() for x in m.group(2).split(",")]
        hit = self._class(base)
        if hit is None and "::" in base:
            hit = self._nested(base)
        if hit is None and "::" in base:
            r = self.members(cname.split("::")[-1])
            self.memo[cname] = r
            return r
        if hit is None:
            td = self.local[1].get(base) or self.typedefs.get(base)
            if td and td != base:
                r = self.members(norm(td))
                self.memo[cname] = r
                return r
            return None
        text, brace, tparam, bases, ns = hit
        toks, _, _ = tokenize(text, brace, _brace_end(text, brace))
        fields, order, index = {}, [], None
        nested = set()                  # types declared inside the class: a member of one is `Class::Type`
        i = 1
        d = 0
        start = 1
        while i < len(toks):
            x = toks[i]
            if x.text == "{":
                c = match_close(toks, i)
                got = self._member(toks, start, i, fields, order)
                if got:
                    index = got
                # `struct Name { .. } member;`: the members declared after the body
                head = [y.text for y in toks[start:i] if y.text not in ("public", "private", "protected", ":")]
                if head and head[0] in ("struct", "class", "union", "enum") and len(head) >= 2:
                    nested.add(head[1])
                if head in (["union"], ["struct"]) and c + 1 < len(toks) and toks[c + 1].text == ";":
                    # an anonymous union or struct: its members are the class's (`union { void *raw; T *image; };`)
                    s0 = i + 1
                    for j in range(i + 1, c):
                        if toks[j].text == ";":
                            self._member(toks, s0, j, fields, order)
                            s0 = j + 1
                i = c + 1
                if head and head[0] in ("struct", "class", "union") and len(head) >= 2:
                    while i < len(toks) and toks[i].text not in (";", "}"):
                        if toks[i].kind == "id":
                            fields[toks[i].text] = head[1] + ("*" if toks[i - 1].text == "*" else "")
                            order.append(toks[i].text)
                        i += 1
                if i < len(toks) and toks[i].text == ";":
                    i += 1
                start = i
                continue
            if x.text == "}":
                break
            if x.text == ";":
                if toks[start].text == "typedef" and toks[i - 1].kind == "id":
                    nested.add(toks[i - 1].text)
                got = self._member(toks, start, i, fields, order)
                if got:
                    index = got
                start = i + 1
            i += 1
        sub = (lambda s: re.sub(r"\b%s\b" % tparam, args[0], s)) if tparam and args else (lambda s: s)
        # `ResourceSet m_resourceSets[ 2 ]` in HudSimpleText is a HudSimpleText::ResourceSet: a local declared
        # with the bare name in another class's member function names that class's own ResourceSet
        outer = (ns + "::" if ns else "") + base
        qual = lambda v: re.sub(r"^(\w+)\b", lambda m: "%s::%s" % (outer, m.group(1)) if m.group(1) in nested else m.group(1), v)
        fields = {k: sub(qual(v)) for k, v in fields.items()}
        index = sub(index) if isinstance(index, str) else None
        for b in bases:
            r = self.members(norm(sub(b)))
            if r:
                for k in r[1]:
                    if k not in fields:
                        fields[k] = r[0][k]
                        order.append(k)
                index = index or r[2]
        r = (fields, order, index)
        self.memo[cname] = r
        return r

    @staticmethod
    def _member(toks, a, b, fields, order):
        while a < b and toks[a].kind == "id" and toks[a].text in ("public", "private", "protected") \
                and a + 1 < b and toks[a + 1].text == ":":
            a += 2
        if a >= b or toks[a].text in ("typedef", "friend", "enum", "using", "template", "static", "virtual"):
            return None
        names = [x.text for x in toks[a:b]]
        if "operator" in names:
            k = names.index("operator")
            if names[k + 1:k + 3] == ["[", "]"] and k > 0:
                return norm(" ".join(names[:k]))
            return None
        if "(" in names:
            return None
        dcl = parse_decl(toks, a, b)
        if not dcl:
            return None
        base = " ".join(x.text for x in toks[dcl.a:dcl.b])
        for name, ptr, init, ctor, arr in dcl.decls:
            fields[toks[name].text] = norm(base + " " + ptr) + "[]" * _dims(toks, name)
            order.append(toks[name].text)
        return None

    def fields(self, ty):
        """Data member names, in order, of a value type (not a pointer); None if unknown."""
        if ty is None or ty.endswith(("*", "&", "]")):
            return None
        r = self.members(ty)
        return r[1] if r else None


def _dims(toks, name):
    """How many `[ .. ]` follow a declarator's name: `Cell cells[ 256 ][ 4 ]` has two."""
    j, n = name + 1, 0
    while j < len(toks) and toks[j].text == "[":
        j = match_close(toks, j) + 1
        n += 1
    return n


_BRACES = re.compile(r"//[^\n]*|/\*.*?\*/|\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n])*'|^[ \t]*#[^\n]*|[{}]", re.S | re.M)
_BEND = {}


def _brace_end(text, brace):
    """The end of the `{ .. }` that opens at text[brace] (comments, strings and preprocessor lines skipped)."""
    key = (id(text), len(text), brace)
    if key in _BEND and _BEND[key][0] is text:
        return _BEND[key][1]
    d = 0
    end = len(text)
    for m in _BRACES.finditer(text, brace):
        s = m.group(0)
        if s == "{":
            d += 1
        elif s == "}":
            d -= 1
            if d == 0:
                end = m.end()
                break
    if len(_BEND) > 20000:
        _BEND.clear()
    _BEND[key] = (text, end)
    return end


def norm(ty):
    """A type's text without qualifiers, `Foo *` as `Foo*`."""
    ty = re.sub(r"\b(const|volatile|struct|class|mutable|DLLAPI|inline|virtual|static|register)\b", " ", ty)
    ty = re.sub(r"\s+", " ", ty).strip()
    ty = re.sub(r"\s*([*&<>,])\s*", r"\1", ty)
    return ty


# the 32-bit signed integers bcc32 colours alike (types.h: `typedef long Int32;`): a counter `Int32 i` and an `int k`
# that the colouring gives one register are one variable to samereg and `alloc --cut` (2026-12-08: ESCSDelegate's key
# loops on `i`, `k` and `n`, all EBX)
INT32_TYPES = {"int", "Int32", "long", "signed", "signed int", "long int", "signed long", "S32"}


def int_class(ty):
    """norm(ty) with a 32-bit signed integer spelled one way (`Int32`), so `int`, `long` and `Int32` compare equal."""
    n = norm(ty)
    return "Int32" if n in INT32_TYPES else n


# ---------------------------------------------------------------------------------------------
# the function

class Fn:
    """One function of a file: its tokens, statement tree, signature, and the file's conventions."""

    def __init__(self, text, first, last, cfg=None):
        self.text = text
        self.starts = [0] + [m.end() for m in re.finditer("\n", text)]
        lo = self.starts[first - 1]
        hi = self.starts[last] if last < len(self.starts) else len(text)
        self.lo, self.hi = lo, hi
        self.t, self.comments, self.pp = tokenize(text, lo, hi)
        t = self.t
        # the signature: up to the parameter list's `)`, then the body's `{`
        p = next((i for i, x in enumerate(t) if x.text == "("), None)
        if p is None:
            raise ParseError("no parameter list")
        c = match_close(t, p)
        b = next((i for i in range(c + 1, len(t)) if t[i].text == "{"), None)
        if b is None:
            raise ParseError("no body")
        self.body, end = Parser(t, text).stmt(b, None)
        k = p - 1
        self.name = t[k].text if k >= 0 else ""
        while k - 2 >= 0 and t[k - 1].text == "::" and t[k - 2].kind == "id":
            k -= 2
        self.cls = t[p - 3].text if p >= 3 and t[p - 2].text == "::" else None
        ret = [x.text for x in t[:k] if x.text not in ("static", "inline", "virtual", "__fastcall", "__cdecl", "__stdcall")]
        self.void = not ret or ret[-1] == "void"
        self.rtype = " ".join(ret)
        if t[p - 1].text.startswith("~") or (p >= 2 and t[p - 2].text == "~"):
            self.void = True
            self.rtype = ""
        self.params = {}
        self.phead = {}                     # parameter -> its declaration's text up to the name
        self.consts = {}                    # parameter -> whether its declaration says const anywhere
        a = p + 1
        d = 0
        for i in range(p + 1, c + 1):
            x = t[i].text
            if i < c and x in ("(", "["):
                d += 1
            elif i < c and x in (")", "]"):
                d -= 1
            if (x == "," and d == 0) or i == c:
                pd = parse_decl(t, a, i)
                if pd:
                    for name, ptr, init, ctor, arr in pd.decls:
                        self.params[t[name].text] = norm(self.tx(pd.a, pd.b) + " " + ptr)
                        self.consts[t[name].text] = any(x.text == "const" for x in t[a:i])
                        if len(pd.decls) == 1 and not arr:
                            self.phead[t[name].text] = text[t[pd.a].s:t[name].s]
                a = i + 1
        self.nodes = []
        self._walk(self.body)
        self.types = None
        self._style()

    def _walk(self, n):
        self.nodes.append(n)
        for k in n.kids:
            self._walk(k)
        for k in (n.then, n.els, n.body):
            if k is not None:
                self._walk(k)

    # positions
    def S(self, n):
        return self.t[n.t0].s

    def E(self, n):
        return self.t[n.t1 - 1].e

    def line(self, pos):
        return bisect.bisect_right(self.starts, pos)

    def lstart(self, pos):
        return self.starts[self.line(pos) - 1]

    def lend(self, pos):
        k = self.text.find("\n", pos)
        return len(self.text) if k < 0 else k

    def tx(self, a, b):
        """Tokens a..b as text: one space wherever the source has any space or comment."""
        t = self.t
        out = []
        for i in range(a, b):
            if i > a and t[i].s > t[i - 1].e:
                out.append(" ")
            out.append(t[i].text)
        return "".join(out)

    def ntx(self, n):
        return self.tx(n.t0, n.t1)

    def indent(self, n):
        return self.text[self.lstart(self.S(n)):self.S(n)]

    def _tail_ok(self, pos):
        rest = self.text[pos:self.lend(pos)].strip()
        return rest == "" or rest.startswith("//") or (rest.startswith("/*") and rest.endswith("*/"))

    def region(self, a, b=None):
        """(start, end) of the lines statements a..b occupy, when they start a line and only a
        comment follows the last; else None.  `end` is the end of the last line, before its newline."""
        b = b or a
        s, e = self.S(a), self.E(b)
        if self.text[self.lstart(s):s].strip() or not self._tail_ok(e):
            return None
        return self.lstart(s), self.lend(e)

    def lines_between(self, s, e):
        return self.text[s:e]

    def guarded(self, s, e):
        """A `//@` marker, `// OPEN` line or preprocessor line inside text[s:e]: never touched."""
        seg = self.text[s:e]
        if re.search(r"^\s*//\s*(@|OPEN)", seg, re.M):
            return True
        return any(s <= a < e for a, _ in self.pp)

    # conventions
    def _style(self):
        t = self.t
        self.sp, self.ksp, self.unit, self.brace, self.bodyoff, self.oneline = " ", "", 3, 0, 3, False
        ifs = [n for n in self.nodes if n.kind in ("if", "for", "while", "switch")]
        for n in ifs:
            p = t[n.t0 + 1]
            self.ksp = " " if p.s > t[n.t0].e else ""
            self.sp = " " if t[n.cond[0]].s > p.e or n.cond[0] == n.cond[1] else ""
            break
        kids = self.body.kids
        if kids and not self.text[self.lstart(self.S(kids[0])):self.S(kids[0])].strip():
            u = len(self.indent(kids[0]).expandtabs(3)) - len(self.indent(self.body).expandtabs(3))
            self.unit = u if u > 0 else 3
        for n in ifs:
            body = n.then if n.kind == "if" else n.body
            if body.kind == "block" and body.kids and self.region(n) and self.indent_ok(body):
                col = len(self.indent(n))
                self.brace = len(self.indent(body)) - col
                self.bodyoff = len(self.indent(body.kids[0])) - col
                break
        else:
            self.brace, self.bodyoff = 0, self.unit
        if self.brace < 0 or self.bodyoff <= 0:
            self.brace, self.bodyoff = 0, self.unit
        for n in self.nodes:
            if n.kind == "if" and n.then.kind in ("continue", "break", "return"):
                self.oneline = self.line(self.S(n.then)) == self.line(self.S(n))
                break

    def indent_ok(self, blk):
        """A block whose braces stand on lines of their own."""
        o, c = self.t[blk.t0], self.t[blk.t1 - 1]
        lo = self.text[self.lstart(o.s):self.lend(o.s)].strip()
        lc = self.text[self.lstart(c.s):self.lend(c.s)].strip()
        return (lo == "{" or lo.startswith("{ //") or lo.startswith("{//")) and \
               (lc == "}" or lc.startswith("} //") or lc.startswith("}//"))

    def kr_ok(self, blk):
        """A block in K&R style: its `{` ends the line of the statement that owns it, its `}` stands on a
        line of its own (`if (c) {` .. `}`)."""
        o, c = self.t[blk.t0], self.t[blk.t1 - 1]
        before = self.text[self.lstart(o.s):o.s].strip()
        lc = self.text[self.lstart(c.s):self.lend(c.s)].strip()
        return bool(before) and self._tail_ok(o.e) and (lc == "}" or lc.startswith("} //") or lc.startswith("}//"))

    def exit_jump(self, n):
        """What running off the end of statement n does, as the jump that does the same: `continue;` (a
        loop's next iteration), `return;` (a void function's end, or a plain `return;` all that follows),
        `return K;` (only `return K;` follows, K a literal: the same value on both paths), or None."""
        p = n.parent
        if p is None:
            return "return;" if n is self.body and self.void else None
        if p.kind in ("for", "while", "do") and p.body is n:
            return "continue;"
        if p.kind == "if":
            return self.exit_jump(p)
        if p.kind != "block":
            return None
        rest = p.kids[p.kids.index(n) + 1:]
        if not rest:
            return self.exit_jump(p)
        if len(rest) == 1 and rest[0].kind == "return":
            r = rest[0]
            v = self.t[r.t0 + 1:r.t1 - 1]
            if v and v[0].text == "-":
                v = v[1:]
            if r.t1 - r.t0 == 2:
                return "return;"
            if len(v) == 1 and (v[0].kind in ("num", "chr") or v[0].text in ("true", "false", "NULL")):
                return self.ntx(r)
        return None

    def kw(self, word, inside):
        return "%s%s(%s%s%s)" % (word, self.ksp, self.sp, inside, self.sp)

    def P(self, inside):
        return "(%s%s%s)" % (self.sp, inside, self.sp)

    # bodies as lines
    def body_lines(self, n):
        """The statements of n (a block's contents, or one statement) as (lines, base column), or None."""
        if n.kind == "block":
            if not n.kids or not (self.indent_ok(n) or self.kr_ok(n)):
                return None
            s = self.lend(self.t[n.t0].s) + 1
            e = self.lstart(self.t[n.t1 - 1].s) - 1
            if e < s or self.region(n.kids[0], n.kids[-1]) is None:
                return None
            return self.text[s:e].split("\n"), len(self.indent(n.kids[0]))
        r = self.region(n)
        if r:
            return self.text[r[0]:r[1]].split("\n"), len(self.indent(n))
        s = self.S(n)
        if not self._tail_ok(self.E(n)):
            return None
        return [self.text[s:self.lend(self.E(n))]], 0

    @staticmethod
    def place(body, ind):
        lines, base = body
        out = []
        for l in lines:
            if not l.strip():
                out.append("")
                continue
            k = 0
            while k < base and k < len(l) and l[k] in " \t":
                k += 1
            out.append(ind + l[k:])
        return "\n".join(out)

    def blocks(self):
        return [n for n in self.nodes if n.kind == "block"]

    def falls_to(self, blk):
        """What reaching the end of this block does: 'continue' (a loop's next iteration), 'end'
        (the function returns), or None."""
        p = blk.parent
        if p is None:
            return "end" if blk is self.body else None
        if p.kind in ("for", "while", "do") and p.body is blk:
            return "continue"
        if p.kind == "block":
            return self.falls_to(p) if p.kids and p.kids[-1] is blk else None
        if p.kind == "if":
            return self.falls_to(p)
        return None

    def mentions(self, name, a=None, b=None):
        """Token indexes of `name` used as a variable (not after . -> ::)."""
        t = self.t
        out = []
        for i in range(self.body.t0 if a is None else a, self.body.t1 if b is None else b):
            if t[i].kind == "id" and t[i].text == name and not (i > 0 and t[i - 1].text in (".", "->", "::")):
                out.append(i)
        return out

    def decls(self):
        """[(node, declarator index)] of every declaration statement and for-init declaration."""
        out = []
        for n in self.nodes:
            if n.decl:
                out.append(n)
        return out

    def declared(self):
        """name -> number of declarations of it in the function (statements, for-inits, parameters)."""
        c = Counter()
        for n in self.nodes:
            if n.decl:
                for d in n.decl.decls:
                    c[self.t[d[0]].text] += 1
            if n.kind == "for":
                fi = self.for_init(n)
                if fi:
                    for d in fi.decls:
                        c[self.t[d[0]].text] += 1
        for p in self.params:
            c[p] += 1
        return c

    def for_init(self, n):
        a, b = n.cond
        semi = next((i for i in range(a, b) if self.t[i].text == ";"), None)
        if semi is None:
            return None
        return parse_decl(self.t, a, semi)

    def const_decl(self, name):
        """Whether the declaration of a local or parameter says const anywhere (types are kept without
        const, so a copy of `const char *argv[]`'s element must not be declared from them)."""
        if self.consts.get(name):
            return True
        for n in self.nodes:
            dd = n.decl or (self.for_init(n) if n.kind == "for" else None)
            if dd and any(self.t[d[0]].text == name for d in dd.decls) and \
                    any(x.text == "const" for x in self.t[dd.a:dd.decls[-1][0]]):
                return True
        return False

    def type_of_name(self, name, pos):
        """The declared type of a local or parameter visible at token pos."""
        best = None
        for n in self.nodes:
            ds = []
            if n.decl:
                ds = n.decl.decls
                dd = n.decl
            elif n.kind == "for":
                fi = self.for_init(n)
                if fi:
                    ds, dd = fi.decls, fi
            for d in ds:
                if self.t[d[0]].text == name and d[0] < pos:
                    scope = n.parent if n.decl else n
                    if scope is None or scope.t0 <= pos < scope.t1:
                        best = norm(self.tx(dd.a, dd.b) + " " + d[1]) + "[]" * _dims(self.t, d[0])
        if best:
            return best
        return self.params.get(name)

    def type_of(self, a, b):
        """The type of the postfix chain t[a:b] (`x`, `a->b.c`, `(*l)[ i ].d`), or None."""
        if self.types is None:
            return None
        t = self.t
        try:
            if t[a].text == "(":
                c = match_close(t, a, b)
                if t[a + 1].text != "*":
                    return None
                ty = _deref(self.type_of(a + 2, c))
                i = c + 1
            elif t[a].kind == "id":
                name = t[a].text
                i = a + 1
                while i + 1 < b and t[i].text == "::":
                    return None
                if name == "this":
                    ty = (self.cls + "*") if self.cls else None
                else:
                    ty = self.type_of_name(name, a)
                    if ty is None and self.cls:
                        r = self.types.members(self.cls)
                        ty = r[0].get(name) if r else None
            else:
                return None
            while i < b and ty is not None:
                x = t[i].text
                if x in (".", "->") and i + 1 < b and t[i + 1].kind == "id":
                    ty = ty.rstrip("&")
                    if x == "->":
                        ty = _deref(ty)
                    elif ty.endswith("*"):
                        return None
                    r = self.types.members(ty) if ty else None
                    ty = r[0].get(t[i + 1].text) if r else None
                    i += 2
                elif x == "[":
                    c = match_close(t, i, b)
                    ty = ty.rstrip("&")
                    if ty.endswith("[]"):
                        ty = ty[:-2]
                    elif ty.endswith("*"):
                        ty = ty[:-1]
                    else:
                        r = self.types.members(ty)
                        ty = r[2].rstrip("&") if r and r[2] else None
                    i = c + 1
                else:
                    return None
            return ty.rstrip("&") if ty else None
        except (ParseError, IndexError):
            return None

    def chain_end(self, a, hi):
        """The end of the postfix chain starting at a: `x`, `x.y`, `x->y[ i ].z`, `(*x)...`."""
        t = self.t
        i = a
        if t[i].text == "(":
            c = match_close(t, i)
            if c + 1 >= hi or t[c + 1].text not in (".", "->", "["):
                return None
            i = c + 1
        elif t[i].kind == "id":
            i += 1
        else:
            return None
        while i < hi:
            if t[i].text in (".", "->") and i + 1 < hi and t[i + 1].kind == "id":
                i += 2
            elif t[i].text == "[":
                i = match_close(t, i) + 1
            else:
                break
        return i


def _deref(ty):
    if ty is None:
        return None
    ty = ty.rstrip("&")
    if ty.endswith("*"):
        return ty[:-1]
    if ty.endswith("[]"):
        return ty[:-2]
    return None


# ---------------------------------------------------------------------------------------------
# negation and joining of conditions

def negations(fn, a, b):
    """Spellings of !(t[a:b]) -> [(tag, text, level)]: `!x` -> x; a comparison flipped (`a >= b`)
    and as `!( a < b )`; else `!x` or `!( c )`."""
    t = fn.t
    if t[a].text == "!" and level(t, a + 1, b) >= 14:
        if t[a + 1].text == "(" and match_close(t, a + 1, b) == b - 1:
            return [("", fn.tx(a + 2, b - 1), level(t, a + 2, b - 1))]
        return [("", fn.tx(a + 1, b), level(t, a + 1, b))]
    ops = top_ops(t, a, b)
    lv = min((o[2] for o in ops), default=15)
    cmp_ = [o for o in ops if o[1] in _FLIP]
    if ops and lv in (8, 9) and len(cmp_) == 1 and all(o[2] >= cmp_[0][2] for o in ops) and \
            sum(1 for o in ops if o[2] == lv) == 1:
        i, op, _ = cmp_[0]
        flipped = fn.tx(a, i) + " " + _FLIP[op] + " " + fn.tx(i + 1, b)
        out = [("flip", flipped, lv), ("not", "!" + fn.P(fn.tx(a, b)), 14)]
        # against zero: `x != 0` -> `!x`, `x == 0` -> `x`
        if op in ("==", "!=") and i + 2 == b and t[i + 1].text in ("0", "NULL", "0.0f", "0.0", "0.0F", "0L"):
            x, xl = fn.tx(a, i), level(t, a, i)
            if op == "==":
                out.append(("zero", x, xl))
            else:
                out.append(("zero", "!" + (x if xl >= 14 else fn.P(x)), 14))
        return out
    if lv >= 14:
        return [("", "!" + fn.tx(a, b), 14)]
    return [("", "!" + fn.P(fn.tx(a, b)), 14)]


def demorgan_negation(fn, a, b):
    """!(t[a:b]) with the negation taken inside a top-level `||` or `&&` (`!a || b <= K` -> `a && b > K`: each operand
    negated in its first spelling, the operator swapped) -> (text, level), or None when t[a:b] is neither."""
    t = fn.t
    ops = top_ops(t, a, b)
    if not ops:
        return None
    lv = min(o[2] for o in ops)
    if lv not in (3, 4):
        return None
    op = "||" if lv == 3 else "&&"
    cut = [o[0] for o in ops if o[2] == lv]
    if any(o[1] != op for o in ops if o[2] == lv):
        return None
    parts = []
    for x, y in zip([a] + [c + 1 for c in cut], cut + [b]):
        neg = negations(fn, x, y)[0]
        parts.append((neg[1], neg[2]))
    other = "&&" if op == "||" else "||"
    return conj(fn, parts, other), 4 if other == "&&" else 3


def wrap(fn, text, lv, need):
    return text if lv >= need else fn.P(text)


def conj(fn, parts, op):
    """parts [(text, level)] joined by && or ||."""
    need = 4 if op == "&&" else 3
    return (" %s " % op).join(wrap(fn, x, lv, need) for x, lv in parts)


def spell(fn, conds, tags=("flip", "not", "zero")):
    """The negations of each condition, as one list per spelling (flip: `a >= b`; not: `!( a < b )`;
    zero: `!x` for `x != 0`) that some condition has; one list when no condition has two."""
    negs = [negations(fn, a, b) for a, b in conds]
    if all(len(n) == 1 for n in negs):
        return [("", [n[0][1:] for n in negs])]
    out = []
    for tag in tags:
        if any(x[0] == tag for n in negs for x in n):
            out.append((tag, [next((x[1:] for x in n if x[0] == tag), n[0][1:]) for n in negs]))
    return out


# ---------------------------------------------------------------------------------------------
# the generators: each appends (kind, line, label, edits) to `out` and counts refusals in `skip`

class Gen:
    def __init__(self, fn, kinds, depth=1):
        self.fn, self.kinds, self.depth = fn, set(kinds), depth
        self.out = []
        self.skip = Counter()
        self.compose = []           # elsereturn's else-if sites inside an if/else arm: (line, label, the if/else's line)

    def add(self, kind, pos, label, edits):
        if kind not in self.kinds:
            return
        fn = self.fn
        for s, e, _ in edits:
            if fn.guarded(s, e):
                self.skip[(kind, "a marker, OPEN or preprocessor line in the way")] += 1
                return
        self.out.append((kind, fn.line(pos), label, edits))

    def refuse(self, kind, why):
        if kind in self.kinds:
            self.skip[(kind, why)] += 1

    def jump(self, n):
        """continue / break / return [X] of a then-branch (maybe braced), as text; else None."""
        if n.kind == "block" and len(n.kids) == 1:
            n = n.kids[0]
        if n.kind in ("continue", "break", "return"):
            return self.fn.ntx(n)
        return None

    def if_jump(self, ind, cond, jt):
        fn = self.fn
        if fn.oneline:
            return ind + fn.kw("if", cond) + " " + jt
        return ind + fn.kw("if", cond) + "\n" + ind + " " * fn.unit + jt

    def gate(self, ind, conds_text, body, nest=False):
        """`if( c ) { body }` (or nested ifs, one per condition) as lines at indentation ind."""
        fn = self.fn
        bl, base = body
        while bl and not bl[0].strip():
            bl = bl[1:]
        while bl and not bl[-1].strip():
            bl = bl[:-1]
        body = (bl, base)
        lines = []
        cur = ind
        heads = conds_text if nest else [conds_text]
        for k, c in enumerate(heads):
            lines.append(cur + fn.kw("if", c))
            if k < len(heads) - 1:
                cur = cur + " " * fn.unit
        bi = cur + " " * fn.brace
        lines.append(bi + "{")
        lines.append(fn.place(body, cur + " " * fn.bodyoff))
        lines.append(bi + "}")
        return "\n".join(lines)

    # ---- if chains, early returns ---------------------------------------------------------
    def chains(self):
        fn = self.fn
        for blk in fn.blocks():
            kids = blk.kids
            i = 0
            while i < len(kids):
                n = kids[i]
                if n.kind == "if" and n.els is None and self.jump(n.then) is not None:
                    jt = self.jump(n.then)
                    j = i
                    while j < len(kids) and kids[j].kind == "if" and kids[j].els is None and self.jump(kids[j].then) == jt:
                        j += 1
                    self.run(blk, kids[i:j], kids[j:], jt)
                    i = j
                else:
                    i += 1
        for blk in fn.blocks():
            self.nest_gate(blk)
        for n in fn.nodes:
            if n.kind == "if" and n.els is None:
                self.and_forms(n)
                self.gate_nest(n)
            if n.kind == "if":
                self.or_forms(n)
                self.ret_pair(n)
        for blk in fn.blocks():
            for k in range(len(blk.kids) - 1):
                a, b = blk.kids[k], blk.kids[k + 1]
                if a.kind == "if" and a.els is None and b.kind == "return":
                    self.ret_then_ret(a, b)
        for n in fn.nodes:
            if n.kind == "return" and n.t1 - n.t0 > 2:
                self.ret_ternary(n)

    def run(self, blk, run, rest, jt):
        fn = self.fn
        t = fn.t
        n = len(run)
        conds = [r.cond for r in run]
        reg = fn.region(run[0], run[-1])
        kind = "ifchain" if n > 1 else "earlyret"
        if reg is None:
            self.refuse(kind, "the if statements do not stand on lines of their own")
            return
        ind = fn.indent(run[0])
        if n > 1:
            parts = [(fn.tx(a, b), level(t, a, b)) for a, b in conds]
            self.add("ifchain", fn.S(run[0]), "join 1-%d with ||" % n,
                     [(reg[0], reg[1], self.if_jump(ind, conj(fn, parts, "||"), jt))])
            if n > 2:
                for k in range(n - 1):
                    r2 = fn.region(run[k], run[k + 1])
                    if r2:
                        self.add("ifchain", fn.S(run[k]), "join %d,%d with ||" % (k + 1, k + 2),
                                 [(r2[0], r2[1], self.if_jump(ind, conj(fn, parts[k:k + 2], "||"), jt))])
        # the gate: the rest of the block under the negated conditions
        if not rest:
            self.refuse(kind, "nothing follows the if (no gate form)")
            return
        ft = fn.falls_to(blk)
        tail = None
        word = jt.split()[0].rstrip(";")
        if word == "continue" and ft == "continue":
            pass
        elif jt.replace(" ", "") == "return;" and ft == "end" and fn.void:
            pass
        elif word == "return" and jt.replace(" ", "") != "return;" and blk is fn.body and rest[-1].kind == "return":
            tail = jt
        elif "earlyblock" in self.kinds and self.jump(rest[-1]) is not None:
            # earlyblock: the rest never falls off its end (it ends in a jump), so the gate with the jump kept after
            # it means the same anywhere: in a case arm, an else-if arm, a nested block (ssParseSquadOrder on
            # 498a2ca^: `if( target == 0 && !none ) return; work; return;` -> `if( target != 0 || none ) { work;
            # return; } return;`, the shipped dead jump)
            tail = jt
            kind = "earlyblock"
        else:
            self.refuse(kind, "the jump does not equal falling off the block's end (gate form)")
            return
        if any(r.kind == "label" for r in rest):
            self.refuse(kind, "a label in the rest of the block")
            return
        re_ = fn.region(rest[-1])
        if re_ is None or fn.region(rest[0]) is None:
            self.refuse(kind, "the rest of the block does not stand on lines of its own")
            return
        bs = fn.lend(fn.E(run[-1])) + 1
        body = (fn.text[bs:re_[1]].split("\n"), len(fn.indent(rest[0])))
        for k in range(1, n + 1):
            kk = "earlyblock" if kind == "earlyblock" else "earlyret" if n == 1 else "ifchain"
            sub = conds[n - k:]
            start = fn.lstart(fn.S(run[n - k]))
            what = "gate" if k == n else "gate last %d" % k
            for tag, negs in spell(fn, sub):
                text = self.gate(ind, conj(fn, negs, "&&"), body)
                if tail:
                    text += "\n" + ind + tail
                self.add(kk, fn.S(run[n - k]), "%s: if( !c%s ) { rest }%s" % (
                    what, " && .." if k > 1 else "", " [%s]" % tag if tag else ""), [(start, re_[1], text)])
            if k > 1:
                parts = [(fn.tx(a, b), level(t, a, b)) for a, b in sub]
                text = self.gate(ind, "!" + fn.P(conj(fn, parts, "||")), body)
                if tail:
                    text += "\n" + ind + tail
                self.add(kk, fn.S(run[n - k]), "%s: if( !( c || .. ) ) { rest }" % what, [(start, re_[1], text)])
                tag, negs = spell(fn, sub)[0]
                text = self.gate(ind, [wrap(fn, x, lv, 1) for x, lv in negs], body, nest=True)
                if tail:
                    text += "\n" + ind + tail
                self.add(kk, fn.S(run[n - k]), "%s: nested ifs { rest }" % what, [(start, re_[1], text)])

    def _jump_ends(self, blk, jt):
        """The jump `jt` does what falling off the end of blk does (continue in a loop body, `return;` at
        the end of a void function)."""
        ft = self.fn.falls_to(blk)
        word = jt.split()[0].rstrip(";")
        return (word == "continue" and ft == "continue") or (jt.replace(" ", "") == "return;" and ft == "end" and self.fn.void)

    def _nest(self, n, jt):
        """n is `if( g ) { if( c1 ) J; .. if( ck ) J; }` (no else, J = jt, nothing else in the block):
        -> [c1 .. ck] conditions, else None."""
        if n.kind != "if" or n.els is not None or n.then.kind != "block" or not n.then.kids:
            return None
        inner = n.then.kids
        if any(k.kind != "if" or k.els is not None or self.jump(k.then) != jt for k in inner):
            return None
        return [k.cond for k in inner]

    def nest_gate(self, blk):
        """A run of jump tests in blk, flat `if( d ) J;` or nested one level `if( g ) { if( c1 ) J; if( c2 ) J; }`
        (at least one nested), followed by the rest of the block, J what falling off the block does ->
        `if( !d && ( !g || ( !c1 && !c2 ) ) ) { rest }`: the rest under the one condition that lets it run;
        the tests are evaluated in the same order and stop at the same place."""
        fn = self.fn
        t = fn.t
        kids = blk.kids
        i = 0
        while i < len(kids):
            n = kids[i]
            jt = self.jump(n.then) if n.kind == "if" and n.els is None else None
            if jt is None and n.kind == "if" and n.els is None and n.then.kind == "block" and n.then.kids:
                jt = self.jump(n.then.kids[0].then) if n.then.kids[0].kind == "if" else None
            if jt is None:
                i += 1
                continue
            j = i
            items = []
            while j < len(kids) and kids[j].kind == "if" and kids[j].els is None:
                if self.jump(kids[j].then) == jt:
                    items.append((kids[j], None))
                else:
                    cs = self._nest(kids[j], jt)
                    if cs is None:
                        break
                    items.append((kids[j], cs))
                j += 1
            if not any(cs for _, cs in items):
                i = max(j, i + 1)
                continue
            self._nest_gate_run(blk, items, kids[j:], jt)
            i = j

    def _nest_gate_run(self, blk, items, rest, jt):
        fn = self.fn
        t = fn.t
        k = "ifchain"
        if not rest:
            self.refuse(k, "nested continue tests: nothing follows them (no gate form)")
            return
        if not self._jump_ends(blk, jt):
            self.refuse(k, "nested continue tests: the jump does not equal falling off the block's end")
            return
        if any(r.kind == "label" for r in rest):
            self.refuse(k, "nested continue tests: a label in the rest of the block")
            return
        reg = fn.region(items[0][0], items[-1][0])
        re_ = fn.region(rest[-1])
        if reg is None or re_ is None or fn.region(rest[0]) is None:
            self.refuse(k, "nested continue tests: the tests or the rest do not stand on lines of their own")
            return
        conds = []
        for n, cs in items:
            conds += [n.cond] + (cs or [])
        ind = fn.indent(items[0][0])
        bs = fn.lend(fn.E(items[-1][0])) + 1
        body = (fn.text[bs:re_[1]].split("\n"), len(fn.indent(rest[0])))
        for tag, negs in spell(fn, conds):
            parts = []
            q = 0
            for n, cs in items:
                g = negs[q]
                q += 1
                if cs is None:
                    parts.append(g)
                    continue
                inner = negs[q:q + len(cs)]
                q += len(cs)
                both = conj(fn, inner, "&&")
                both = (fn.P(both), 15) if len(inner) > 1 else (both, inner[0][1])
                parts.append((conj(fn, [g, both], "||"), 3))
            cond = parts[0][0] if len(parts) == 1 else conj(fn, parts, "&&")
            self.add(k, fn.S(items[0][0]), "nested %s tests (%d) -> if( !g || ( !c && .. ) ) { rest }%s"
                     % (jt.rstrip(";"), len(conds), " [%s]" % tag if tag else ""),
                     [(fn.lstart(fn.S(items[0][0])), re_[1], self.gate(ind, cond, body))])

    def gate_nest(self, n):
        """The reverse of nest_gate: `if( a || ( b && c ) ) { body }` ending a loop body (or a void function)
        -> `if( !a ) { if( !b ) continue; if( !c ) continue; } body`."""
        fn = self.fn
        t = fn.t
        k = "ifchain"
        blk = n.parent if n.parent is not None and n.parent.kind == "block" else None
        if blk is None or blk.kids[-1] is not n:
            return
        a, b = self._unparen(*n.cond)
        ops = top_ops(t, a, b)
        if not ops or min(o[2] for o in ops) != 3:
            return
        ors = [o[0] for o in ops if o[1] == "||"]
        if len(ors) != 1:
            return
        g = (a, ors[0])
        x, y = self._unparen(ors[0] + 1, b)
        iops = top_ops(t, x, y)
        ands = [o[0] for o in iops if o[1] == "&&"] if iops and min(o[2] for o in iops) == 4 else []
        cs = list(zip([x] + [c + 1 for c in ands], ands + [y]))
        ft = fn.falls_to(blk)
        jt = "continue;" if ft == "continue" else ("return;" if ft == "end" and fn.void else None)
        if jt is None:
            self.refuse(k, "a || gate: the if does not end a loop body or a void function")
            return
        reg = fn.region(n)
        body = fn.body_lines(n.then)
        if reg is None or body is None:
            self.refuse(k, "a || gate: the if or its body is not on lines of its own")
            return
        if self._clash(n, blk):
            self.refuse(k, "a || gate: a declaration in the body would clash with one before the if")
            return
        ind = fn.indent(n)
        inside = ind + " " * fn.bodyoff
        for tag, negs in spell(fn, [g] + cs):
            lines = [ind + fn.kw("if", negs[0][0]), ind + " " * fn.brace + "{"]
            lines += [self.if_jump(inside, x_, jt) for x_, _ in negs[1:]]
            lines += [ind + " " * fn.brace + "}", fn.place(body, ind)]
            self.add(k, fn.S(n), "if( a || ( b && .. ) ) { rest } -> if( !a ) { if( !b ) %s .. } rest%s"
                     % (jt.rstrip(";"), " [%s]" % tag if tag else ""), [(reg[0], reg[1], "\n".join(lines))])

    def and_forms(self, n):
        """An if (no else) on `a && b`: the continue / return chain when it ends a loop body or the
        function; nested ifs anywhere.  Nested ifs: one `&&`."""
        fn = self.fn
        t = fn.t
        a, b = n.cond
        ops = top_ops(t, a, b)
        reg = fn.region(n)
        ind = fn.indent(n) if reg else ""
        lv = min((o[2] for o in ops), default=15)
        ands = [o[0] for o in ops if o[1] == "&&"] if lv == 4 else []
        # the operands of the && (or of !( x || y ), as already-negated conditions)
        orneg = None
        if t[a].text == "!" and t[a + 1].text == "(" and match_close(t, a + 1, b) == b - 1:
            iops = top_ops(t, a + 2, b - 1)
            if iops and min(o[2] for o in iops) == 3:
                cut = [o[0] for o in iops if o[1] == "||"]
                orneg = list(zip([a + 2] + [c + 1 for c in cut], cut + [b - 1]))
        operands = list(zip([a] + [c + 1 for c in ands], ands + [b])) if ands else None
        body = fn.body_lines(n.then)
        blk = n.parent if n.parent is not None and n.parent.kind == "block" else None
        # the if ends its block, or only a plain `return;` / `return K;` (K a literal) follows it in the function's
        # body: an if nested in the last arm of the function counts (HudMtrCommand::onRender's
        # `if( a ) { S; if( c ) { REST } }` -> `if( a ) { S; if( !c ) return; REST }`)
        jt = fn.exit_jump(n) if blk is not None else None
        rest = blk.kids[blk.kids.index(n) + 1:] if blk is not None else []
        last = blk is not None and (not rest or (len(rest) == 1 and rest[0].kind == "return" and jt is not None))
        if reg is None or body is None:
            if operands or last:
                self.refuse("ifchain" if operands else "earlyret", "the if or its body is not on lines of its own")
            return
        # earlyblock, the reverse: `if( c ) { work; J } J` (work ends in a jump, the block's only other statement the
        # same jump J) -> `if( !c ) J work`: anywhere (a case arm, an else-if arm)
        if ("earlyblock" in self.kinds and len(rest) == 1 and self.jump(rest[0]) is not None and n.then.kind == "block"
                and n.then.kids and self.jump(n.then.kids[-1]) is not None and fn.region(n, rest[0]) is not None):
            if self._clash(n, blk):
                self.refuse("earlyblock", "a declaration in the body would clash with one before the if")
            else:
                jb = self.jump(rest[0])
                r2 = fn.region(n, rest[0])
                placed = fn.place(body, ind)
                for tag, (neg,) in spell(fn, [n.cond]):
                    self.add("earlyblock", fn.S(n), "if( c ) { work; %s } %s -> if( !c ) %s work%s" % (
                        jb, jb, jb, " [%s]" % tag if tag else ""), [(r2[0], r2[1], self.if_jump(ind, neg[0], jb) + "\n" + placed)])
        # earlyblock, the work without a jump of its own: `if( c ) work; J` (J the block's last statement) -> `if( !c ) J
        # work; J`: the work leaves the if's arm (whole weight; the same jumps).  ChatPlugin::consoleCallback's Say arm
        # (ca4a5e7c): `if( !name || strlen( name ) <= MAX ) post( .. ); break;` -> `if( name && strlen( name ) > MAX )
        # break; post( .. ); break;`
        arm_ = self._arm(n.then)
        if ("earlyblock" in self.kinds and len(rest) == 1 and self.jump(rest[0]) is not None and arm_ and
                arm_[-1].kind not in ("break", "continue", "return", "goto") and fn.region(n, rest[0]) is not None):
            if self._clash(n, blk):
                self.refuse("earlyblock", "a declaration in the body would clash with one before the if")
            else:
                jb = self.jump(rest[0])
                r2 = fn.region(n, rest[0])
                placed = fn.place(body, ind)
                spells = [(tag, neg[0]) for tag, (neg,) in spell(fn, [n.cond])]
                dm = demorgan_negation(fn, *n.cond)
                if dm is not None:
                    spells.append(("demorgan", dm[0]))
                for tag, neg in spells:
                    self.add("earlyblock", fn.S(n), "if( c ) work; %s -> if( !c ) %s work; %s%s" % (
                        jb, jb, jb, " [%s]" % tag if tag else ""),
                        [(r2[0], r2[1], self.if_jump(ind, neg, jb) + "\n" + placed + "\n" + ind + jb)])
        # inverted: if( !c ) continue; body   (the if ends a loop body or the function)
        if last:
            if jt is None:
                self.refuse("earlyret", "the if does not end a loop body or the function (with nothing or a literal returned after it)")
            elif self._clash(n, blk):
                self.refuse("earlyret", "a declaration in the body would clash with one before the if")
            else:
                placed = fn.place(body, ind)
                for tag, (neg,) in spell(fn, [n.cond]):
                    self.add("earlyret", fn.S(n), "if( !c ) %s rest%s" % (jt, " [%s]" % tag if tag else ""),
                             [(reg[0], reg[1], self.if_jump(ind, neg[0], jt) + "\n" + placed)])
                if operands:
                    for tag, negs in spell(fn, operands):
                        chain = "\n".join(self.if_jump(ind, x, jt) for x, _ in negs)
                        self.add("ifchain", fn.S(n), "if( !a ) %s if( !b ) %s rest%s" % (jt, jt, " [%s]" % tag if tag else ""),
                                 [(reg[0], reg[1], chain + "\n" + placed)])
                    # the splits: the first k tests as guards, the others one block
                    for k in range(1, len(operands)):
                        tag, negs = spell(fn, operands[:k])[0]
                        restc = conj(fn, [(fn.tx(x, y), level(t, x, y)) for x, y in operands[k:]], "&&")
                        guards = "\n".join(self.if_jump(ind, x, jt) for x, _ in negs)
                        self.add("ifchain", fn.S(n), "first %d as if( !a ) %s, then if( .. ) { rest }" % (k, jt),
                                 [(reg[0], reg[1], guards + "\n" + self.gate(ind, restc, body))])
                if orneg:
                    chain = "\n".join(self.if_jump(ind, fn.tx(x, y), jt) for x, y in orneg)
                    self.add("ifchain", fn.S(n), "if( a ) %s if( b ) %s rest" % (jt, jt),
                             [(reg[0], reg[1], chain + "\n" + placed)])
        if operands:
            texts = [wrap(fn, fn.tx(x, y), level(t, x, y), 4) for x, y in operands]
            whole = [fn.tx(*self._unparen(x, y)) for x, y in operands]      # `( a || b )` alone is `if( a || b )`
            # nested, bare and braced; and the first test alone outside
            self.add("ifchain", fn.S(n), "nested ifs if( a ) if( b ) { .. }",
                     [(reg[0], reg[1], self.gate(ind, whole, body, nest=True))])
            lines = []
            cur = ind
            for k, c in enumerate(whole):
                lines.append(cur + fn.kw("if", c))
                if k < len(texts) - 1:
                    lines.append(cur + " " * fn.brace + "{")
                    cur = cur + " " * fn.bodyoff
            close = []
            cc = ind
            for k in range(len(texts) - 1):
                close.insert(0, cc + " " * fn.brace + "}")
                cc = cc + " " * fn.bodyoff
            lines.append(cur + " " * fn.brace + "{")
            lines.append(fn.place(body, cur + " " * fn.bodyoff))
            lines.append(cur + " " * fn.brace + "}")
            self.add("ifchain", fn.S(n), "nested ifs if( a ) { if( b ) { .. } }",
                     [(reg[0], reg[1], "\n".join(lines + close))])
            if len(texts) > 2:
                restc = " && ".join(texts[1:])
                self.add("ifchain", fn.S(n), "nested ifs if( a ) if( b && .. ) { .. }",
                         [(reg[0], reg[1], self.gate(ind, [whole[0], restc], body, nest=True))])
            if len(texts) > 1:
                # gatenest: the LAST test as an if of its own inside, braced (ssAreaRunPartDestructionWalk on
                # f48454b^: `if( .. && ev != 0 && hostile( .. ) ) { work }` -> `if( .. && ev != 0 ) { if( hostile(
                # .. ) ) { work } }`, 856 -> 899 of 901); the reverse is ifchain's nested ifs joined into one &&
                outer = " && ".join(texts[:-1]) if len(texts) > 2 else whole[0]
                i2 = ind + " " * fn.bodyoff
                self.add("gatenest", fn.S(n), "if( a && .. && z ) { .. } -> if( a && .. ) { if( z ) { .. } }",
                         [(reg[0], reg[1], "\n".join([ind + fn.kw("if", outer), ind + " " * fn.brace + "{",
                                                      i2 + fn.kw("if", whole[-1]), i2 + " " * fn.brace + "{",
                                                      fn.place(body, i2 + " " * fn.bodyoff), i2 + " " * fn.brace + "}",
                                                      ind + " " * fn.brace + "}"]))])
        # nested ifs (the whole chain of if-without-else whose body is one if) into one && and one !( .. || .. )
        if n.parent is not None and n.parent.kind == "if" and n.parent.els is None and n.parent.then is n or \
                n.parent is not None and n.parent.kind == "block" and len(n.parent.kids) == 1 and \
                n.parent.parent is not None and n.parent.parent.kind == "if" and n.parent.parent.els is None:
            return                                          # the chain is taken from its outermost if
        chain = [n]
        while True:
            inner = chain[-1].then
            if inner.kind == "block" and len(inner.kids) == 1:
                inner = inner.kids[0]
            if inner.kind == "if" and inner.els is None:
                chain.append(inner)
            else:
                break
        if len(chain) < 2:
            return
        last = chain[-1]
        ib = fn.body_lines(last.then)
        if ib is None:
            self.refuse("ifchain", "the inner if's body is not on lines of its own")
            return
        conds = [c.cond for c in chain]
        parts = [(fn.tx(*c), level(t, *c)) for c in conds]
        heads = [("if( a && b )", conj(fn, parts, "&&"))]
        for tag, negs in spell(fn, conds):
            heads.append(("if( !( !a || !b ) )%s" % (" [%s]" % tag if tag else ""), "!" + fn.P(conj(fn, negs, "||"))))
        for what, head in heads:
            if last.then.kind == "block":
                text = self.gate(ind, head, ib)
            else:
                text = ind + fn.kw("if", head) + "\n" + fn.place(ib, ind + " " * fn.unit)
            self.add("ifchain", fn.S(n), "%d nested ifs as one %s" % (len(chain), what), [(reg[0], reg[1], text)])

    def or_forms(self, n):
        """An if (else or not) on `a && b`: the condition as `!( !a || !b )`; on `!( a || b )`: as `!a && !b`."""
        fn = self.fn
        t = fn.t
        a, b = n.cond
        ops = top_ops(t, a, b)
        if ops and min(o[2] for o in ops) == 4:
            cut = [o[0] for o in ops if o[1] == "&&"]
            operands = list(zip([a] + [c + 1 for c in cut], cut + [b]))
            for tag, negs in spell(fn, operands):
                self.add("ifchain", fn.S(n), "if( a && b ) -> if( !( !a || !b ) )%s" % (" [%s]" % tag if tag else ""),
                         [(t[a].s, t[b - 1].e, "!" + fn.P(conj(fn, negs, "||")))])
        if t[a].text == "!" and t[a + 1].text == "(" and match_close(t, a + 1, b) == b - 1:
            iops = top_ops(t, a + 2, b - 1)
            if iops and min(o[2] for o in iops) == 3:
                cut = [o[0] for o in iops if o[1] == "||"]
                operands = list(zip([a + 2] + [c + 1 for c in cut], cut + [b - 1]))
                for tag, negs in spell(fn, operands):
                    self.add("ifchain", fn.S(n), "if( !( a || b ) ) -> if( !a && !b )%s" % (" [%s]" % tag if tag else ""),
                             [(t[a].s, t[b - 1].e, conj(fn, negs, "&&"))])

    def _clash(self, n, blk):
        """Names the if's block declares at its top level that blk declares before the if."""
        fn = self.fn
        if n.then.kind != "block":
            return False
        mine = {fn.t[d[0]].text for k in n.then.kids if k.decl for d in k.decl.decls}
        before = set()
        for k in blk.kids:
            if k is n:
                break
            if k.decl:
                before |= {fn.t[d[0]].text for d in k.decl.decls}
        return bool(mine & before)

    def _ret_expr(self, n):
        """A `return X;` (maybe braced alone) -> (a, b) of X; else None."""
        if n.kind == "block" and len(n.kids) == 1:
            n = n.kids[0]
        if n.kind == "return" and n.t1 - n.t0 > 2:
            return n.t0 + 1, n.t1 - 1
        return None

    def ret_forms(self, n, c, x, y, reg, have):
        fn = self.fn
        t = fn.t
        ind = fn.indent(n)
        u = " " * fn.unit
        ct = fn.tx(*c)
        xt, yt = fn.tx(*x), fn.tx(*y)
        forms = {
            "else": "%s%s\n%sreturn %s;\n%selse\n%sreturn %s;" % (ind, fn.kw("if", fn.tx(*self._unparen(*c))), ind + u, xt, ind, ind + u, yt),
            "two": "%s%s\n%sreturn %s;\n%sreturn %s;" % (ind, fn.kw("if", fn.tx(*self._unparen(*c))), ind + u, xt, ind, yt),
            "ternary": "%sreturn %s ? %s : %s;" % (ind, wrap(fn, ct, level(t, *c), 3), wrap(fn, xt, level(t, *x), 3),
                                                   wrap(fn, yt, level(t, *y), 3)),
        }
        names = {"else": "if( c ) return a; else return b;", "two": "if( c ) return a; return b;",
                 "ternary": "return c ? a : b;"}
        for k, v in forms.items():
            if k != have:
                self.add("earlyret", fn.S(n), names[k], [(reg[0], reg[1], v)])

    def ret_pair(self, n):
        if n.els is None:
            return
        x, y = self._ret_expr(n.then), self._ret_expr(n.els)
        if not x or not y:
            return
        reg = self.fn.region(n)
        if reg is None:
            self.refuse("earlyret", "the if/else return does not stand on lines of its own")
            return
        self.ret_forms(n, n.cond, x, y, reg, "else")

    def ret_then_ret(self, a, b):
        x, y = self._ret_expr(a.then), self._ret_expr(b)
        if not x or not y:
            return
        reg = self.fn.region(a, b)
        if reg is None:
            self.refuse("earlyret", "the if and return do not stand on lines of their own")
            return
        self.ret_forms(a, a.cond, x, y, reg, "two")

    def ret_ternary(self, n):
        fn = self.fn
        t = fn.t
        a, b = n.t0 + 1, n.t1 - 1
        ops = top_ops(t, a, b)
        q = [o for o in ops if o[1] == "?"]
        if not q or min(o[2] for o in ops) < 2:
            return
        if len(q) != 1 or len([o for o in ops if o[1] == ":"]) != 1:
            self.refuse("earlyret", "a nested ?: in a return")
            return
        qi = q[0][0]
        ci = [o for o in ops if o[1] == ":"][0][0]
        reg = fn.region(n)
        if reg is None:
            self.refuse("earlyret", "the return does not stand on lines of its own")
            return
        self.ret_forms(n, (a, qi), (qi + 1, ci), (ci + 1, b), reg, "ternary")

    # ---- ternaries ------------------------------------------------------------------------
    def ternaries(self):
        fn = self.fn
        t = fn.t
        for blk in fn.blocks():
            kids = blk.kids
            for k, n in enumerate(kids):
                nxt = kids[k + 1] if k + 1 < len(kids) else None
                if n.kind != "simple":
                    continue
                # T x = c ? a : b;   /   L = c ? a : b;
                lhs, rhs, decl = self._assign(n)
                if rhs is not None:
                    ops = top_ops(t, *rhs)
                    q = [o for o in ops if o[1] == "?"]
                    if q and min(o[2] for o in ops) >= 2:
                        if len(q) != 1:
                            self.refuse("ternary", "a nested ?:")
                        else:
                            self.ternary_out(n, lhs, rhs, decl, q[0][0], [o for o in ops if o[1] == ":"][0][0])
                # T x;  if( c ) x = a; else x = b;      T x = b; if( c ) x = a;      L = b; if( c ) L = a;
                if nxt is not None and nxt.kind == "if":
                    self.ternary_in(n, nxt)
            for n in kids:
                if n.kind == "if" and n.els is not None:
                    self.ternary_ifelse(n)

    def _assign(self, n):
        """A simple statement `T x = e;` or `L = e;` -> (lhs text, rhs token range, decl or None)."""
        fn = self.fn
        t = fn.t
        if n.decl:
            if len(n.decl.decls) != 1:
                return None, None, None
            name, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or arr:
                return None, None, None
            return t[name].text, init, n.decl
        ops = top_ops(t, n.t0, n.t1 - 1)
        if not ops or ops[0][1] != "=" or min(o[2] for o in ops) < 2:
            return None, None, None
        i = ops[0][0]
        if not pure(t, n.t0, i):
            return None, None, None
        return fn.tx(n.t0, i), (i + 1, n.t1 - 1), None

    def _scalar(self, decl, name_i):
        fn = self.fn
        t = fn.t
        d = next(x for x in decl.decls if x[0] == name_i)
        if "&" in d[1] or d[1].endswith("const"):
            return False
        if "*" in d[1]:
            return True
        base = [x.text for x in t[decl.a:decl.b] if x.text not in _QUAL]
        if any(x.text == "const" for x in t[decl.a:decl.b]):
            return False
        return bool(base) and (all(w in SCALARS for w in base) or VALUE_CLASS.match(" ".join(base)) is not None)

    def ternary_out(self, n, lhs, rhs, decl, qi, ci):
        fn = self.fn
        t = fn.t
        reg = fn.region(n)
        if reg is None:
            self.refuse("ternary", "the statement does not stand on lines of its own")
            return
        a, b = rhs
        ind = fn.indent(n)
        u = " " * fn.unit
        c, x, y = (a, qi), (qi + 1, ci), (ci + 1, b)
        ct = fn.tx(*self._unparen(*c))
        xt, yt = fn.tx(*x), fn.tx(*y)
        if decl:
            if not self._splittable(decl, decl.decls[0][0]):
                self.refuse("ternary", "a declaration of a class type or reference (no bare form)")
                return
            head = self._head(n, decl.decls[0][0]) + lhs                     # a const scalar loses its const
            first = ind + head + ";\n"
            init = ind + head + " = " + yt + ";\n"
        else:
            first = ""
            init = ind + lhs + " = " + yt + ";\n"
        ifelse = "%s%s%s\n%s%s = %s;\n%selse\n%s%s = %s;" % (first, ind, fn.kw("if", ct), ind + u, lhs, xt, ind, ind + u, lhs, yt)
        self.add("ternary", fn.S(n), "x = c ? a : b -> if( c ) x = a; else x = b;", [(reg[0], reg[1], ifelse)])
        names = set(re.findall(r"\w+", lhs))
        if not (simple(t, *x) and simple(t, *y) and (pure(t, *c) or t[y[0]].kind == "num")):
            self.refuse("ternary", "x = b; if( c ) x = a;: an operand is not plainly side-effect-free")
        elif names & (idents(t, *x) | idents(t, *y) | idents(t, *c)):
            self.refuse("ternary", "x = b; if( c ) x = a;: x appears in c, a or b")
        else:
            text = "%s%s%s\n%s%s = %s;" % (init, ind, fn.kw("if", ct), ind + u, lhs, xt)
            self.add("ternary", fn.S(n), "x = c ? a : b -> x = b; if( c ) x = a;", [(reg[0], reg[1], text)])

    def _single_assign(self, n, lhs):
        """A then/else branch that is just `lhs = e;` -> (a, b) of e."""
        if n.kind == "block" and len(n.kids) == 1:
            n = n.kids[0]
        if n.kind != "simple" or n.decl:
            return None
        l2, rhs, _ = self._assign(n)
        if l2 is None or l2.replace(" ", "") != lhs.replace(" ", ""):
            return None
        return rhs

    def ternary_in(self, n, nif):
        fn = self.fn
        t = fn.t
        if n.decl:
            if len(n.decl.decls) != 1:
                return
            name, ptr, init, ctor, arr = n.decl.decls[0]
            if arr or ctor:
                return
            if not self._scalar(n.decl, name):
                if self._single_assign(nif.then, t[name].text) is not None:
                    self.refuse("ternary", "a declaration of a class type, reference or const")
                return
            lhs = t[name].text
            yr = init
        else:
            lhs, yr, _ = self._assign(n)
            if lhs is None:
                return
        x = self._single_assign(nif.then, lhs)
        if x is None:
            return
        reg = fn.region(n, nif)
        if reg is None:
            self.refuse("ternary", "the statements do not stand on lines of their own")
            return
        ind = fn.indent(n)
        c = nif.cond
        names = set(re.findall(r"\w+", lhs))
        head = (fn.text[fn.S(n):t[n.decl.decls[0][0]].s] + lhs) if n.decl else lhs
        if yr is None:
            # T x; if( c ) x = a; else x = b;
            if nif.els is None:
                return
            y = self._single_assign(nif.els, lhs)
            if y is None:
                return
            if names & idents(t, *c):
                self.refuse("ternary", "x appears in its own condition")
                return
            text = "%s%s = %s ? %s : %s;" % (ind, head, wrap(fn, fn.tx(*c), level(t, *c), 3),
                                             wrap(fn, fn.tx(*x), level(t, *x), 3), wrap(fn, fn.tx(*y), level(t, *y), 3))
            self.add("ternary", fn.S(n), "T x; if( c ) x = a; else x = b; -> T x = c ? a : b;", [(reg[0], reg[1], text)])
            return
        if nif.els is not None:
            return
        # T x = b; if( c ) x = a;  ->  T x = c ? a : b;
        y = yr
        if not (simple(t, *y) and (pure(t, *c) or t[y[0]].kind == "num")):
            self.refuse("ternary", "x = b; if( c ) x = a;: b is evaluated before c and may change")
            return
        if names & (idents(t, *c) | idents(t, *x)):
            self.refuse("ternary", "x = b; if( c ) x = a;: x appears in c or a")
            return
        text = "%s%s = %s ? %s : %s;" % (ind, head, wrap(fn, fn.tx(*c), level(t, *c), 3),
                                         wrap(fn, fn.tx(*x), level(t, *x), 3), wrap(fn, fn.tx(*y), level(t, *y), 3))
        self.add("ternary", fn.S(n), "x = b; if( c ) x = a; -> x = c ? a : b;", [(reg[0], reg[1], text)])

    def ternary_ifelse(self, n):
        fn = self.fn
        t = fn.t
        th = n.then.kids[0] if n.then.kind == "block" and len(n.then.kids) == 1 else n.then
        if th.kind != "simple" or th.decl:
            return
        lhs, x, _ = self._assign(th)
        if lhs is None:
            return
        y = self._single_assign(n.els, lhs)
        if y is None:
            return
        reg = fn.region(n)
        if reg is None:
            self.refuse("ternary", "the if/else does not stand on lines of its own")
            return
        c = n.cond
        text = "%s%s = %s ? %s : %s;" % (fn.indent(n), lhs, wrap(fn, fn.tx(*c), level(t, *c), 3),
                                         wrap(fn, fn.tx(*x), level(t, *x), 3), wrap(fn, fn.tx(*y), level(t, *y), 3))
        self.add("ternary", fn.S(n), "if( c ) x = a; else x = b; -> x = c ? a : b;", [(reg[0], reg[1], text)])

    # ---- struct copies and compound assignment ----------------------------------------------
    def _component(self, n):
        """`D.k OP R;` (or `D->k OP R;`) -> (D tokens (a, b), k, OP, R (a, b), . or ->); else None."""
        fn = self.fn
        t = fn.t
        if n.kind != "simple" or n.decl:
            return None
        ops = top_ops(t, n.t0, n.t1 - 1)
        if not ops or ops[0][2] != 2 or ops[0][1] == ":" or ops[0][1] == "?" or min(o[2] for o in ops) < 2:
            return None
        i, op = ops[0][0], ops[0][1]
        if i - 2 < n.t0 or t[i - 2].text not in (".", "->") or t[i - 1].kind != "id":
            return None
        if not pure(t, n.t0, i) or fn.chain_end(n.t0, i) != i:
            return None
        return (n.t0, i - 2), t[i - 1].text, op, (i + 1, n.t1 - 1), t[i - 2].text

    def _rhs_comp(self, r, k):
        """R == `S.k` or `S->k`: -> (a, b) of S and the selector."""
        t = self.fn.t
        a, b = r
        if b - a >= 3 and t[b - 2].text in (".", "->") and t[b - 1].text == k and self.fn.chain_end(a, b) == b:
            return a, b - 2, t[b - 2].text
        return None

    def _whole(self, d, via):
        """The object a component run stores into or reads from: `d` or `*d`, and its type."""
        fn = self.fn
        if via == ".":
            return fn.tx(*d), fn.type_of(*d)
        return "*" + fn.tx(*d), _deref(fn.type_of(*d))

    def structs(self):
        fn = self.fn
        t = fn.t
        for blk in fn.blocks():
            kids = blk.kids
            k = 0
            while k < len(kids):
                comps = []
                j = k
                while j < len(kids):
                    c = self._component(kids[j])
                    if c is None or (comps and (fn.tx(*c[0]) != fn.tx(*comps[0][0]) or c[2] != comps[0][2]
                                                or c[4] != comps[0][4] or c[1] in [x[1] for x in comps])):
                        break
                    comps.append(c)
                    j += 1
                if len(comps) >= 2:
                    self.comp_run(kids[k:j], comps)
                    k = j
                else:
                    k += 1
            for n in kids:
                self.whole(n)

    def comp_run(self, stmts, comps):
        fn = self.fn
        t = fn.t
        d = comps[0][0]
        op = comps[0][2]
        names = [c[1] for c in comps]
        dt, ty = self._whole(d, comps[0][4])
        fields = fn.types.fields(ty) if fn.types and ty else None
        kind = "structcopy" if op == "=" else "compound"
        if fields is None:
            self.refuse(kind, "component stores: the destination's type is not known")
            return
        if sorted(fields) != sorted(names):
            self.refuse(kind, "component stores do not cover the type's fields")
            return
        reg = fn.region(stmts[0], stmts[-1])
        if reg is None:
            self.refuse(kind, "the stores do not stand on lines of their own")
            return
        ind = fn.indent(stmts[0])
        dmem = dt.lstrip("*") + comps[0][4]
        droot = roots(t, *d)
        srcs = [self._rhs_comp(c[3], c[1]) for c in comps]
        if all(srcs) and len({(fn.tx(s[0], s[1]), s[2]) for s in srcs}) == 1:
            s = srcs[0]
            st, sty = self._whole(s[:2], s[2])
            if norm(sty or "") != norm(ty):
                self.refuse(kind, "component copy: the source's type is not the destination's")
            elif not pure(t, s[0], s[1]):
                self.refuse(kind, "component copy: the source has side effects")
            else:
                self.add(kind, fn.S(stmts[0]), "%sx %s %sx; .. -> %s %s %s;" % (
                    dmem, op, st.lstrip("*") + s[2], dt, op, st), [(reg[0], reg[1], "%s%s %s %s;" % (ind, dt, op, st))])
            return
        vals = {c[1]: c[3] for c in comps}
        if op == "=":
            # d.x = d.x * k; .. (or k * d.x for + and *)  ->  d *= k;
            got, kr = set(), None
            for c in comps:
                v = c[3]
                rops = top_ops(t, *v)
                lo = min((o[2] for o in rops), default=15)
                at = [o for o in rops if o[2] == lo]
                if len(at) != 1 or at[0][1] not in ("+", "-", "*", "/"):
                    break
                o = at[0]
                left, right = fn.tx(v[0], o[0]), fn.tx(o[0] + 1, v[1])
                me = dmem + c[1]
                if left == me:
                    got.add((o[1], right))
                    kr = (o[0] + 1, v[1])
                elif o[1] in ("+", "*") and right == me:
                    got.add((o[1], left))
                    kr = (v[0], o[0])
                else:
                    break
            else:
                if len(got) == 1:
                    o, k = got.pop()
                    if pure(t, *kr) and not (idents(t, *kr) & droot):
                        self.add("compound", fn.S(stmts[0]), "%sx = %sx %s k; .. -> %s %s= k;" % (dmem, dmem, o, dt, o),
                                 [(reg[0], reg[1], "%s%s %s= %s;" % (ind, dt, o, k))])
                    else:
                        self.refuse("compound", "component products: k has side effects or reads the destination")
                    return
        # calls in the values: bcc32 evaluates set()'s arguments right to left, so stores in reverse field order
        # (`p.y = r.top(); p.x = r.right() - w;`) keep their order as `p.set( r.right() - w, r.top() )`
        # (GuiComboPopUp::onRender); an increment or a store in a value never
        rev_ok = op == "=" and names == fields[::-1] if fields else False
        if any((not pure(t, *v) and not (rev_ok and self._calls_only(*v))) or (idents(t, *v) & droot)
               for v in vals.values()):
            self.refuse(kind, "component stores: a value has side effects or reads the destination")
            return
        if op == "=":
            if "set" not in (self._methods(ty) or set()):
                # a record whose fields happen to be all stored (`cells[ r ][ c ].used = 0; .. .object = 0;`)
                self.refuse(kind, "component stores: the type has no set()")
                return
            args = ", ".join(fn.tx(*vals[f]) for f in fields)
            self.add("structcopy", fn.S(stmts[0]), "%s%s = a; .. -> %sset( .. );" % (dmem, comps[0][1], dmem),
                     [(reg[0], reg[1], "%s%sset%s;" % (ind, dmem, fn.P(args)))])
        elif len({fn.tx(*v) for v in vals.values()}) == 1:
            v = list(vals.values())[0]
            self.add("compound", fn.S(stmts[0]), "%sx %s k; .. -> %s %s k;" % (dmem, op, dt, op),
                     [(reg[0], reg[1], "%s%s %s %s;" % (ind, dt, op, fn.tx(*v)))])

    def whole(self, n):
        """`d = s;`, `d op= k;` on a point type -> its component statements; `d.set( a, b, c )` <->
        `d = T( a, b, c )`."""
        fn = self.fn
        t = fn.t
        if n.kind != "simple" or n.decl:
            return
        a, b = n.t0, n.t1 - 1
        ops = top_ops(t, a, b)
        reg = fn.region(n)
        ind = fn.indent(n) if reg else ""
        # d.set( a, b, c );
        e = fn.chain_end(a, b)
        if e and e + 3 <= b and t[e - 1].text == "set" and t[e - 2].text == "." and t[e].text == "(" \
                and match_close(t, e, b + 1) == b - 1 and not ops:
            d = (a, e - 2)
            ty = fn.type_of(*d)
            declared = fn.type_of_name(t[a].text, a) if e - 2 == a + 1 else None
            fields = fn.types.fields(ty) if fn.types and ty else None
            nargs = len([o for o in top_ops(t, e + 1, b - 1) if o[1] == ","]) + 1
            if declared is None or declared.endswith("*"):
                self.refuse("structcopy", "d.set( .. ): d is not a local or parameter with a declared type")
            elif fields is None or nargs != len(fields) or reg is None:
                self.refuse("structcopy", "d.set( .. ): not every field given, or the type is unknown")
            else:
                self.add("structcopy", fn.S(n), "%s.set( .. ) -> %s = %s( .. )" % (fn.tx(*d), fn.tx(*d), declared.rstrip("&")),
                         [(reg[0], reg[1], "%s%s = %s%s;" % (ind, fn.tx(*d), declared.rstrip("&"), fn.P(fn.tx(e + 1, b - 1))))])
                self._set_forms(n, d, e, b, fields, reg, ind)
            return
        if not ops or ops[0][2] != 2 or ops[0][1] in ("?", ":") or min(o[2] for o in ops) < 2:
            return
        i, op = ops[0][0], ops[0][1]
        if not pure(t, a, i) or fn.chain_end(a, i) != i:
            return
        dt = fn.tx(a, i)
        rhs = (i + 1, b)
        if op == "=" and reg and self._corner_set(n, dt, (a, i), rhs, reg, ind):
            return
        # d = T( a, b, c );
        if op == "=" and t[rhs[0]].kind == "id" and rhs[0] + 1 < b and t[rhs[0] + 1].text == "(" \
                and match_close(t, rhs[0] + 1, b) == b - 1:
            declared = fn.type_of_name(t[a].text, a) if i == a + 1 else None
            if declared and norm(declared).rstrip("&") == t[rhs[0]].text and reg:
                self.add("structcopy", fn.S(n), "%s = %s( .. ) -> %s.set( .. )" % (dt, t[rhs[0]].text, dt),
                         [(reg[0], reg[1], "%s%s.set%s;" % (ind, dt, fn.P(fn.tx(rhs[0] + 2, b - 1))))])
            return
        if op not in ("=", "+=", "-=", "*=", "/="):
            return
        ty = fn.type_of(a, i)
        fields = fn.types.fields(ty) if fn.types and ty else None
        if not fields or not all(f in ("x", "y", "z", "w") for f in fields):
            return
        kind = "structcopy" if op == "=" else "compound"
        if reg is None:
            self.refuse(kind, "the statement does not stand on lines of its own")
            return
        if not pure(t, *rhs):
            self.refuse(kind, "d %s e -> components: e has side effects" % op)
            return
        if idents(t, *rhs) & roots(t, a, i):
            self.refuse(kind, "d %s e -> components: e reads d" % op)
            return
        rt = fn.tx(*rhs)
        sty, sel = None, None
        if fn.chain_end(rhs[0], rhs[1]) == rhs[1]:
            sty, sel = fn.type_of(*rhs), rt + "."
        elif t[rhs[0]].text == "*" and fn.chain_end(rhs[0] + 1, rhs[1]) == rhs[1]:
            sty, sel = _deref(fn.type_of(rhs[0] + 1, rhs[1])), fn.tx(rhs[0] + 1, rhs[1]) + "->"
        if sty and norm(sty) == norm(ty):
            parts = ["%s%s.%s %s %s%s;" % (ind, dt, f, op, sel, f) for f in fields]
        elif op != "=" and (t[rhs[0]].kind == "num" and rhs[1] == rhs[0] + 1 or (sty and sty in SCALARS)):
            parts = ["%s%s.%s %s %s;" % (ind, dt, f, op, rt) for f in fields]
        else:
            self.refuse(kind, "d %s e -> components: the type of e is not known" % op)
            return
        self.add(kind, fn.S(n), "%s %s e -> %s.x %s ..; .." % (dt, op, dt, op), [(reg[0], reg[1], "\n".join(parts))])

    # A rectangle's corner (GuiComboPopUp::onRender matched with `q3 = r.lowerR;` for `q3.set( r.right(), r.bottom() );`
    # and `p1.set( .. )` for `p1.y = ..; p1.x = ..;`): RectI's upperL/lowerR, Box2I's fMin/fMax, against set() of the
    # corner's accessors.
    _CORNERS = {"RectI": {("left", "top"): "upperL", ("right", "bottom"): "lowerR"},
                "Box2I": {("left", "top"): "fMin", ("right", "bottom"): "fMax"}}

    def _calls_only(self, a, b):
        """t[a:b] has calls but no assignment, increment, new or delete."""
        t = self.fn.t
        return not any((x.kind == "op" and (x.text in _ASSIGN or x.text in ("++", "--"))) or
                       (x.kind == "id" and x.text in ("new", "delete", "throw")) for x in t[a:b])

    def _accessor_arg(self, s, e):
        """t[s:e] is `X.m()` or `X->m()` -> (X's range, m, the separator) or None."""
        t = self.fn.t
        if e - s < 5 or t[e - 1].text != ")" or t[e - 2].text != "(" or t[e - 3].kind != "id" or \
                t[e - 4].text not in (".", "->"):
            return None
        return (s, e - 4), t[e - 3].text, t[e - 4].text

    def _rect_type(self, a, b, sep):
        ty = self.fn.type_of(a, b)
        if not ty:
            return None
        ty = norm(ty).rstrip("&").strip()
        if sep == "->":
            if not ty.endswith("*"):
                return None
            ty = ty[:-1].strip()
        return ty if ty in self._CORNERS else None

    def _set_forms(self, n, d, e, b, fields, reg, ind):
        """`p.set( A, B )` on a two-field point -> `p.x = A; p.y = B;` and `p.y = B; p.x = A;` (both orders of the two
        stores); `q.set( r.left(), r.top() )` -> `q = r.upperL;` (RectI; Box2I's fMin), `.right(), .bottom()` the other
        corner."""
        fn = self.fn
        t = fn.t
        cuts = [o[0] for o in top_ops(t, e + 1, b - 1) if o[1] == ","]
        if len(cuts) != 1 or len(fields) != 2:
            return
        A, B = (e + 1, cuts[0]), (cuts[0] + 1, b - 1)
        dt = fn.tx(*d)
        fa, fb = fields
        if pure(t, *A) and pure(t, *B):
            ta, tb = fn.tx(*A), fn.tx(*B)
            self.add("structcopy", fn.S(n), "%s.set( a, b ) -> %s.%s = a; %s.%s = b;" % (dt, dt, fa, dt, fb),
                     [(reg[0], reg[1], "%s%s.%s = %s;\n%s%s.%s = %s;" % (ind, dt, fa, ta, ind, dt, fb, tb))])
            self.add("structcopy", fn.S(n), "%s.set( a, b ) -> %s.%s = b; %s.%s = a;" % (dt, dt, fb, dt, fa),
                     [(reg[0], reg[1], "%s%s.%s = %s;\n%s%s.%s = %s;" % (ind, dt, fb, tb, ind, dt, fa, ta))])
        else:
            self.refuse("structcopy", "d.set( a, b ) -> stores: an argument has side effects")
        ga, gb = self._accessor_arg(*A), self._accessor_arg(*B)
        if ga and gb and fn.tx(*ga[0]) == fn.tx(*gb[0]) and ga[2] == gb[2]:
            rty = self._rect_type(ga[0][0], ga[0][1], ga[2])
            corner = self._CORNERS.get(rty, {}).get((ga[1], gb[1])) if rty else None
            if corner:
                src = fn.tx(*ga[0]) + ga[2] + corner
                self.add("structcopy", fn.S(n), "%s.set( r.%s(), r.%s() ) -> %s = %s;" % (dt, ga[1], gb[1], dt, src),
                         [(reg[0], reg[1], "%s%s = %s;" % (ind, dt, src))])

    def _corner_set(self, n, dt, dr, rhs, reg, ind):
        """`q = r.upperL;` (a RectI's or Box2I's corner, q a point) -> `q.set( r.left(), r.top() );`.  -> whether rhs
        is one."""
        fn = self.fn
        t = fn.t
        a, b = rhs
        if b - a < 3 or t[b - 1].kind != "id" or t[b - 2].text not in (".", "->"):
            return False
        rty = self._rect_type(a, b - 2, t[b - 2].text)
        if not rty:
            return False
        got = [k for k, v in self._CORNERS[rty].items() if v == t[b - 1].text]
        if not got:
            return False
        dty = fn.type_of(*dr)
        if not dty or norm(dty).rstrip("&").strip() not in ("Point2I", "Point2F"):
            return False
        obj, sep = fn.tx(a, b - 2), t[b - 2].text
        x, y = got[0]
        self.add("structcopy", fn.S(n), "%s = r.%s; -> %s.set( r.%s(), r.%s() );" % (dt, t[b - 1].text, dt, x, y),
                 [(reg[0], reg[1], "%s%s.set( %s%s%s(), %s%s%s() );" % (ind, dt, obj, sep, x, obj, sep, y))])
        return True

    def compounds(self):
        fn = self.fn
        t = fn.t
        for n in fn.nodes:
            if n.kind != "simple" or n.decl:
                continue
            a, b = n.t0, n.t1 - 1
            ops = top_ops(t, a, b)
            if not ops or ops[0][2] != 2 or ops[0][1] in ("?", ":"):
                continue
            i, op = ops[0][0], ops[0][1]
            if any(o[2] < 2 for o in ops) or not pure(t, a, i):
                continue
            lhs = fn.tx(a, i)
            # an integer destination: bcc32 folds `x = x + d`, `x += d` and `x = d + x` to one `add` (reference/
            # BCC32-ALLOCATOR.md, "Expression folding"), so those are compoundint's (INERT, by name only)
            kd = "compoundint" if self._numcls(a, i) == "int" else "compound"
            if op == "=":
                # x = x OP e;   x = e OP x (+, *)
                rops = top_ops(t, i + 1, b)
                if not rops:
                    continue
                lo = min(o[2] for o in rops)
                at = [o for o in rops if o[2] == lo]
                o0 = at[0]
                if o0[1] not in ("+", "-", "*", "/") or lo < 11:
                    continue
                if fn.tx(i + 1, o0[0]) == lhs and len(at) == 1:
                    e = (o0[0] + 1, b)
                    what = "x = x %s e" % o0[1]
                elif o0[1] in ("+", "*") and len(at) == 1 and fn.tx(o0[0] + 1, b) == lhs:
                    e = (i + 1, o0[0])
                    what = "x = e %s x" % o0[1]
                else:
                    continue
                s, en = t[i].s, t[b].e
                self.add(kd, t[a].s, "%s -> x %s= e" % (what, o0[1]),
                         [(t[i].s, t[b - 1].e, "%s= %s" % (o0[1], fn.tx(*e)))])
            elif op in ("+=", "-=", "*=", "/="):
                e = (i + 1, b)
                o = op[0]
                lv = level(t, *e)
                et = wrap(fn, fn.tx(*e), lv, 12 if o in "+-" else 13)
                self.add(kd, t[a].s, "x %s= e -> x = x %s e" % (o, o),
                         [(t[i].s, t[b - 1].e, "= %s %s %s" % (lhs, o, et))])
                # commuted: x = e + x (and e * x); never for - or /, whose operands do not commute.  The
                # left side is read once either way (it has no side effects: pure, checked above)
                if o in "+*":
                    self.add(kd, t[a].s, "x %s= e -> x = e %s x" % (o, o),
                             [(t[i].s, t[b - 1].e, "= %s %s %s" % (et, o, lhs))])

    # ---- loop variables -----------------------------------------------------------------
    def loopvars(self):
        fn = self.fn
        t = fn.t
        fors = [n for n in fn.nodes if n.kind == "for"]
        declared = fn.declared()
        groups = {}
        for n in fors:
            fi = fn.for_init(n)
            if fi and len(fi.decls) == 1 and fi.decls[0][2]:
                name = t[fi.decls[0][0]].text
                groups.setdefault((name, norm(fn.tx(fi.a, fi.b) + fi.decls[0][1])), []).append((n, fi))
        for (name, ty), loops in groups.items():
            if len(loops) < 2:
                continue
            if declared[name] != len(loops):
                self.refuse("loopvar", "the loop variable is declared elsewhere in the function too")
                continue
            if not self._only_in(name, [n for n, _ in loops]):
                continue
            # the declaration goes before the statement of the innermost block holding every loop
            blk = loops[0][0].parent
            while blk is not None and not (blk.kind == "block" and all(blk.t0 <= n.t0 < blk.t1 for n, _ in loops)):
                blk = blk.parent
            first = next((k for k in blk.kids if k.t0 <= loops[0][0].t0 < k.t1), None) if blk else None
            reg = fn.region(first) if first else None
            if reg is None:
                self.refuse("loopvar", "no statement of its own line to declare the variable before")
                continue
            ind = fn.indent(first)
            fi = loops[0][1]
            head = fn.text[t[fi.a].s:t[fi.decls[0][0]].s]
            edits = [(reg[0], reg[0], "%s%s%s;\n" % (ind, head, name))]
            for n, f in loops:
                edits.append((t[f.a].s, t[f.decls[0][0]].s, ""))
            self.add("loopvar", fn.S(first), "for( T %s .. ) x%d -> T %s; for( %s = .. )" % (name, len(loops), name, name), edits)
        self._counter_per_loop("loopvar")

    def _counter_per_loop(self, k):
        """The reverse of loopvar and sharedcounter: `T i;` used only as the loop variable of two or more
        loops (each assigns it in its for-init, nothing reads it between or after) -> `for( T i ..)` in each."""
        fn = self.fn
        t = fn.t
        fors = [n for n in fn.nodes if n.kind == "for"]
        declared = fn.declared()
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.decl.decls[0][2] or n.decl.decls[0][3] or n.decl.decls[0][4]:
                continue
            name = t[n.decl.decls[0][0]].text
            mine = [f for f in fors if f.cond[0] + 1 < f.cond[1] and t[f.cond[0]].text == name and t[f.cond[0] + 1].text == "="
                    and f.t0 > n.t0]
            if len(mine) < 2 or declared[name] != 1:
                continue
            # `for( i = 0, to = a, from = b; ..)`: a declaration there would declare `to` and `from` as well
            if any(any(o[1] == "," for o in top_ops(t, f.cond[0], self._for_parts(f)[0][1] if self._for_parts(f) else f.cond[1]))
                   for f in mine):
                self.refuse(k, "a for-init with a comma (the declaration would declare the others too)")
                continue
            if not self._only_in(name, mine, skip=n, kind=k):
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "the declaration is not on its own lines")
                continue
            head = fn.text[fn.S(n):t[n.decl.decls[0][0]].s]
            edits = [(reg[0], reg[1] + 1, "")]
            for f in mine:
                edits.append((t[f.cond[0]].s, t[f.cond[0]].s, head))
            self.add(k, fn.S(n), "T %s; for( %s = .. ) x%d -> for( T %s .. )" % (name, name, len(mine), name), edits)

    def _only_in(self, name, loops, skip=None, kind="loopvar"):
        """Every mention of name is inside one of the loops, and no loop is inside another."""
        fn = self.fn
        for i in fn.mentions(name):
            if skip is not None and skip.t0 <= i < skip.t1:
                continue
            if not any(n.t0 <= i < n.t1 for n in loops):
                self.refuse(kind, "the loop variable is used outside its loops")
                return False
        for x in loops:
            for y in loops:
                if x is not y and x.t0 < y.t0 < x.t1:
                    self.refuse(kind, "one of the loops is inside another")
                    return False
        return True

    # ---- sharedcounter: one counter for several loops; one helper local for several loop bodies ----------
    def _decl_place(self, nodes, k):
        """Where `T x;` goes so that it is in scope for every node of `nodes`: before the statement holding
        the first of them in the innermost block holding them all.  -> (offset, indentation) or None."""
        fn = self.fn
        blk = nodes[0].parent
        while blk is not None and not (blk.kind == "block" and all(blk.t0 <= n.t0 < blk.t1 for n in nodes)):
            blk = blk.parent
        if blk is None:
            return None
        if blk.parent is not None and blk.parent.kind == "switch":
            self.refuse(k, "the declaration would go directly in a switch")
            return None
        first = next((x for x in blk.kids if x.t0 <= nodes[0].t0 < x.t1), None)
        reg = fn.region(first) if first else None
        if reg is None:
            self.refuse(k, "no statement of its own line to declare the variable before")
            return None
        return reg[0], fn.indent(first)

    def _top_place(self):
        """After the function's leading declarations: (offset, indentation), or None when it has none."""
        fn = self.fn
        top = []
        for n in fn.body.kids:
            if not n.decl:
                break
            top.append(n)
        r = fn.region(top[-1]) if top else None
        return (r[1] + 1, fn.indent(top[-1])) if r else None

    def sharedcounters(self):
        fn = self.fn
        t = fn.t
        k = "sharedcounter"
        declared = fn.declared()
        # (a) loops with counters of their own -> one counter, declared above the first, named as the first's
        loops = []
        for n in fn.nodes:
            if n.kind != "for":
                continue
            fi = fn.for_init(n)
            if fi and len(fi.decls) == 1 and fi.decls[0][2] and not fi.decls[0][3] and not fi.decls[0][4] and \
                    "&" not in fi.decls[0][1]:
                loops.append((n, fi, t[fi.decls[0][0]].text, norm(fn.tx(fi.a, fi.b) + fi.decls[0][1])))
        sets = []
        for x in range(len(loops)):
            for y in range(x + 1, len(loops)):
                sets.append([loops[x], loops[y]])
        by_type = {}
        for L in loops:
            by_type.setdefault(L[3], []).append(L)
        sets += [g for g in by_type.values() if len(g) > 2]
        # a prefix of one type's loops: the first three when there are more (the first two are a pair above)
        sets += [g[:3] for g in by_type.values() if len(g) > 3]
        alld = self._all_decls()
        for S in sets:
            if len({L[3] for L in S}) != 1:
                self.refuse(k, "the counters' types differ")
                continue
            if len({L[2] for L in S}) == 1 and len(S) == len([L for L in loops if L[2] == S[0][2]]):
                continue                                    # one name already: loopvar's
            if any(a[0] is not b[0] and a[0].t0 < b[0].t0 < a[0].t1 for a in S for b in S):
                self.refuse(k, "one of the loops is inside another")
                continue
            names = {L[2] for L in S}
            place = self._decl_place([L[0] for L in S], k)
            if place is None:
                continue
            # another declaration of a counter's name (another loop's own counter, a block's local) may stay where
            # its scope holds none of these loops and it is not declared in the block the shared counter goes to
            blk = S[0][0].parent
            while blk is not None and not (blk.kind == "block" and all(blk.t0 <= L[0].t0 < blk.t1 for L in S)):
                blk = blk.parent
            ours = {id(L[0]) for L in S}
            others = [(nm, n, sc) for nm, n, sc in alld if nm in names and not (n is not None and id(n) in ours)]
            if any(n is None or any(sc[0] <= L[0].t0 < sc[1] for L in S) or (n.decl and n.parent is blk)
                   for nm, n, sc in others):
                self.refuse(k, "a counter's name is declared elsewhere where the loops would see it")
                continue
            if any(not any(L[0].t0 <= i < L[0].t1 for L in S if L[2] == nm) and
                   not any(o == nm and sc[0] <= i < sc[1] for o, _, sc in others)
                   for nm in names for i in fn.mentions(nm)):
                self.refuse(k, "a counter is used outside its own loop")
                continue
            at, ind = place
            n0, f0, name, _ = S[0]
            head = fn.text[t[f0.a].s:t[f0.decls[0][0]].s]
            edits = [(at, at, "%s%s%s;\n" % (ind, head, name))]
            for n, f, nm, _ in S:
                edits.append((t[f.a].s, t[f.decls[0][0]].s, ""))
                if nm != name:
                    edits += [(t[i].s, t[i].e, name) for i in fn.mentions(nm, n.t0, n.t1)]
            self.add(k, fn.S(n0), "for( T %s .. ) .. for( T %s .. ) -> T %s; both for( %s = .. )%s"
                     % (name, "/".join(sorted(names - {name})) or name, name, name,
                        " (%d loops)" % len(S) if len(S) > 2 else ""), edits)
        # (b) a helper local declared (and initialised) in the bodies of two or more loops -> declared once above
        by = {}
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or not n.decl.decls[0][2] or n.parent is None:
                continue
            L = n.parent.parent if n.parent.kind == "block" else None
            if L is None or L.kind not in ("for", "while", "do") or L.body is not n.parent:
                continue
            by.setdefault(t[n.decl.decls[0][0]].text, []).append(n)
        for name, ns in by.items():
            if len(ns) < 2:
                continue
            if declared[name] != len(ns):
                self.refuse(k, "the helper's name is declared otherwise too")
                continue
            if len({norm(self._head(n, n.decl.decls[0][0], False)) for n in ns}) != 1 or \
                    not self._splittable(ns[0].decl, ns[0].decl.decls[0][0]):
                self.refuse(k, "the helpers' types differ or have no bare form")
                continue
            scopes = [n.parent for n in ns]
            if any(a is not b and a.t0 <= b.t0 < a.t1 for a in scopes for b in scopes):
                self.refuse(k, "one loop body holds another")
                continue
            if any(not any(n.t1 <= i < n.parent.t1 or i == n.decl.decls[0][0] for n in ns) for i in fn.mentions(name)):
                self.refuse(k, "the helper is used outside its loop bodies, or before its declaration")
                continue
            loops_ = [n.parent.parent for n in ns]
            head = self._head(ns[0], ns[0].decl.decls[0][0])
            strip = [(fn.S(n), t[n.decl.decls[0][0]].s, "") for n in ns]
            places = []
            p = self._decl_place(loops_, k)
            if p:
                places.append(("above the first loop", p))
            p2 = self._top_place()
            if p2 and (not p or p2[0] != p[0]) and p2[0] <= fn.S(loops_[0]):
                places.append(("after the leading declarations", p2))
            for where, (at, ind) in places:
                self.add(k, fn.S(ns[0]), "T %s = e; in %d loop bodies -> one T %s; %s" % (name, len(ns), name, where),
                         [(at, at, "%s%s%s;\n" % (ind, head, name))] + strip)
        # (c) a loop with a counter of its own -> the function's counter that other loops assign in their headers
        self._counter_joins(k, declared)
        # the reverse: a counter shared by loops -> one per loop
        self._counter_per_loop(k)

    # ---- splitcounter: a function's counter given to one loop of its own ---------------------------------
    def splitcounters(self):
        """`T i; .. for( i = 0; ..) {..} .. later uses of i` -> the first loop as `for( T i = 0; ..)` with `T i;`
        moved to just after that loop (the later loops keep the function's i); and for each later loop in turn,
        that loop as `for( T i = 0; ..)` (its own i, the function's declaration kept).  The reverse of sharedcounter
        for a counter that is still used after the loop (sharedcounter's reverse wants it used in loops only).
        Refused where the loop's own i could change what is read: i read between its declaration and the first
        loop, read after the loop before it is assigned again, or used in a loop that holds this one."""
        fn = self.fn
        t = fn.t
        k = "splitcounter"
        declared = fn.declared()
        fors = [n for n in fn.nodes if n.kind == "for"]
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.decl.decls[0][2] or n.decl.decls[0][3] or n.decl.decls[0][4]:
                continue
            name_i = n.decl.decls[0][0]
            name = t[name_i].text
            mine = [f for f in fors if f.t0 > n.t0 and f.cond[0] + 1 < f.cond[1] and t[f.cond[0]].text == name
                    and t[f.cond[0] + 1].text == "="]
            if not mine:
                continue
            if declared[name] != 1:
                self.refuse(k, "the counter's name is declared more than once")
                continue
            if not self._splittable(n.decl, name_i):
                self.refuse(k, "the declaration has no form a for-init can take")
                continue
            ms = fn.mentions(name)
            head = fn.text[fn.S(n):t[name_i].s]
            nested = []
            for idx, f in enumerate(mine):
                parts = self._for_parts(f)
                if parts is None or any(o[1] == "," for o in top_ops(t, parts[0][0], parts[0][1])):
                    self.refuse(k, "a for-init with a comma, or no three parts")
                    continue
                if n.parent is not None and not n.parent.t0 <= f.t0 < n.parent.t1:
                    continue
                after = [i for i in ms if i >= f.t1]
                if not after and idx == 0:
                    continue                    # used in this loop only: sharedcounter's reverse or loopvar's
                if after and not (after[0] + 1 < len(t) and t[after[0] + 1].text == "="):
                    self.refuse(k, "the counter is read after the loop before it is assigned again")
                    continue
                outer = f.parent
                held = False
                while outer is not None:
                    if outer.kind in ("for", "while", "do") and any(outer.t0 <= i < outer.t1 and not f.t0 <= i < f.t1
                                                                     for i in ms):
                        held = True
                        break
                    outer = outer.parent
                if held:
                    self.refuse(k, "the loop is inside another loop that uses the counter")
                    continue
                edits = [(t[f.cond[0]].s, t[f.cond[0]].s, head)]
                if self._loop_holding(f, f.t0) and (after or idx > 0):
                    # a nested loop (buildNavigationGrid's lattice inner loops): its own counter under a name of
                    # its own (the function's stays declared for the other loops)
                    new = self._fresh_counter(f)
                    if new is None:
                        self.refuse(k, "no free counter name for the nested loop")
                        continue
                    edits = [(t[f.cond[0]].s, t[f.cond[0]].s, head)] + \
                        [(t[i].s, t[i].e, new) for i in fn.mentions(name, f.t0, f.t1)]
                    self.add(k, fn.S(f), "for( %s = .. ) -> for( T %s = .. ) (a nested loop of %d: its own counter, "
                             "the name is the tool's)" % (name, new, len(mine)), edits)
                    nested.append(edits)
                    continue
                if idx == 0:
                    if any(n.t1 <= i < f.t0 for i in ms):
                        self.refuse(k, "the counter is used between its declaration and the first loop")
                        continue
                    blk = f.parent
                    if blk is None or blk.kind != "block" or blk.parent is not None and blk.parent.kind == "switch":
                        self.refuse(k, "the loop is not a statement of a block of its own")
                        continue
                    if any(not blk.t0 <= i < blk.t1 for i in after):
                        self.refuse(k, "a later use is outside the loop's block")
                        continue
                    nxt = next((x for x in blk.kids if x.t0 >= f.t1), None)
                    reg, rn = fn.region(n), fn.region(nxt) if nxt is not None else None
                    if reg is None or rn is None:
                        self.refuse(k, "the declaration or the statement after the loop is not on lines of its own")
                        continue
                    edits += [(reg[0], reg[1] + 1, ""), (rn[0], rn[0], "%s%s%s;\n" % (fn.indent(nxt), head, name))]
                    what = "T %s; .. for( %s = .. ) -> for( T %s = .. ), T %s; after the loop" % (name, name, name, name)
                else:
                    what = "for( %s = .. ) -> for( T %s = .. ) (loop %d of %d: its own %s)" % (name, name, idx + 1,
                                                                                         len(mine), name)
                self.add(k, fn.S(f), what, edits)
            if len(nested) >= 2 and not any(overlap(x, y) for x, y in itertools.combinations(nested, 2)):
                self.add(k, fn.S(n), "every nested loop counting with %s: a counter of its own (%d loops; the names are "
                         "the tool's)" % (name, len(nested)), [e for x in nested for e in x])
        self._counter_halves(k)

    def _counter_halves(self, k):
        """The reverse of samereg's counter merge: a bare `T i;` that only loops apart count with (`_counter_spans`)
        -> two function counters, `T i; T k;` (k declared right after i, the name the tool's), k counting one part of
        the loops: each loop after the first alone, each run from a loop to the last, and each pair of loops after
        the first while there are at most SPLIT_PAIRS_MAX loops (onConnectionAccepted's k, i, k, i, i, i is the pair
        {1, 3}).  The first loop keeps i, so no partition comes twice."""
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        for n in fn.nodes:
            d = self._merge_decl(n)
            if d is None or d["init"] is not None or d["ref"] or declared[d["name"]] != 1:
                continue
            spans = self._counter_spans(n, d)
            if not spans:
                continue
            outer = sorted(s for s in spans if not any(o != s and o[0] <= s[0] and s[1] <= o[1] for o in spans))
            m = len(outer)
            if m < 2:
                continue
            new = next((c for c in ("k", "j", "n", "m", "i2") if c != d["name"] and not declared[c] and
                        c not in fn.params and not fn.mentions(c)), None)
            reg = fn.region(n)
            if new is None or reg is None:
                self.refuse(k, "no free counter name, or the declaration is not on its own lines")
                continue
            parts = [(j,) for j in range(1, m)] + [tuple(range(j, m)) for j in range(1, m - 1)]
            if m <= SPLIT_PAIRS_MAX:
                parts += list(itertools.combinations(range(1, m), 2))
            seen = set()
            for part in parts:
                if part in seen or len(part) == m:
                    continue
                seen.add(part)
                edits = [(reg[1] + 1, reg[1] + 1, "%s%s%s;\n" % (fn.indent(n), d["head"], new))]
                for j in part:
                    edits += [(t[i].s, t[i].e, new) for i in fn.mentions(d["name"], *outer[j])]
                self.add(k, fn.S(n), "T %s; counting %d loops -> T %s; T %s; %s counting loop%s %s (the name is the "
                         "tool's)" % (d["name"], m, d["name"], new, new, "s" if len(part) > 1 else "",
                                      ", ".join(str(j + 1) for j in part)), edits)

    # ---- incuse: a single use of `n + 1` (`n - 1`), n dead after it, against `n++;` (`n--;`) before ------------
    def _inc_ok(self, name, S, i):
        """name, a local scalar or pointer, is mentioned in statement S only at token i (in an if: only in its
        test), nowhere after S, and no loop holding S mentions it outside S."""
        fn = self.fn
        if name not in self._locals():
            return False
        ty = fn.type_of_name(name, i) or ""
        if not ("*" in ty or (ty and all(w in SCALARS for w in ty.split()) and ty != "bool")):
            return False
        ms = fn.mentions(name)
        if [m for m in ms if S.t0 <= m < S.t1] != [i] or any(m >= S.t1 for m in ms):
            return False
        p = S.parent
        while p is not None:
            if p.kind in ("for", "while", "do") and any(p.t0 <= m < p.t1 and not S.t0 <= m < S.t1 for m in ms):
                return False
            p = p.parent
        return True

    def _whole_operand(self, i, j):
        """Tokens i..j-1 stand as a whole operand: a call's argument, an index, an assignment's or a return's
        right side, a test of their own."""
        t = self.fn.t
        before, after = t[i - 1].text, t[j].text
        return (before in ("(", ",") and after in (")", ",") and (before == "," or _operand_end(t[i - 2]))) or \
            (before == "[" and after == "]") or (before in ("=", "return") and after == ";")

    def incuses(self):
        fn = self.fn
        t = fn.t
        k = "incuse"
        for blk in fn.blocks():
            kids = blk.kids
            if blk.parent is not None and blk.parent.kind == "switch":
                continue
            for j, S in enumerate(kids):
                if S.kind not in ("simple", "return", "if") or (S.kind == "simple" and S.decl is None and
                                                                  t[S.t0].text in ("++", "--")):
                    continue
                lo, hi = S.cond if S.kind == "if" else (S.t0, S.t1)
                rs = fn.region(S)
                if rs is None:
                    continue
                ind = fn.indent(S)
                # forward: `( n + 1 )` -> `n++;` before the statement, `n` in place
                for i in range(lo + 1, hi - 3):
                    if t[i].kind != "id" or t[i - 1].text in (".", "->", "::") or t[i + 1].text not in ("+", "-") or \
                            t[i + 2].text != "1" or t[i + 2].kind != "num":
                        continue
                    name, op = t[i].text, t[i + 1].text
                    if not self._inc_ok(name, S, i):
                        continue
                    if t[i - 1].text == "(" and t[i + 3].text == ")" and not _operand_end(t[i - 2]):
                        span = (t[i - 1].s, t[i + 3].e)
                    elif self._whole_operand(i, i + 3):
                        span = (t[i].s, t[i + 2].e)
                    else:
                        continue
                    stmt = "%s%s%s;\n" % (ind, name, "++" if op == "+" else "--")
                    self.add(k, fn.S(S), "%s %s 1 used once -> %s%s; before it, %s in place" % (name, op, name, op * 2, name),
                             [(rs[0], rs[0], stmt), (span[0], span[1], name)])
                # reverse: `n++;` then the statement's one use of n -> `( n + 1 )` in place
                if j == 0:
                    continue
                P = kids[j - 1]
                if P.kind != "simple" or P.decl or P.t1 - P.t0 != 3:
                    continue
                if t[P.t0].text in ("++", "--") and t[P.t0 + 1].kind == "id":
                    name, op = t[P.t0 + 1].text, t[P.t0].text
                elif t[P.t0].kind == "id" and t[P.t0 + 1].text in ("++", "--"):
                    name, op = t[P.t0].text, t[P.t0 + 1].text
                else:
                    continue
                ms = [m for m in fn.mentions(name, lo, hi)]
                if len(ms) != 1:
                    continue
                i = ms[0]
                if t[i + 1].text in _ASSIGN or t[i + 1].text in ("++", "--") or t[i - 1].text in ("++", "--", "&"):
                    continue
                if not self._inc_ok(name, S, i):
                    continue
                rp = fn.region(P)
                if rp is None:
                    continue
                e = "%s %s 1" % (name, "+" if op == "++" else "-")
                self.add(k, fn.S(P), "%s%s; then %s -> %s in place" % (name, op, name, e if self._whole_operand(i, i + 1) else fn.P(e)),
                         [(rp[0], rp[1] + 1, ""), (t[i].s, t[i].e, e if self._whole_operand(i, i + 1) else fn.P(e))])

    def _fresh_counter(self, f):
        """A counter name for loop f: i, j, k, n or m, free in f's scope -- not mentioned, or only as the counter
        declared in the header of loops that neither hold f nor lie inside it."""
        fn = self.fn
        t = fn.t
        decl_of = {}
        for n in fn.nodes:
            if n.decl:
                for d in n.decl.decls:
                    decl_of.setdefault(t[d[0]].text, []).append(None)
            if n.kind == "for":
                fi = fn.for_init(n)
                if fi:
                    for d in fi.decls:
                        decl_of.setdefault(t[d[0]].text, []).append(n)
        for name in ("i", "j", "k", "n", "m"):
            if name in fn.params:
                continue
            loops = decl_of.get(name, [])
            if any(L is None or L.t0 <= f.t0 < L.t1 or f.t0 <= L.t0 < f.t1 for L in loops):
                continue
            if any(not any(L.t0 <= i < L.t1 for L in loops) for i in fn.mentions(name)):
                continue
            return name
        return None

    def _counter_joins(self, k, declared):
        """A loop with a counter of its own (`for( T i = e; ..)`) counting with the function's `T a;` instead, which
        other loops assign in their headers (buildNavigationGrid's clearing loop on `a`); the declaration moves above
        the loop when it stands below it.  Refused where a's value could cross the loop: the loop inside a loop that
        uses a, a read of a after the loop before a new assignment."""
        fn = self.fn
        t = fn.t
        fors = [n for n in fn.nodes if n.kind == "for"]
        for D in fn.nodes:
            if not D.decl or len(D.decl.decls) != 1 or D.decl.decls[0][2] or D.decl.decls[0][3] or D.decl.decls[0][4] \
                    or D.parent is None or D.parent.kind != "block":
                continue
            a = t[D.decl.decls[0][0]].text
            ty = norm(fn.tx(D.decl.a, D.decl.b) + D.decl.decls[0][1])
            users = [f for f in fors if f.cond[0] + 1 < f.cond[1] and t[f.cond[0]].text == a and t[f.cond[0] + 1].text == "="]
            if not users or declared[a] != 1:
                continue
            ma = fn.mentions(a)
            for L in fors:
                fi = fn.for_init(L)
                if not fi or len(fi.decls) != 1 or not fi.decls[0][2] or fi.decls[0][3] or fi.decls[0][4] or \
                        "&" in fi.decls[0][1]:
                    continue
                i_ = t[fi.decls[0][0]].text
                if i_ == a or norm(fn.tx(fi.a, fi.b) + fi.decls[0][1]) != ty or not (D.parent.t0 <= L.t0 < D.parent.t1):
                    continue
                if declared[i_] != 1:
                    self.refuse(k, "the loop's counter name is declared elsewhere too")
                    continue
                if any(L.t0 <= i < L.t1 for i in ma):
                    continue
                outer = L.parent
                held = False
                while outer is not None:
                    if outer.kind in ("for", "while", "do") and any(outer.t0 <= i < outer.t1 for i in ma):
                        held = True
                    outer = outer.parent
                if held:
                    self.refuse(k, "the loop is inside another loop that uses the function's counter")
                    continue
                later = [i for i in ma if i >= L.t1 and i != D.decl.decls[0][0]]
                if later and not (t[later[0] + 1].text == "=" and t[later[0] - 1].text != "&"):
                    self.refuse(k, "the function's counter is read after the loop before it is assigned again")
                    continue
                edits = [(t[fi.a].s, t[fi.decls[0][0]].s, "")] + [(t[i].s, t[i].e, a) for i in fn.mentions(i_, L.t0, L.t1)]
                what = "for( T %s .. ) -> the function's %s" % (i_, a)
                if D.t0 > L.t0:
                    first = next((x for x in D.parent.kids if x.t0 <= L.t0 < x.t1), None)
                    rd, rf = fn.region(D), fn.region(first) if first is not None else None
                    if rd is None or rf is None:
                        self.refuse(k, "the declaration or the loop is not on lines of its own")
                        continue
                    edits += [(rd[0], rd[1] + 1, ""), (rf[0], rf[0], fn.text[rd[0]:rd[1] + 1])]
                    what += " (T %s; moved above it)" % a
                self.add(k, fn.S(L), what, edits)
                # and the loops nested in others that count with a given counters of their own: one partition of the
                # counters (buildNavigationGrid: the join alone and the two splits alone each score below the text
                # they start from; together they are its MATCH)
                head = fn.text[t[fi.a].s:t[fi.decls[0][0]].s]
                more = []
                for f in users:
                    if not self._loop_holding(f, f.t0):
                        continue
                    nxt = [i for i in ma if i >= f.t1 and i != D.decl.decls[0][0]]
                    if nxt and not (t[nxt[0] + 1].text == "=" and t[nxt[0] - 1].text != "&"):
                        continue
                    new = self._fresh_counter(f)
                    if new is None:
                        continue
                    more.append([(t[f.cond[0]].s, t[f.cond[0]].s, head)] +
                                [(t[i].s, t[i].e, new) for i in fn.mentions(a, f.t0, f.t1)])
                if more and not any(overlap(x, y) for x, y in itertools.combinations([edits] + more, 2)):
                    self.add(k, fn.S(L), "%s, and its %d nested loop%s a counter of their own (the names are the tool's)"
                             % (what, len(more), "" if len(more) == 1 else "s"), edits + [e for m in more for e in m])

    # ---- declarations ---------------------------------------------------------------------
    def declarations(self):
        fn = self.fn
        t = fn.t
        body = fn.body
        top = []
        for n in body.kids:
            if n.decl:
                top.append(n)
            else:
                break
        declared = fn.declared()
        # where a bare declaration goes: after the top run, or before the first statement
        if top:
            r = fn.region(top[-1])
            at = (r[1] + 1) if r else None
            tind = fn.indent(top[-1])
        elif body.kids and fn.region(body.kids[0]):
            at = fn.region(body.kids[0])[0]
            tind = fn.indent(body.kids[0])
        else:
            at = None
        for n in fn.nodes:
            if not n.decl or n in top:
                continue
            if len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            name = t[name_i].text
            if init is None or arr:
                continue
            if t[init[0]].text == "{":
                continue
            if not self._scalar(n.decl, name_i):
                self.refuse("decl", "a declaration of a class type, reference or const (no bare form)")
                continue
            if declared[name] != 1:
                self.refuse("decl", "the name is declared more than once")
                continue
            if any(i < n.t0 for i in fn.mentions(name)):
                self.refuse("decl", "the name is used before its declaration (another object)")
                continue
            if at is None:
                self.refuse("decl", "no place for a declaration at the top")
                continue
            if n.parent is not None and n.parent.parent is not None and n.parent.parent.kind == "switch":
                self.refuse("decl", "a declaration directly in a switch")
                continue
            head = fn.text[fn.S(n):t[name_i].s]
            self.add("decl", fn.S(n), "T %s = e; -> T %s; at the top, %s = e; here" % (name, name, name),
                     [(at, at, "%s%s%s;\n" % (tind, head, name)), (fn.S(n), t[name_i].s, "")])
        # the reverse: a bare declaration at the top first assigned by `x = e;`
        for n in top:
            if len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init or ctor or arr:
                continue
            name = t[name_i].text
            ms = [i for i in fn.mentions(name) if i > n.t1]
            if not ms or declared[name] != 1:
                continue
            first = ms[0]
            st = next((m for m in fn.nodes if m.kind == "simple" and m.t0 == first), None)
            if st is None or st.decl or st.t0 + 1 >= st.t1 or t[st.t0 + 1].text != "=":
                self.refuse("decl", "a bare declaration not first assigned by a statement of its own")
                continue
            if name in idents(t, st.t0 + 2, st.t1):
                continue
            blk = st.parent
            if blk is None or blk.kind != "block" or not all(st.t0 <= i < blk.t1 for i in ms):
                self.refuse("decl", "a bare declaration used outside the block of its first assignment")
                continue
            if blk.parent is not None and blk.parent.kind == "switch":
                self.refuse("decl", "a declaration directly in a switch")
                continue
            reg = fn.region(n)
            if reg is None:
                continue
            head = fn.text[fn.S(n):t[name_i].s]
            self.add("decl", fn.S(st), "T %s; .. %s = e; -> T %s = e;" % (name, name, name),
                     [(reg[0], reg[1] + 1, ""), (fn.S(st), fn.S(st), head)])
        # the order of the top run: adjacent swaps (all pairs when depth > 1)
        pairs = [(k, k + 1) for k in range(len(top) - 1)]
        if self.depth > 1 and len(top) <= 8:
            pairs += [(i, j) for i in range(len(top)) for j in range(i + 2, len(top))]
        for i, j in pairs:
            x, y = top[i], top[j]
            rx, ry = fn.region(x), fn.region(y)
            if rx is None or ry is None:
                self.refuse("decl", "a declaration of the top run is not on its own lines")
                continue
            between = top[i:j + 1]
            names = {t[d[0]].text for m in between for d in m.decl.decls}
            bad = False
            for m in (x, y):
                for d in m.decl.decls:
                    rng = d[2] or d[3]
                    if rng and (not pure(t, *rng)):
                        bad = True
                    if rng and idents(t, *rng) & (names - {t[d[0]].text}):
                        bad = True
            mid = [m for m in between[1:-1]]
            for m in mid:
                for d in m.decl.decls:
                    rng = d[2] or d[3]
                    if rng and idents(t, *rng) & {t[q[0]].text for q in x.decl.decls + y.decl.decls}:
                        bad = True
            if bad:
                self.refuse("decl", "swap: an initialiser calls something or reads the other")
                continue
            tx_, ty_ = fn.text[rx[0]:rx[1]], fn.text[ry[0]:ry[1]]
            self.add("decl", fn.S(x), "swap declarations %s, %s" % (t[x.decl.decls[0][0]].text, t[y.decl.decls[0][0]].text),
                     [(rx[0], rx[1], ty_), (ry[0], ry[1], tx_)])

    # ---- cached expressions ---------------------------------------------------------------
    def _writes(self, a, b, names, reads_memory, plain=False):
        """Why the expression over `names` could change in tokens a..b: an assignment to one of
        them, a store through memory, or a call; None when nothing can.  `plain`: only a store to
        the name itself counts (`x = ..`, `x++`), not one through it (`x->f = ..`)."""
        t = self.fn.t
        for i in range(a, b):
            x = t[i]
            if x.kind == "op" and (x.text in _ASSIGN or x.text in ("++", "--")):
                # the assigned expression: back to the statement's start, roughly
                j = i - 1
                while j >= a and t[j].text not in (";", "{", "}", "(", ","):
                    j -= 1
                lhs = idents(t, j + 1, i) if x.text in _ASSIGN else idents(t, max(a, i - 3), min(b, i + 4))
                if plain:
                    if x.text in _ASSIGN:
                        lhs = {t[i - 1].text} if j + 2 == i else set()
                    else:
                        lhs = {y.text for y in (t[i - 1], t[i + 1] if i + 1 < len(t) else t[i]) if y.kind == "id"}
                if lhs & names:
                    return "a store to one of its operands between the uses"
                if reads_memory and any(t[k].text in ("->", "[", "*", ".") for k in range(j + 1, i)):
                    return "a store through memory"
            if reads_memory and x.kind == "op" and x.text == "(" and i > 0 and \
                    (t[i - 1].kind == "id" and t[i - 1].text not in _NOT_TYPE | {"sizeof", "if", "while", "for", "switch"}):
                return "a call between the uses (could change what it reads)"
            if x.kind == "op" and x.text == "&" and i + 1 < b and t[i + 1].text in names and \
                    not (i + 2 < len(t) and t[i + 2].text == "->"):
                return "its address is taken"
        return None

    def caches(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or arr or not ptr.replace("const", "").strip() in ("*", "&"):
                continue
            name = t[name_i].text
            if declared[name] != 1:
                continue
            a, b = init
            if not pure(t, a, b):
                self.refuse("cache", "a pointer local whose initialiser calls something")
                continue
            uses = [i for i in fn.mentions(name) if i > n.t1 - 1]
            # all uses at once, however many (Vehicle::maybePostRandomChatMessage: `pilotRecord` read at each)
            if len(uses) < 2:
                continue
            if any(t[i + 1].text in _ASSIGN or t[i + 1].text in ("++", "--") or t[i - 1].text in ("&", "++", "--") for i in uses):
                self.refuse("cache", "a pointer local assigned or its address taken")
                continue
            names = idents(t, a, b) - {"this"}
            mem = any(t[k].text in ("->", "[", ".", "*") for k in range(a, b))
            if t[a].text == "&" and all(t[k].kind == "id" or t[k].text in ("->", ".") for k in range(a + 1, b)):
                mem = False
            why = self._writes(n.t1, uses[-1], names, mem)
            if why:
                self.refuse("cache", "a pointer local: " + why)
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse("cache", "the declaration is not on its own lines")
                continue
            lv = level(t, a, b)
            et = fn.tx(a, b)
            edits = [(reg[0], reg[1] + 1, "")]
            for i in uses:
                whole = t[i - 1].text in ("(", ",", "=", "return") and t[i + 1].text in (")", ",", ";")
                edits.append((t[i].s, t[i].e, et if lv >= 15 or whole else fn.P(et)))
            self.add("cache", fn.S(n), "%s %s = e; -> e at its %d uses" % (ptr, name, len(uses)), edits)
        # the reverse: a member access repeated in one block -> one local
        tried = 0
        for blk in fn.blocks():
            if not blk.kids or (blk.parent is not None and blk.parent.kind == "switch"):
                continue                     # a declaration among case labels: a later label would bypass it
            seen = {}
            for i in range(blk.kids[0].t0, blk.kids[-1].t1):
                x = t[i]
                if x.kind != "id" or (i > 0 and t[i - 1].text in (".", "->", "::")) or x.text in _NOT_TYPE:
                    continue
                if i + 1 < len(t) and t[i + 1].text == "(":
                    continue
                e = fn.chain_end(i, blk.t1)
                if e is None:
                    continue
                # every prefix that ends in a member name
                for k in range(i + 1, e):
                    if t[k].text in (".", "->") and k + 2 <= e and (k + 2 == e or t[k + 2].text in (".", "->", "[")):
                        pe = k + 2
                        if pe < len(t) and t[pe].text == "(":
                            continue
                        seen.setdefault(fn.tx(i, pe), []).append((i, pe))
            for key, occ in sorted(seen.items(), key=lambda kv: -len(kv[1])):
                if len(occ) < 2 or tried >= 24:
                    continue
                # occurrences inside a nested block's own run are that block's business
                kid = [next(k for k in blk.kids if k.t0 <= o[0] < k.t1) for o in occ]
                if any(t[o[1]].text in _ASSIGN or t[o[1]].text in ("++", "--") or t[o[0] - 1].text in ("&", "++", "--")
                       for o in occ):
                    continue
                ty = fn.type_of(*occ[0])
                tried += 1
                if ty is None:
                    self.refuse("cache", "a repeated expression whose type is not known")
                    continue
                if ty.endswith("[]"):
                    continue
                first = kid[0]
                why = self._writes(first.t0, occ[-1][0], idents(t, *occ[0]), True)
                if why:
                    self.refuse("cache", "a repeated expression: " + why)
                    continue
                member = t[occ[0][1] - 1].text
                if fn.mentions(member) or declared[member]:
                    self.refuse("cache", "a repeated expression: a local named after its member would clash")
                    continue
                reg = fn.region(first)
                if reg is None:
                    continue
                base = ty.rstrip("*")
                stars = len(ty) - len(base)
                if stars or ty in SCALARS:
                    decl = "%s%s %s%s = %s;\n" % (fn.indent(first), base, "*" * stars, member, key)
                else:
                    decl = "%s%s &%s = %s;\n" % (fn.indent(first), ty, member, key)
                edits = [(reg[0], reg[0], decl)] + [(t[o[0]].s, t[o[1] - 1].e, member) for o in occ]
                self.add("cache", t[occ[0][0]].s, "%s at its %d uses -> one local" % (key[:40], len(occ)), edits)


    # ---- shared helpers of the later kinds ----------------------------------------------------
    def _loose(self, nodes):
        """A `break` or `continue` among nodes that binds to a loop or switch outside them."""
        for top in nodes:
            stack = [(top, False, False)]
            while stack:
                n, in_loop, in_switch = stack.pop()
                if n.kind == "continue" and not in_loop:
                    return True
                if n.kind == "break" and not (in_loop or in_switch):
                    return True
                lp = in_loop or n.kind in ("for", "while", "do")
                sw = in_switch or n.kind == "switch"
                for k in n.kids + [x for x in (n.then, n.els, n.body) if x is not None]:
                    stack.append((k, lp, sw))
        return False

    def _lines_of(self, nodes, ind):
        """Statements (whole lines) re-indented to ind, as text; None when they are not on lines of their own."""
        fn = self.fn
        r = fn.region(nodes[0], nodes[-1])
        if r is None:
            return None
        return fn.place((fn.text[r[0]:r[1]].split("\n"), len(fn.indent(nodes[0]))), ind)

    def _block(self, ind, inner):
        """`{ inner }` at statement indentation ind, in the function's brace style; inner is already
        indented to the body's column (ind + bodyoff)."""
        fn = self.fn
        bi = ind + " " * fn.brace
        return "%s{\n%s\n%s}" % (bi, inner, bi)

    def _inner(self, ind):
        return ind + " " * self.fn.bodyoff

    def _stmt_body(self, n, ind):
        """A loop's or branch's body (block or one statement) re-indented as the contents of a block at ind."""
        fn = self.fn
        bl = fn.body_lines(n)
        if bl is None:
            return None
        lines, base = bl
        while lines and not lines[0].strip():
            lines = lines[1:]
        while lines and not lines[-1].strip():
            lines = lines[:-1]
        return fn.place((lines, base), self._inner(ind))

    # ---- inttype: Int32 / UInt32 against int / unsigned ------------------------------------------
    _INTALT = {"Int32": "int", "long": "int", "signed long": "int", "long int": "int",
               "int": "Int32", "signed": "Int32", "signed int": "Int32",
               "UInt32": "unsigned", "unsigned long": "unsigned", "unsigned long int": "unsigned",
               "unsigned": "UInt32", "unsigned int": "UInt32"}

    def inttypes(self):
        fn = self.fn
        t = fn.t
        for n in fn.nodes:
            dcls = [n.decl] if n.decl else []
            if n.kind == "for":
                fi = fn.for_init(n)
                if fi:
                    dcls.append(fi)
            for d in dcls:
                words = [x.text for x in t[d.a:d.b]]
                if "static" in words or "extern" in words:
                    continue
                i0 = next((i for i in range(d.a, d.b) if t[i].text not in _QUAL), None)
                if i0 is None:
                    continue
                key = " ".join(x.text for x in t[i0:d.b] if x.text != "const")
                alt = self._INTALT.get(key)
                if alt is None:
                    continue
                if any(t[k].text == "const" for k in range(i0, d.b)):
                    self.refuse("inttype", "a const between the type words")
                    continue
                # Int32 is long: `&x` passed as `long *` (ESCSDelegate::onConnectionAccepted), or a pointer or
                # reference declarator, does not convert to int
                self._locals()
                if any(t[x[0]].text in self._addr or "*" in x[1] or "&" in x[1] for x in d.decls):
                    self.refuse("inttype", "its address is taken, or it is a pointer or reference (long * is not int *)")
                    continue
                names = ", ".join(t[x[0]].text for x in d.decls)
                self.add("inttype", t[i0].s, "%s %s -> %s %s" % (key, names, alt, names),
                         [(t[i0].s, t[d.b - 1].e, alt)])

    # ---- decl, more: split in place, C-style top, one declaration for a name declared in sibling scopes
    def _splittable(self, decl, name_i):
        """A declaration `T x = e;` that can be `T x; x = e;`: a scalar, pointer or point/colour value
        (const dropped; a const scalar is never assigned again, so dropping it keeps the meaning)."""
        t = self.fn.t
        d = next(x for x in decl.decls if x[0] == name_i)
        if "&" in d[1] or d[4] or d[3]:
            return False
        if "*" in d[1]:
            return True
        base = [x.text for x in t[decl.a:decl.b] if x.text not in _QUAL and x.text != "const"]
        return bool(base) and (all(w in SCALARS for w in base) or VALUE_CLASS.match(" ".join(base)) is not None)

    def _head(self, n, name_i, drop_const=True):
        """The declaration's text up to the name (`const Point3F *`), const words dropped."""
        fn = self.fn
        h = fn.text[fn.S(n):fn.t[name_i].s]
        if drop_const:
            # the variable's own const only: `const T x`, `T * const p`; never the pointee's (`const char *p`)
            k = h.rfind("*")
            h = h[:k + 1] + re.sub(r"\bconst\s*", "", h[k + 1:]) if k >= 0 else re.sub(r"\bconst\s+", "", h)
        return h

    def decl_more(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        # T x = e;  ->  T x; x = e;  in place, for a point or colour value (an assignment where the
        # initialiser constructs in place); scalars and pointers get the hoists below, to bound the count
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block":
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or t[init[0]].text == "{" or ptr:
                continue
            if VALUE_CLASS.match(" ".join(x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL and x.text != "const")) is None:
                continue
            if not self._splittable(n.decl, name_i):
                if not (ctor or arr):
                    self.refuse("decl", "split in place: a class object or reference (no bare form)")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse("decl", "split in place: the declaration is not on its own lines")
                continue
            name = t[name_i].text
            ind = fn.indent(n)
            had = any(x.text == "const" for x in t[n.decl.a:n.decl.b])
            self.add("decl", fn.S(n), "T %s = e; -> T %s; %s = e; in place%s" % (name, name, name, " (const dropped)" if had else ""),
                     [(reg[0], reg[1], "%s%s%s;\n%s%s = %s;" % (ind, self._head(n, name_i), name, ind, name, fn.tx(*init)))])
        # C style: the declarations of the function's outer block at its top, in source order and reversed
        body = fn.body
        if body.kids and fn.region(body.kids[0]):
            moved = []
            for n in body.kids:
                if not n.decl:
                    continue
                vc = VALUE_CLASS.match(" ".join(x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL and x.text != "const"))
                ok = len(n.decl.decls) == 1 and self._splittable(n.decl, n.decl.decls[0][0]) and \
                    ("*" in n.decl.decls[0][1] or not vc) or all(d[2] is None and d[3] is None for d in n.decl.decls)
                name_i = n.decl.decls[0][0]
                if not ok or fn.region(n) is None or any(declared[t[d[0]].text] != 1 for d in n.decl.decls) or \
                        any(i < n.t0 for d in n.decl.decls for i in fn.mentions(t[d[0]].text)):
                    continue
                if n.decl.decls[0][2] and t[n.decl.decls[0][2][0]].text == "{":
                    continue
                moved.append(n)
            first = body.kids[0]
            lead = [k for k in body.kids if k.decl][:len(moved)]
            if len(moved) >= 2 and any(n.decl.decls[0][2] for n in moved) and not (lead == moved[:len(lead)] and all(
                    not n.decl.decls[0][2] or self._const_init(n) for n in moved)):
                at = fn.region(first)[0]
                ind = fn.indent(first)
                for what, seq, keep in (("in source order", moved, True), ("reversed", moved[::-1], True),
                                        ("in source order, every initialiser split", moved, False)):
                    tops, edits = [], []
                    for n in seq:
                        reg = fn.region(n)
                        d0 = n.decl.decls[0]
                        if d0[2] is None or (keep and self._const_init(n)):
                            tops.append(fn.text[reg[0]:reg[1]].strip())
                            edits.append((reg[0], reg[1] + 1, ""))
                        else:
                            tops.append("%s%s;" % (self._head(n, d0[0]), t[d0[0]].text))
                            edits.append((reg[0], reg[1], "%s%s = %s;" % (fn.indent(n), t[d0[0]].text, fn.tx(*d0[2]))))
                    edits.append((at, at, "".join("%s%s\n" % (ind, x) for x in tops)))
                    self.add("decl", fn.S(first), "C style: the outer block's %d declarations at the top, %s" % (len(seq), what), edits)
        # one bare declaration for a name declared (and initialised) in several sibling scopes
        by = {}
        for n in fn.nodes:
            if n.decl and len(n.decl.decls) == 1 and n.decl.decls[0][2] and n.parent is not None:
                by.setdefault(t[n.decl.decls[0][0]].text, []).append(n)
        for name, ns in by.items():
            if len(ns) < 2:
                continue
            if declared[name] != len(ns):
                self.refuse("decl", "a name declared in several scopes: declared otherwise too (a for or a parameter)")
                continue
            heads = {norm(self._head(n, n.decl.decls[0][0], False)) for n in ns}
            if len(heads) != 1 or not self._splittable(ns[0].decl, ns[0].decl.decls[0][0]):
                self.refuse("decl", "a name declared in several scopes: the types differ or have no bare form")
                continue
            scopes = [n.parent for n in ns]
            if any(a is not b and a.t0 <= b.t0 < a.t1 for a in scopes for b in scopes) or \
                    any(i < ns[0].t0 for i in fn.mentions(name)):
                self.refuse("decl", "a name declared in several scopes: one scope holds another, or the name is used before")
                continue
            top = fn.body.kids[0] if fn.body.kids else None
            if top is None or fn.region(top) is None or any(fn.region(n) is None for n in ns):
                continue
            at, ind = fn.region(top)[0], fn.indent(top)
            edits = [(at, at, "%s%s%s;\n" % (ind, self._head(ns[0], ns[0].decl.decls[0][0]), name))]
            for n in ns:
                edits.append((fn.S(n), t[n.decl.decls[0][0]].s, ""))
            self.add("decl", fn.S(ns[0]), "T %s = e; in %d scopes -> one T %s; at the top" % (name, len(ns), name), edits)

    def _const_init(self, n):
        t = self.fn.t
        d = n.decl.decls[0]
        if d[2] is None:
            return True
        a, b = d[2]
        if t[a].text == "-":
            a += 1
        return b == a + 1 and (t[a].kind in ("num", "chr") or t[a].text in ("NULL", "true", "false"))

    # ---- retternary: a chain of returns against one nested ?: ------------------------------------
    def _unparen(self, a, b):
        t = self.fn.t
        while b - a >= 2 and t[a].text == "(" and match_close(t, a, b) == b - 1:
            a, b = a + 1, b - 1
        return a, b

    def _ternary(self, a, b):
        """t[a:b] as `c ? x : y` at its top level -> (c, x, y) token ranges; else None."""
        t = self.fn.t
        ops = top_ops(t, a, b)
        if not ops or min(o[2] for o in ops) < 2:
            return None
        qs = [o for o in ops if o[1] in ("?", ":")]
        if not qs or qs[0][1] != "?" or any(o[2] == 2 and o[1] not in ("?", ":") for o in ops):
            return None
        depth = 0
        for o in qs:
            depth += 1 if o[1] == "?" else -1
            if depth == 0:
                return (a, qs[0][0]), (qs[0][0] + 1, o[0]), (o[0] + 1, b)
        return None

    def _tern_text(self, conds, vals):
        """c1 ? v1 : ( c2 ? v2 : v3 ) from conditions and values (token ranges)."""
        fn = self.fn
        t = fn.t
        if not conds:
            return fn.tx(*vals[0]), level(t, *vals[0])
        rest, rl = self._tern_text(conds[1:], vals[1:])
        c, v = conds[0], vals[0]
        return "%s ? %s : %s" % (wrap(fn, fn.tx(*c), level(t, *c), 3), wrap(fn, fn.tx(*v), level(t, *v), 3),
                                 rest if not conds[1:] and rl >= 3 else fn.P(rest)), 2

    def retternaries(self):
        fn = self.fn
        t = fn.t
        # forward: if( a ) return x; [else] if( b ) return y; [else] return z;
        for blk in fn.blocks():
            kids = blk.kids
            for i, n in enumerate(kids):
                if n.kind != "if":
                    continue
                conds, vals, cur, last, endnode = [], [], n, None, n
                while cur is not None:
                    x = self._ret_expr(cur.then)
                    if x is None:
                        conds = None
                        break
                    conds.append(cur.cond)
                    vals.append(x)
                    if cur.els is None:
                        break
                    if cur.els.kind == "if":
                        cur = cur.els
                        continue
                    last = self._ret_expr(cur.els)
                    if last is None:
                        conds = None
                    break
                if not conds:
                    continue
                if last is None:
                    # if( a ) return x; if( b ) return y; .. return z;  (siblings, no else)
                    if n.els is not None:
                        continue
                    if i > 0 and kids[i - 1].kind == "if" and kids[i - 1].els is None and self._ret_expr(kids[i - 1].then):
                        continue                                # taken from the run's first if
                    j = i + 1
                    while j < len(kids) and kids[j].kind == "if" and kids[j].els is None and self._ret_expr(kids[j].then):
                        conds.append(kids[j].cond)
                        vals.append(self._ret_expr(kids[j].then))
                        j += 1
                    if j < len(kids) and kids[j].kind == "return" and kids[j].t1 - kids[j].t0 > 2:
                        last = (kids[j].t0 + 1, kids[j].t1 - 1)
                        endnode = kids[j]
                if last is None or len(conds) < 2:
                    continue
                reg = fn.region(n, endnode)
                if reg is None:
                    self.refuse("retternary", "the returns do not stand on lines of their own")
                    continue
                text, _ = self._tern_text(conds, vals + [last])
                self.add("retternary", fn.S(n), "%d returns -> return c1 ? a : ( c2 ? b : .. );" % (len(conds) + 1),
                         [(reg[0], reg[1], "%sreturn %s;" % (fn.indent(n), text))])
        # reverse: return c ? x : y; where x or y is itself a ?:
        for n in fn.nodes:
            if n.kind != "return" or n.t1 - n.t0 <= 2:
                continue
            tr = self._ternary(n.t0 + 1, n.t1 - 1)
            if tr is None:
                continue
            c, x, y = tr
            xi, yi = self._unparen(*x), self._unparen(*y)
            if not (self._ternary(*xi) or self._ternary(*yi)):
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse("retternary", "the return does not stand on lines of its own")
                continue
            ind, u = fn.indent(n), " " * fn.unit
            ct = fn.tx(*c)
            two = "%s%s\n%sreturn %s;\n%sreturn %s;" % (ind, fn.kw("if", ct), ind + u, fn.tx(*xi), ind, fn.tx(*yi))
            els = "%s%s\n%sreturn %s;\n%selse\n%sreturn %s;" % (ind, fn.kw("if", ct), ind + u, fn.tx(*xi), ind, ind + u, fn.tx(*yi))
            self.add("retternary", fn.S(n), "return c ? ( ?: ) : ( ?: ); -> if( c ) return ..; return ..;", [(reg[0], reg[1], two)])
            self.add("retternary", fn.S(n), "return c ? ( ?: ) : ( ?: ); -> if( c ) return ..; else return ..;", [(reg[0], reg[1], els)])
            # the whole right-nested chain flattened
            chain, rest = [], (n.t0 + 1, n.t1 - 1)
            while True:
                tr = self._ternary(*self._unparen(*rest))
                if tr is None:
                    break
                chain.append((tr[0], self._unparen(*tr[1])))
                rest = tr[2]
            if len(chain) >= 2:
                lines = ["%s%s\n%sreturn %s;" % (ind, fn.kw("if", fn.tx(*cc)), ind + u, fn.tx(*v)) for cc, v in chain]
                lines.append("%sreturn %s;" % (ind, fn.tx(*self._unparen(*rest))))
                self.add("retternary", fn.S(n), "return c1 ? a : c2 ? b : c; -> %d if-returns and a return" % len(chain),
                         [(reg[0], reg[1], "\n".join(lines))])

    # ---- loopform -------------------------------------------------------------------------------
    def loopforms(self):
        fn = self.fn
        t = fn.t
        for n in fn.nodes:
            if n.kind == "while":
                self._while_to_for(n)
            if n.kind == "for" and self._forever(n):
                self._for_to_while(n)
        for blk in fn.blocks():
            if fn.falls_to(blk) != "continue" and not (blk.parent is not None and blk.parent.kind in ("for", "while", "do")):
                continue
            kids = blk.kids
            if not kids:
                continue
            self._else_break(blk)
            for k in range(len(kids) - 2):
                self._walk_split(blk, k)
            if kids[-1].kind == "for" and self._forever(kids[-1]):
                self._walk_join(blk, kids[-1])

    def _forever(self, n):
        t = self.fn.t
        a, b = n.cond
        return b - a == 2 and t[a].text == ";" and t[a + 1].text == ";"

    def _while_to_for(self, n):
        fn = self.fn
        reg = fn.region(n)
        if reg is None:
            self.refuse("loopform", "the while does not stand on lines of its own")
            return
        ind = fn.indent(n)
        body = self._stmt_body(n.body, ind)
        if body is None:
            self.refuse("loopform", "the while's body is not on lines of its own")
            return
        for tag, (neg,) in spell(fn, [n.cond]):
            inner = self._inner(ind)
            text = "%s%s\n%s" % (ind, fn.kw("for", ";;"), self._block(ind, "%s\n%s" % (
                self.if_jump(inner, neg[0], "break;"), body)))
            self.add("loopform", fn.S(n), "while( c ) { .. } -> for( ;; ) { if( !c ) break; .. }%s" % (" [%s]" % tag if tag else ""),
                     [(reg[0], reg[1], text)])

    def _for_to_while(self, n):
        fn = self.fn
        b = n.body
        if b.kind != "block" or not b.kids or b.kids[0].kind != "if" or b.kids[0].els is not None or \
                self.jump(b.kids[0].then) != "break;" or len(b.kids) < 2:
            return
        reg = fn.region(n)
        if reg is None or fn.region(b.kids[1], b.kids[-1]) is None:
            self.refuse("loopform", "the for( ;; ) does not stand on lines of its own")
            return
        if self._loose(b.kids[1:]) and any(self._loose([k]) for k in b.kids[1:]):
            pass                                            # a break / continue in the rest binds to the same loop either way
        ind = fn.indent(n)
        rest = self._lines_of(b.kids[1:], self._inner(ind))
        for tag, (neg,) in spell(fn, [b.kids[0].cond]):
            self.add("loopform", fn.S(n), "for( ;; ) { if( c ) break; .. } -> while( !c ) { .. }%s" % (" [%s]" % tag if tag else ""),
                     [(reg[0], reg[1], "%s%s\n%s" % (ind, fn.kw("while", neg[0]), self._block(ind, rest)))])

    def _else_break(self, blk):
        """The last statement of a loop body: if( a ) { X } else { Y; break; }  <->  if( !a ) { Y; break; } X."""
        fn = self.fn
        n = blk.kids[-1]
        if n.kind != "if":
            return
        if n.els is not None and n.els.kind == "block" and n.els.kids and n.els.kids[-1].kind == "break" \
                and n.els.kind == "block":
            reg = fn.region(n)
            ind = fn.indent(n) if reg else ""
            y = self._stmt_body(n.els, ind)
            x = fn.body_lines(n.then)
            if reg is None or y is None or x is None:
                self.refuse("loopform", "the if/else with a break does not stand on lines of its own")
                return
            if self._clash(n, blk):
                self.refuse("loopform", "a declaration in the then-branch would clash with one before the if")
                return
            xl = fn.place(x, ind)
            for tag, (neg,) in spell(fn, [n.cond]):
                text = "%s%s\n%s\n%s" % (ind, fn.kw("if", neg[0]), self._block(ind, y), xl)
                self.add("loopform", fn.S(n), "if( a ) { .. } else { ..; break; } -> if( !a ) { ..; break; } ..%s" % (
                    " [%s]" % tag if tag else ""), [(reg[0], reg[1], text)])
        # the reverse: if( c ) { Y; break; } REST  (REST to the end of the loop body)
        kids = blk.kids
        for i, m in enumerate(kids[:-1]):
            if m.kind != "if" or m.els is not None or m.then.kind != "block" or not m.then.kids or \
                    m.then.kids[-1].kind != "break":
                continue
            rest = kids[i + 1:]
            reg = fn.region(m, rest[-1])
            if reg is None or fn.region(m) is None:
                continue
            ind = fn.indent(m)
            y = self._stmt_body(m.then, ind)
            r = self._lines_of(rest, self._inner(ind))
            if y is None or r is None or any(k.kind == "label" for k in rest):
                continue
            for tag, (neg,) in spell(fn, [m.cond]):
                text = "%s%s\n%s\n%selse\n%s" % (ind, fn.kw("if", neg[0]), self._block(ind, r), ind, self._block(ind, y))
                self.add("loopform", fn.S(m), "if( c ) { ..; break; } rest -> if( !c ) { rest } else { ..; break; }%s" % (
                    " [%s]" % tag if tag else ""), [(reg[0], reg[1], text)])

    def _walk_split(self, blk, k):
        """In a loop body: while( A && B ) S; if( A ) continue; REST  ->
        for( ;; ) { if( A ) { if( !B ) break; S } else { REST break; } }  (Damage::applyDamageToNodeParts)."""
        fn = self.fn
        t = fn.t
        kids = blk.kids
        w, f = kids[k], kids[k + 1]
        if w.kind != "while" or f.kind != "if" or f.els is not None or self.jump(f.then) != "continue;":
            return
        ops = top_ops(t, *w.cond)
        ands = [o for o in ops if o[1] == "&&"]
        if len(ands) != 1 or min(o[2] for o in ops) != 4:
            return
        A, B = (w.cond[0], ands[0][0]), (ands[0][0] + 1, w.cond[1])
        if fn.tx(*A) != fn.tx(*self._unparen(*f.cond)) and fn.tx(*A) != fn.tx(*f.cond):
            return
        rest = kids[k + 2:]
        if self._loose(rest) or self._loose([w.body]) or any(x.kind == "label" for x in rest):
            self.refuse("loopform", "a break or continue in the rest would bind to the new loop")
            return
        reg = fn.region(w, rest[-1])
        ind = fn.indent(w) if reg else ""
        inner = self._inner(ind)
        s = self._stmt_body(w.body, inner)
        r = self._lines_of(rest, self._inner(inner))
        if reg is None or s is None or r is None:
            self.refuse("loopform", "the walk and the rest do not stand on lines of their own")
            return
        tail = "" if rest[-1].kind in ("return",) else "\n%sbreak;" % self._inner(inner)
        for tag, (nb,) in spell(fn, [B]):
            then = "%s\n%s" % (self.if_jump(self._inner(inner), nb[0], "break;"), s)
            text = "%s%s\n%s" % (ind, fn.kw("for", ";;"), self._block(ind, "%s%s\n%s\n%selse\n%s" % (
                inner, fn.kw("if", fn.tx(*A)), self._block(inner, then), inner, self._block(inner, r + tail))))
            self.add("loopform", fn.S(w), "while( a && b ) s; if( a ) continue; rest -> for( ;; ) { if( a ) { if( !b ) break; s } "
                     "else { rest break; } }%s" % (" [%s]" % tag if tag else ""), [(reg[0], reg[1], text)])

    def _walk_join(self, blk, n):
        """The reverse of _walk_split, for a for( ;; ) that ends a loop body."""
        fn = self.fn
        b = n.body
        if b.kind != "block" or len(b.kids) != 1 or b.kids[0].kind != "if" or b.kids[0].els is None:
            return
        i = b.kids[0]
        th, el = i.then, i.els
        if th.kind != "block" or el.kind != "block" or len(th.kids) < 2 or len(el.kids) < 2 or el.kids[-1].kind != "break":
            return
        g = th.kids[0]
        if g.kind != "if" or g.els is not None or self.jump(g.then) != "break;":
            return
        rest = el.kids[:-1]
        if self._loose(rest) or self._loose(th.kids[1:]):
            self.refuse("loopform", "a break or continue inside would bind differently outside the for( ;; )")
            return
        reg = fn.region(n)
        if reg is None:
            return
        ind = fn.indent(n)
        s = self._lines_of(th.kids[1:], self._inner(ind))
        r = self._lines_of(rest, ind)
        if s is None or r is None:
            return
        A = fn.tx(*i.cond)
        for tag, (nc,) in spell(fn, [g.cond]):
            cond = conj(fn, [(A, level(fn.t, *i.cond)), nc], "&&")
            text = "%s%s\n%s\n%s\n%s" % (ind, fn.kw("while", cond), self._block(ind, s), self.if_jump(ind, A, "continue;"), r)
            self.add("loopform", fn.S(n), "for( ;; ) { if( a ) { if( b ) break; s } else { rest break; } } -> "
                     "while( a && !b ) s; if( a ) continue; rest%s" % (" [%s]" % tag if tag else ""), [(reg[0], reg[1], text)])

    # ---- emptysize: v.size() == 0 against v.empty() -----------------------------------------------
    def _chain_start(self, j):
        """The first token of the postfix chain that ends just before token j (`a->b[ i ].c`)."""
        t = self.fn.t
        k = j - 1
        while k >= 0:
            if t[k].text in ("]", ")"):
                d = 0
                while k >= 0:
                    if t[k].text in ("]", ")"):
                        d += 1
                    elif t[k].text in ("[", "("):
                        d -= 1
                        if d == 0:
                            break
                    k -= 1
                if k < 0:
                    return None
                if t[k].text == "(":                        # `( *x )` opens the chain; a call is not one
                    if k > 0 and t[k - 1].kind == "id":
                        return None
                    return k
                k -= 1
                continue
            if t[k].kind == "id":
                if k > 0 and t[k - 1].text in (".", "->"):
                    k -= 2
                    continue
                return k
            return None
        return None

    def emptysizes(self):
        fn = self.fn
        t = fn.t
        for i in range(fn.body.t0, fn.body.t1 - 3):
            w = t[i].text
            if w not in ("size", "empty") or t[i - 1].text not in (".", "->") or t[i + 1].text != "(" or t[i + 2].text != ")":
                continue
            s = self._chain_start(i - 1)
            if s is None:
                continue
            obj = (s, i - 1)
            ty = fn.type_of(*obj)
            if ty is not None and t[i - 1].text == "->":
                ty = _deref(ty)
            have = self._methods(ty) if ty else None
            if have is None:
                self.refuse("emptysize", "the object's type is not known")
                continue
            if not {"size", "empty"} <= have:
                self.refuse("emptysize", "the type has no %s()" % ("empty" if w == "size" else "size"))
                continue
            x = fn.tx(s, i - 1) + t[i - 1].text
            e = i + 3
            nxt = t[e].text if e < len(t) else ";"
            ends = (")", "&&", "||", ";", "?", ",", ":")
            bang = s > 0 and t[s - 1].text == "!" and not _operand_end(t[s - 2])
            if w == "size":
                if nxt in ("==", "!=", ">") and e + 2 < len(t) and t[e + 1].text == "0" and t[e + 2].text in ends:
                    new = ("%sempty()" if nxt == "==" else "!%sempty()") % x
                    self.add("emptysize", t[s].s, "%ssize() %s 0 -> %s" % (x, nxt, new), [(t[s].s, t[e + 1].e, new)])
                elif bang and nxt in ends:
                    self.add("emptysize", t[s].s, "!%ssize() -> %sempty()" % (x, x), [(t[s - 1].s, t[e - 1].e, "%sempty()" % x)])
                elif nxt == ")" and t[s - 1].text == "(" and s >= 2 and t[s - 2].text in ("if", "while") and \
                        fn.text[t[s - 1].s:t[s].s].strip() == "(":
                    self.add("emptysize", t[s].s, "if( %ssize() ) -> if( !%sempty() )" % (x, x), [(t[s].s, t[e - 1].e, "!%sempty()" % x)])
            else:
                if bang and nxt in ends:
                    for new in ("%ssize() != 0" % x, "%ssize()" % x):
                        self.add("emptysize", t[s].s, "!%sempty() -> %s" % (x, new), [(t[s - 1].s, t[e - 1].e, new)])
                elif nxt in ends:
                    for new in ("%ssize() == 0" % x, "!%ssize()" % x):
                        lv_ok = new.startswith("!") or not (s > 0 and t[s - 1].text in ("!", "-", "~", "*", "&"))
                        if lv_ok:
                            self.add("emptysize", t[s].s, "%sempty() -> %s" % (x, new), [(t[s].s, t[e - 1].e, new)])

    def _methods(self, cname, seen=None):
        """The member function names of a class (and its bases) found in the headers; None if not found."""
        types = self.fn.types
        if types is None or cname is None:
            return None
        cname = norm(cname).rstrip("&")
        if cname.endswith("*"):
            return None
        seen = seen or set()
        if cname in seen:
            return set()
        seen.add(cname)
        base = re.match(r"^([\w:]+)", cname)
        base = base.group(1).split("::")[-1] if base else cname
        hit = types._class(base)
        if hit is None:
            td = types.local[1].get(base) or types.typedefs.get(base)
            return self._methods(norm(td), seen) if td and td != base else None
        text, brace, tparam, bases = hit[:4]
        body = text[brace:_brace_end(text, brace)]
        out = set(re.findall(r"\b(\w+)\s*\([^;{}]*\)\s*(?:const\s*)?[;{]", body))
        for b in bases:
            r = self._methods(norm(b), seen)
            if r:
                out |= r
        return out

    # ---- indexwalk: a walking pointer against indexing with the loop's counter -------------------------
    def _counter(self, n):
        """A for( T i = 0 / i = 0; i < N; i++ [, ..] ): -> (name of i, increment token range); else None."""
        t = self.fn.t
        a, b = n.cond
        semis = [k for k in range(a, b) if t[k].text == ";" and not any(t[j].text in ("(", "[") and
                                                                         match_close(t, j) > k for j in range(a, k))]
        if len(semis) != 2:
            return None
        init = (a, semis[0])
        if init[1] - init[0] >= 3 and t[init[1] - 2].text == "=" and t[init[1] - 1].text == "0":
            i = t[init[1] - 3].text
        else:
            return None
        inc = (semis[1] + 1, b)
        return i, inc

    def indexwalks(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        for blk in fn.blocks():
            for k, n in enumerate(blk.kids):
                if n.kind != "for":
                    continue
                cnt = self._counter(n)
                if cnt is None:
                    continue
                i, inc = cnt
                incs = [fn.tx(x, y) for x, y in self._commas(*inc)]
                body = n.body
                # forward: T *p = a; for( ..; i++, p++ ) { .. *p .. p->m .. }  ->  a[ i ]
                prev = blk.kids[k - 1] if k else None
                if prev is not None and prev.decl and len(prev.decl.decls) == 1 and "*" in prev.decl.decls[0][1] \
                        and prev.decl.decls[0][2]:
                    p = t[prev.decl.decls[0][0]].text
                    if any(x.replace(" ", "") in (p + "++", "++" + p) for x in incs) and \
                            any(x.replace(" ", "") in (i + "++", "++" + i) for x in incs):
                        self._walk_to_index(blk, prev, n, p, i, inc, declared)
                    elif any(x.replace(" ", "") in (i + "++", "++" + i) for x in incs) and len(incs) == 1:
                        self._postinc_to_index(blk, prev, n, p, i, declared)
                # reverse: a[ i ] in the body -> a walking pointer
                if any(x.replace(" ", "") in (i + "++", "++" + i) for x in incs) and len(incs) == 1:
                    self._index_to_walk(n, i, inc, declared)

    def _commas(self, a, b):
        t = self.fn.t
        cut = [o[0] for o in top_ops(t, a, b) if o[1] == ","]
        return list(zip([a] + [c + 1 for c in cut], cut + [b]))

    def _walk_to_index(self, blk, d, n, p, i, inc, declared):
        fn = self.fn
        t = fn.t
        a0, a1 = d.decl.decls[0][2]
        if not all(t[x].kind == "id" or t[x].text in (".", "->") for x in range(a0, a1)) or t[a0].text == "this":
            self.refuse("indexwalk", "the pointer's start is not an array or pointer named plainly")
            return
        arr = fn.tx(a0, a1)
        if declared[p] != 1:
            self.refuse("indexwalk", "the pointer is declared more than once")
            return
        uses = fn.mentions(p)
        edits = []
        for u in uses:
            if d.t0 <= u < d.t1:
                continue
            if not (n.t0 <= u < n.t1):
                self.refuse("indexwalk", "the pointer is used outside its loop")
                return
            if inc[0] <= u < inc[1]:
                continue
            if t[u - 1].text == "*" and not _operand_end(t[u - 2]) and t[u + 1].text not in ("++", "--", "[", "(", "->", "."):
                edits.append((t[u - 1].s, t[u].e, "%s[ %s ]" % (arr, i)))
            elif t[u + 1].text == "->":
                edits.append((t[u].s, t[u + 1].e, "%s[ %s ]." % (arr, i)))
            else:
                self.refuse("indexwalk", "the pointer is used other than as *p or p->")
                return
        if any(t[m - 1].text in ("++", "--") or t[m + 1].text in _ASSIGN or t[m + 1].text in ("++", "--")
               for m in fn.mentions(i, n.body.t0, n.body.t1)):
            self.refuse("indexwalk", "the counter changes in the loop's body")
            return
        reg = fn.region(d)
        if reg is None or not edits:
            return
        # the increment without the pointer's step
        keep = [(x, y) for x, y in self._commas(*inc) if fn.tx(x, y).replace(" ", "") not in (p + "++", "++" + p)]
        edits.append((t[inc[0]].s, t[inc[1] - 1].e, ", ".join(fn.tx(x, y) for x, y in keep)))
        edits.append((reg[0], reg[1] + 1, ""))
        self.add("indexwalk", fn.S(d), "T *%s = %s; .. *%s, %s++ -> %s[ %s ]" % (p, arr, p, p, arr, i), edits)

    def _postinc_to_index(self, blk, d, n, p, i, declared):
        """T *p = a; for( ..; i++ ) { .. *p++ .. }  ->  a[ i ], once per iteration at the body's top level."""
        fn = self.fn
        t = fn.t
        a0, a1 = d.decl.decls[0][2]
        if not all(t[x].kind == "id" or t[x].text in (".", "->") for x in range(a0, a1)) or t[a0].text == "this":
            return
        uses = [u for u in fn.mentions(p) if u >= d.t1]
        if len(uses) != 1 or declared[p] != 1:
            if uses and all(n.body.t0 <= u < n.body.t1 for u in uses):
                self.refuse("indexwalk", "*p++: the pointer is used more than once in the loop")
            return
        u = uses[0]
        if not (n.body.t0 <= u < n.body.t1) or t[u - 1].text != "*" or _operand_end(t[u - 2]) or t[u + 1].text != "++":
            return
        body = n.body
        kid = self._kid_of(body, u) if body.kind == "block" else (body if body.t0 <= u < body.t1 else None)
        if kid is None or kid.kind != "simple" or self._before(kid.t0, u - 1) or \
                any(m.kind in ("continue", "break", "return", "goto") for m in fn.nodes if body.t0 <= m.t0 < kid.t0):
            self.refuse("indexwalk", "*p++: not evaluated once on every iteration")
            return
        if any(t[m - 1].text in ("++", "--") or t[m + 1].text in _ASSIGN or t[m + 1].text in ("++", "--")
               for m in fn.mentions(i, n.body.t0, n.body.t1)):
            self.refuse("indexwalk", "the counter changes in the loop's body")
            return
        reg = fn.region(d)
        if reg is None:
            return
        arr = fn.tx(a0, a1)
        self.add("indexwalk", fn.S(d), "T *%s = %s; .. *%s++ -> %s[ %s ]" % (p, arr, p, arr, i),
                 [(reg[0], reg[1] + 1, ""), (t[u - 1].s, t[u + 1].e, "%s[ %s ]" % (arr, i))])

    def _deref_of(self, name, nxt):
        """`*name` in place of an element `a[ i ]` whose next token is t[nxt]: parenthesised where a postfix
        operator follows (`( *m_textPtr )->setFont( .. )`, not `*m_textPtr->setFont( .. )`)."""
        t = self.fn.t
        if nxt < len(t) and t[nxt].text in ("->", ".", "[", "(", "++", "--", "->*", ".*"):
            return "(%s*%s%s)" % (self.fn.sp, name, self.fn.sp)
        return "*%s" % name

    def _index_to_walk(self, n, i, inc, declared):
        fn = self.fn
        t = fn.t
        seen = {}
        for k in range(n.body.t0, n.body.t1 - 3):
            if t[k].kind == "id" and t[k + 1].text == "[" and t[k + 2].text == i and t[k + 3].text == "]" and \
                    not (k > 0 and t[k - 1].text in (".", "->", "::")):
                seen.setdefault(t[k].text, []).append(k)
        for arr, occ in seen.items():
            ty = fn.type_of_name(arr, n.t0)
            if ty is None and fn.cls and fn.types:
                r = fn.types.members(fn.cls)
                ty = r[0].get(arr) if r else None
            el = _deref(ty) if ty and ty.rstrip("&").endswith(("*", "]")) else None
            if el is not None and fn.const_decl(arr):
                el = "const " + el
            if el is None or el.endswith("]"):
                # `Cell cells[ 256 ][ 4 ]`: a row is an array, its pointer `Cell (*p)[ 4 ]`
                self.refuse("indexwalk", "a[ i ]: a is not a plain pointer or one-dimensional array of a known type")
                continue
            if any(t[m - 1].text in ("++", "--") or t[m + 1].text in _ASSIGN or t[m + 1].text in ("++", "--")
                   for m in fn.mentions(arr, n.t0, n.t1) + fn.mentions(i, n.body.t0, n.body.t1)):
                self.refuse("indexwalk", "a[ i ]: a or the counter changes in the loop")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse("indexwalk", "the loop does not stand on lines of its own")
                continue
            name = arr[:-1] if arr.endswith("s") and len(arr) > 2 else arr + "Ptr"
            if declared[name] or fn.mentions(name):
                name = arr + "Ptr"
                if declared[name] or fn.mentions(name):
                    continue
            edits = [(reg[0], reg[0], "%s%s *%s = %s;\n" % (fn.indent(n), el, name, arr)),
                     (t[inc[1] - 1].e, t[inc[1] - 1].e, ", %s++" % name)]
            for k in occ:
                if t[k + 4].text == "." and k + 5 < len(t) and t[k + 5].kind == "id":
                    edits.append((t[k].s, t[k + 4].e, "%s->" % name))
                else:
                    edits.append((t[k].s, t[k + 3].e, self._deref_of(name, k + 4) if t[k - 1].text not in (".", "->") else name))
            self.add("indexwalk", fn.S(n), "%s[ %s ] -> %s *%s = %s; .. *%s, %s++" % (arr, i, el, name, arr, name, name), edits)

    # ---- cacheunsafe: an indexed value read in place against one local, calls between allowed --------
    def unsafe_caches(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        tag = " (may change meaning: check the calls between)"
        tried = 0
        for blk in fn.blocks():
            if not blk.kids or (blk.parent is not None and blk.parent.kind == "switch"):
                continue                     # a declaration among case labels: a later label would bypass it
            seen = {}
            for i in range(blk.kids[0].t0, blk.kids[-1].t1):
                x = t[i]
                if x.kind != "id" or (i > 0 and t[i - 1].text in (".", "->", "::")) or x.text in _NOT_TYPE:
                    continue
                e = fn.chain_end(i, blk.t1)
                if e is None:
                    continue
                for k in range(i + 1, e):
                    if t[k].text == "[":
                        pe = match_close(t, k) + 1
                        if pe > e:
                            break
                        seen.setdefault(fn.tx(i, pe), []).append((i, pe, None))
                        # a cast in front: ( T * ) x[ i ]
                        if pe == e and i >= 4 and t[i - 1].text == ")" and t[i - 2].text == "*":
                            o = i - 2
                            while o > 0 and (t[o].text in ("*", "::") or t[o].kind == "id"):
                                o -= 1
                            if t[o].text == "(" and (o == 0 or t[o - 1].kind != "id" or t[o - 1].text in _NOT_TYPE):
                                ct = fn.tx(o + 1, i - 1)
                                seen.setdefault(fn.tx(o, pe), []).append((o, pe, norm(ct)))
            for key, occ in sorted(seen.items(), key=lambda kv: (-len(kv[1]), kv[0])):
                if tried >= 24:
                    break
                # every occurrence in this block's own statements, not deeper blocks' business only
                kid = [next((k for k in blk.kids if k.t0 <= o[0] < k.t1), None) for o in occ]
                if any(t[o[1]].text in _ASSIGN or t[o[1]].text in ("++", "--") or t[o[0] - 1].text in ("&", "++", "--")
                       for o in occ):
                    continue
                # a local of the expression declared inside that statement (`{ T *planet = ..; .. planet->q[ i ] }`
                # in a switch arm, HercPlugin::consoleCallback): the inner block's own pass places it
                if any(declared[nm] and fn.type_of_name(nm, kid[0].t0) is None and nm not in fn.params
                       for nm in roots(t, occ[0][0], occ[0][1])):
                    continue
                tried += 1
                ty = occ[0][2] or fn.type_of(occ[0][0], occ[0][1])
                if ty is None:
                    self.refuse("cacheunsafe", "an indexed value whose type is not known")
                    continue
                if occ[0][2] is None and fn.const_decl(t[occ[0][0]].text):
                    self.refuse("cacheunsafe", "an indexed value of a const declaration (its type is kept without const)")
                    continue
                if ty.endswith("[]"):
                    continue
                first = kid[0]
                why = self._writes(first.t0, occ[-1][0], idents(t, occ[0][0], occ[0][1]) - {"this"}, False, plain=True)
                if why:
                    self.refuse("cacheunsafe", "an indexed value: " + why)
                    continue
                name = self._fresh(ty, declared)
                if name is None:
                    continue
                base = ty.rstrip("*")
                stars = len(ty) - len(base)
                if stars or ty in SCALARS or norm(ty) in SCALARS:
                    decl = "%s %s%s = %s;" % (base, "*" * stars, name, key)
                else:
                    decl = "%s &%s = %s;" % (ty, name, key)
                edits = [(t[o[0]].s, t[o[1] - 1].e, name) for o in occ]
                if first.parent is blk and fn.region(first):
                    reg = fn.region(first)
                    edits.append((reg[0], reg[0], "%s%s\n" % (fn.indent(first), decl)))
                else:
                    continue
                self.add("cacheunsafe", t[occ[0][0]].s, "%s at its %d uses -> one local%s" % (key[:40], len(occ), tag), edits)
        # a loop or if whose body is one statement holding the value: braces, and the local inside
        for n in fn.nodes:
            body = n.body if n.kind in ("for", "while") else (n.then if n.kind == "if" and n.els is None else None)
            if body is None or body.kind in ("block", "empty") or tried >= 24:
                continue
            reg, preg = fn.region(body), fn.region(n)
            if reg is None or preg is None:
                continue
            for i in range(body.t0, body.t1):
                if t[i].kind != "id" or t[i - 1].text in (".", "->", "::") or t[i + 1].text != "[":
                    continue
                pe = match_close(t, i + 1) + 1
                o, ty = i, None
                if t[i - 1].text == ")" and t[i - 2].text == "*":
                    oo = i - 2
                    while oo > body.t0 and (t[oo].text in ("*", "::") or t[oo].kind == "id"):
                        oo -= 1
                    if t[oo].text == "(" and oo > body.t0 - 1:
                        o, ty = oo, norm(fn.tx(oo + 1, i - 1))
                if ty is None and fn.const_decl(t[i].text):
                    continue
                ty = ty or fn.type_of(i, pe)
                if ty is None or t[pe].text in _ASSIGN or t[o - 1].text in ("&",):
                    continue
                name = self._fresh(ty, declared)
                if name is None:
                    continue
                tried += 1
                base = ty.rstrip("*")
                stars = len(ty) - len(base)
                decl = ("%s %s%s = %s;" % (base, "*" * stars, name, fn.tx(o, pe))) if stars or ty in SCALARS else \
                    "%s &%s = %s;" % (ty, name, fn.tx(o, pe))
                ind = fn.indent(n)
                inner = self._inner(ind)
                stmt = fn.text[t[body.t0].s:t[o].s] + name + fn.text[t[pe - 1].e:fn.E(body)]
                text = self._block(ind, "%s%s\n%s%s" % (inner, decl, inner, stmt.strip()))
                self.add("cacheunsafe", t[o].s, "%s in a one-statement body -> { local; .. }%s" % (fn.tx(o, pe)[:40], tag),
                         [(reg[0], reg[1], text)])
                break
        # the reverse: a local substituted back at its uses (all, or the first use alone)
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or arr or "&" in ptr:
                continue
            name = t[name_i].text
            if declared[name] != 1 or not self._splittable(n.decl, name_i):
                continue
            a, b = init
            if not self._light(a, b):
                self.refuse("cacheunsafe", "a local whose initialiser calls something with arguments or stores")
                continue
            if self._converts(name, name_i, a, b):
                # `GFXFont *font = *fontResource;`: the declaration converts a Resource<> (its operator T *);
                # in `if( *fontResource )` the conversion is ambiguous (GuiButton::drawMountSizeButton)
                self.refuse("cacheunsafe", "a local whose initialiser has another type (the declaration converts)")
                continue
            uses = [i for i in fn.mentions(name) if i >= n.t1]
            if not 1 <= len(uses) <= 4:
                continue
            if any(t[i + 1].text in _ASSIGN or t[i + 1].text in ("++", "--") or t[i - 1].text in ("&", "++", "--") for i in uses):
                continue
            names = idents(t, a, b) - {"this"}
            why = self._writes(n.t1, uses[-1], names, False, plain=True)
            reg = fn.region(n)
            et = fn.tx(a, b)
            lv = level(t, a, b)
            put = lambda i: (t[i].s, t[i].e, et if lv >= 15 or (t[i - 1].text in ("(", ",", "=", "return") and
                                                                t[i + 1].text in (")", ",", ";")) else fn.P(et))
            if why is None and reg is not None:
                self.add("cacheunsafe", fn.S(n), "%s %s = e; -> e at its %d uses%s" % (ptr or "T", name, len(uses), tag),
                         [(reg[0], reg[1] + 1, "")] + [put(i) for i in uses])
            elif why:
                self.refuse("cacheunsafe", "a local substituted back: " + why)
        # copy propagation at one use: x = e; .. x->m  ->  e->m (the statement may store to e's root)
        for blk in fn.blocks():
            for k, d in enumerate(blk.kids):
                src = self._copy_def(d)
                if src is None:
                    continue
                name, (a, b) = src
                if not self._light(a, b):
                    continue
                names = idents(t, a, b) - {"this"}
                for u in [i for i in fn.mentions(name) if i >= d.t1][:1]:
                    st = next((m for m in blk.kids[k + 1:] if m.t0 <= u < m.t1), None)
                    if st is None or st.kind != "simple" or t[u + 1].text in _ASSIGN or t[u - 1].text in ("&", "++", "--"):
                        continue
                    if self._writes(d.t1, st.t0, names | {name}, False, plain=True):
                        continue
                    if any(t[j].text in ("++", "--") for j in range(st.t0, st.t1)) or \
                            sum(1 for o in top_ops(t, st.t0, st.t1 - 1) if o[1] in _ASSIGN) > 1:
                        continue
                    # `stateFlags = 0; stateFlags.set( .. );` (Turret::initVehicleComponentsAndNodes): x's type is a
                    # class whose operator= converts, and the use calls a member on it -- `0.set( .. )`
                    ni = d.decl.decls[0][0] if d.decl else d.t0
                    ty = fn.type_of_name(name, ni + 1) or (fn.type_of(ni, ni + 1) if fn.types is not None else None)
                    if t[u + 1].text in (".", "->", "[", "(") and (_numclass(ty) != "ptr" or t[u + 1].text == "."):
                        self.refuse("cacheunsafe", "a copy into a class object (or of unknown type) used through . -> [ ] ( )")
                        continue
                    if _numclass(ty) is None and ty is not None:
                        self.refuse("cacheunsafe", "a copy into a class object (its operator= may convert)")
                        continue
                    et = fn.tx(a, b)
                    self.add("cacheunsafe", t[u].s, "%s = e; .. %s -> e at its next use%s" % (name, name, tag),
                             [(t[u].s, t[u].e, et if level(t, a, b) >= 15 else fn.P(et))])

    def expr_type(self, a, b):
        """The type of t[a:b] when it is a postfix chain, `*chain` or `&chain`; else None."""
        fn = self.fn
        t = fn.t
        if a >= b:
            return None
        if t[a].text in ("*", "&") and fn.chain_end(a + 1, b) == b:
            ty = fn.type_of(a + 1, b)
            if ty is None:
                return None
            return _deref(ty) if t[a].text == "*" else ty + "*"
        if fn.chain_end(a, b) == b:
            return fn.type_of(a, b)
        return None

    def _converts(self, name, name_i, a, b):
        """Whether the local `name` (declared at token name_i) is initialised from t[a:b] of a known type
        other than its own: a class converted to a pointer or a number, or the reverse."""
        fn = self.fn
        if fn.types is None:
            return False
        dt = fn.type_of_name(name, name_i + 1)
        et = self.expr_type(a, b)
        if not dt or not et:
            return False
        dc, ec = _numclass(dt), _numclass(et)
        if dc is None or ec is None:
            return norm(dt).rstrip("&") != norm(et).rstrip("&")
        return dc != ec

    def _copy_def(self, d):
        """`x = e;` or `T x = e;` with x a plain name -> (x, e's token range); else None."""
        t = self.fn.t
        if d.kind != "simple":
            return None
        if d.decl:
            if len(d.decl.decls) != 1 or d.decl.decls[0][2] is None:
                return None
            return t[d.decl.decls[0][0]].text, d.decl.decls[0][2]
        if d.t1 - d.t0 >= 4 and t[d.t0].kind == "id" and t[d.t0 + 1].text == "=":
            return t[d.t0].text, (d.t0 + 2, d.t1 - 1)
        return None

    def _light(self, a, b):
        """No store and no call with arguments in t[a:b] (casts, `x->get()` allowed)."""
        t = self.fn.t
        for i in range(a, b):
            x = t[i]
            if x.kind == "op" and (x.text in _ASSIGN or x.text in ("++", "--")):
                return False
            if x.kind == "id" and x.text in ("new", "delete", "throw"):
                return False
            if x.text == "(" and i > a and t[i - 1].kind == "id" and t[i - 1].text not in _NOT_TYPE and t[i + 1].text != ")":
                return False
        return True

    def _fresh(self, ty, declared):
        base = re.findall(r"\w+", ty)
        if not base:
            return None
        w = base[-1]
        stem = (w[0].lower() + w[1:]) if w[0].isupper() else "item"
        stem = re.sub(r"^ss|^gfx", "", stem) or "item"
        stem = stem[0].lower() + stem[1:]
        for k in range(6):
            name = stem if k == 0 else "%s%d" % (stem, k)
            if not declared[name] and not self.fn.mentions(name) and name not in _NOT_TYPE and name not in SCALARS:
                return name
        return None

    # ---- asgncond: x = e; if( x .. )  against  if( ( x = e ) .. ) ---------------------------------------
    def _test_of(self, a, b, x):
        """The expression t[a:b] starts with a test of x: -> (kind, end) where kind is the comparison
        (`== K`, `!= K`, ...) or 'bare' / 'not', and t[a:end] is the test; None otherwise.  x is not
        mentioned again before a sequence point (&& || ?)."""
        t = self.fn.t
        if t[a].text == "!" and t[a + 1].text == x and a + 2 <= b and (a + 2 == b or t[a + 2].text in ("&&", "||", "?", ")")):
            k, end = "not", a + 2
        elif t[a].text == x and (a + 1 == b or t[a + 1].text in ("&&", "||", "?")):
            k, end = "bare", a + 1
        elif t[a].text == x and a + 2 < b + 1 and t[a + 1].text in ("==", "!=", "<", ">", "<=", ">="):
            ops = top_ops(t, a, b)
            stop = next((o[0] for o in ops if o[2] < 8), b)
            k, end = t[a + 1].text + " " + self.fn.tx(a + 2, stop), stop
        else:
            return None
        seq = ("&&", "||", "?")
        sp = end if end < b and t[end].text in seq else next((o[0] for o in top_ops(t, a, b) if o[1] in seq and o[0] >= end), b)
        if self.fn.mentions(x, end, sp):
            return None
        return k, end

    def asgnconds(self):
        fn = self.fn
        t = fn.t
        for blk in fn.blocks():
            kids = blk.kids
            for k in range(len(kids) - 1):
                d, n = kids[k], kids[k + 1]
                src = self._copy_def(d)
                if src is not None:
                    self._asgn_in(d, n, src, blk)
        for n in fn.nodes:
            rng = None
            if n.kind in ("if", "while"):
                rng = n.cond
            elif n.kind == "return" and n.t1 - n.t0 > 2:
                rng = (n.t0 + 1, n.t1 - 1)
            if rng is not None:
                self._asgn_out(n, rng)

    def _expr_range(self, n):
        if n.kind in ("if", "while"):
            return n.cond
        if n.kind == "return" and n.t1 - n.t0 > 2:
            return n.t0 + 1, n.t1 - 1
        return None

    def _asgn_in(self, d, n, src, blk):
        fn = self.fn
        t = fn.t
        x, (a, b) = src
        rng = self._expr_range(n)
        if rng is None:
            return
        test = self._test_of(rng[0], rng[1], x)
        if test is None:
            return
        if d.decl:
            name_i = d.decl.decls[0][0]
            if not self._splittable(d.decl, name_i):
                self.refuse("asgncond", "a class object or reference: no bare declaration")
                return
        if n.kind == "while":
            # x = e; while( x .. ) { ..; x = e; }  ->  while( ( x = e ) .. ) { .. }
            bk = n.body
            if bk.kind != "block" or not bk.kids or fn.ntx(bk.kids[-1]).replace(" ", "") != ("%s=%s;" % (x, fn.tx(a, b))).replace(" ", ""):
                return
            if self._loose_continue(bk):
                self.refuse("asgncond", "a continue in the loop would skip the assignment at its end")
                return
            lr = fn.region(bk.kids[-1])
            if lr is None:
                return
        reg = fn.region(d)
        if reg is None:
            self.refuse("asgncond", "the assignment is not on its own lines")
            return
        kind, end = test
        asg = "( %s = %s )" % (x, fn.tx(a, b)) if fn.sp == " " else "(%s = %s)" % (x, fn.tx(a, b))
        # `!= NULL` compiles as `!= 0`: one spelling, the function's own when it has one
        null = self._is_ptr(x, d) and re.search(r"[!=]=\s*NULL\b", fn.text[fn.lo:fn.hi]) is not None
        if kind == "bare":
            spells = [asg + (" != NULL" if null else " != 0")]
        elif kind == "not":
            spells = [asg + (" == NULL" if null else " == 0")]
        else:
            spells = [asg + " " + kind]
        first = []
        if d.decl:
            first = [(reg[0], reg[1], "%s%s%s;" % (fn.indent(d), self._head(d, d.decl.decls[0][0]), x))]
        else:
            first = [(reg[0], reg[1] + 1, "")]
        for sp in spells:
            edits = first + [(t[rng[0]].s, t[end - 1].e, sp)]
            if n.kind == "while":
                lr = fn.region(n.body.kids[-1])
                edits.append((lr[0], lr[1] + 1, ""))
            self.add("asgncond", fn.S(d), "%s = e; %s( %s .. ) -> %s( %s .. )" % (
                x, n.kind, x if kind != "not" else "!" + x, n.kind, sp), edits)

    def _loose_continue(self, bk):
        stack = list(bk.kids)
        while stack:
            m = stack.pop()
            if m.kind == "continue":
                return True
            if m.kind in ("for", "while", "do"):
                continue
            stack += m.kids + [k for k in (m.then, m.els, m.body) if k is not None]
        return False

    def _is_ptr(self, x, d):
        ty = self.fn.type_of_name(x, d.t1)
        return bool(ty and ty.endswith("*"))

    def _asgn_out(self, n, rng):
        """if( ( x = e ) OP k ) / while / return  ->  x = e; then the test of x."""
        fn = self.fn
        t = fn.t
        a, b = rng
        if t[a].text != "(":
            return
        c = match_close(t, a, b)
        if not (c - a >= 4 and t[a + 1].kind == "id" and t[a + 2].text == "="):
            return
        x = t[a + 1].text
        e = (a + 3, c)
        ops = top_ops(t, a, b)
        stop = next((o[0] for o in ops if o[2] < 8), b)
        cmp_ = fn.tx(c + 1, stop) if stop > c + 1 else ""
        if n.parent is not None and n.parent.kind == "if" and n.parent.els is n:
            self.refuse("asgncond", "an else-if: the assignment cannot stand before it")
            return
        if n.kind == "while":
            self.refuse("asgncond", "( x = e ) in a while's condition (the assignment would be needed at the loop's end too)")
            return
        if n.parent is None or n.parent.kind != "block":
            return
        reg = fn.region(n)
        if reg is None:
            self.refuse("asgncond", "the statement does not stand on lines of its own")
            return
        ind = fn.indent(n)
        tests = [x + (" " + cmp_ if cmp_ else "")]
        if cmp_.replace(" ", "") in ("!=0", "!=NULL"):
            tests.append(x)
        elif cmp_.replace(" ", "") in ("==0", "==NULL"):
            tests.append("!" + x)
        blk = n.parent
        k = blk.kids.index(n)
        prev = blk.kids[k - 1] if k else None
        merge = prev is not None and prev.decl and len(prev.decl.decls) == 1 and t[prev.decl.decls[0][0]].text == x and \
            prev.decl.decls[0][2] is None and prev.decl.decls[0][3] is None and fn.region(prev) is not None
        for tt in tests:
            edits = [(t[a].s, t[stop - 1].e, tt), (reg[0], reg[0], "%s%s = %s;\n" % (ind, x, fn.tx(*e)))]
            self.add("asgncond", fn.S(n), "%s( ( %s = e ) .. ) -> %s = e; %s( %s )" % (n.kind, x, x, n.kind, tt), edits)
            if merge:
                pr = fn.region(prev)
                edits = [(t[a].s, t[stop - 1].e, tt),
                         (pr[0], pr[1], "%s%s = %s;" % (fn.indent(prev), fn.tx(prev.t0, prev.t1 - 1), fn.tx(*e)))]
                self.add("asgncond", fn.S(n), "T %s; %s( ( %s = e ) .. ) -> T %s = e; %s( %s )" % (x, n.kind, x, x, n.kind, tt), edits)

    # =============================================================================================
    # the rewrite kinds of reference/SWEEP-TECHNIQUES.md section A (its rank in the ranked table in
    # brackets), and addrinline / loophoist from matched functions
    #
    # What a statement reads and writes (`_eff`): locals and parameters by name (a local whose address
    # is taken, or a reference, counts as memory); everything else -- members, globals, anything
    # through `->`, `[ ]` or `*` -- as memory, by the member's name where that is all it is; a call
    # reads and writes all memory, and a local passed bare as an argument may be written through a
    # reference parameter.  Upper-case names that are not locals (constants, enumerators, types) are
    # read from nowhere.

    def _locals(self):
        """Locals and parameters whose value only an assignment to the name can change."""
        if getattr(self, "_loc", None) is None:
            fn = self.fn
            t = fn.t
            names = set(fn.declared()) - {"this"}
            addr = {p for p, ty in fn.params.items() if ty.endswith("&")}
            for i in range(fn.body.t0 + 1, fn.body.t1 - 1):
                if t[i].text == "&" and t[i].kind == "op" and t[i + 1].kind == "id" and t[i + 1].text in names \
                        and not _operand_end(t[i - 1]) and not (t[i + 2].text in ("->", "[") or
                                                                (t[i + 2].text == "." and "*" in fn.params.get(t[i + 1].text, ""))):
                    addr.add(t[i + 1].text)
            for n in fn.nodes:
                dd = n.decl or (fn.for_init(n) if n.kind == "for" else None)
                if dd:
                    for d in dd.decls:
                        if "&" in d[1]:
                            addr.add(t[d[0]].text)
                            if d[2]:
                                addr |= roots(t, *d[2]) & names
            self._loc, self._addr = names - addr, addr
        return self._loc

    def _is_call(self, i):
        """t[i] is `(` opening a call's arguments."""
        t = self.fn.t
        if t[i].text != "(" or i == 0:
            return False
        p = t[i - 1]
        return (p.kind == "id" and p.text not in _NOT_TYPE and p.text not in _BUILTIN_WORDS) or p.text in (")", "]")

    def _call_arg(self, i):
        """t[i] stands alone as an argument of a call."""
        t = self.fn.t
        if not (t[i - 1].text in ("(", ",") and i + 1 < len(t) and t[i + 1].text in (")", ",")):
            return False
        d = 0
        for k in range(i - 1, self.fn.body.t0, -1):
            if t[k].text in (")", "]"):
                d += 1
            elif t[k].text in ("(", "["):
                if d == 0:
                    return self._is_call(k)
                d -= 1
            elif t[k].text in (";", "{", "}") and d == 0:
                return False
        return False

    def _eff(self, a, b):
        fn = self.fn
        t = fn.t
        loc = self._locals()
        E = _Eff()
        for i in range(a, b):
            x = t[i]
            s = x.text
            if x.kind == "op":
                if s == "(" and self._is_call(i):
                    E.call = E.rmem = E.wmem = True
                    E.exact = False
                continue
            if x.kind != "id":
                continue
            if s in ("return", "goto"):
                E.ret = True
                continue
            if s in ("case", "default"):
                E.label = True
                continue
            if s in ("new", "delete", "throw"):
                E.call = E.rmem = E.wmem = True
                E.exact = False
                continue
            if (i > 0 and t[i - 1].text in (".", "->", "::")) or (i + 1 < len(t) and t[i + 1].text == "::"):
                continue
            if s != "this" and (s in _NOT_TYPE or s in _BUILTIN_WORDS or s in _QUAL):
                continue
            e = fn.chain_end(i, len(t)) or i + 1
            chain_mem, last, k, idx = False, s, i + 1, False
            while k < e:
                if t[k].text in (".", "->"):
                    chain_mem = chain_mem or t[k].text == "->"
                    last = t[k + 1].text
                    k += 2
                elif t[k].text == "[":
                    idx = True
                    k = match_close(t, k) + 1
                else:
                    break
            is_loc = s in loc
            if e < len(t) and t[e].text == "(":
                if is_loc:
                    E.r.add(s)
                    if e > i + 1 and not chain_mem:
                        E.w.add(s)                          # a member function called on a local object
                continue
            if not is_loc and s[0].isupper() and e == i + 1:
                continue                                    # a constant, enumerator or type
            deref = i > 0 and t[i - 1].text == "*" and (i < 2 or not _operand_end(t[i - 2]))
            mem = deref or chain_mem or idx or not is_loc
            pre = t[i - 2] if deref else t[i - 1]
            store = (e < len(t) and (t[e].text in _ASSIGN or t[e].text in ("++", "--"))) or pre.text in ("++", "--")
            compound = store and not (e < len(t) and t[e].text == "=")
            if mem:
                if store:
                    E.wmem = True
                    E.mw.add(last)
                if not store or compound:
                    E.rmem = True
                    E.mr.add(last)
                if is_loc or s in self._addr:
                    E.r.add(s)
                if deref or idx:
                    E.exact = False
                if not is_loc and s in self._addr and not chain_mem and not idx and store:
                    E.w.add(s)
            else:
                if store:
                    E.w.add(s)
                if not store or compound:
                    E.r.add(s)
            if (is_loc or s in self._addr) and e == i + 1 and self._call_arg(i):
                E.w.add(s)
        return E

    def _neff(self, n):
        """_eff of a statement, its jumps included (a break or continue that leaves it)."""
        cache = self.__dict__.setdefault("_effs", {})
        if id(n) not in cache:
            E = self._eff(n.t0, n.t1)
            E.jump = E.ret or self._loose([n]) or n.kind in ("label", "break", "continue", "return", "goto")
            if n.decl:
                for d in n.decl.decls:
                    E.w.add(self.fn.t[d[0]].text)
            cache[id(n)] = E
        return cache[id(n)]

    @staticmethod
    def _dep(A, B):
        """None when two statements can run in either order; 'alias' when only stores and loads through
        differently named members order them (independent unless two pointers alias); else 'dep'."""
        if A.w & (B.r | B.w) or B.w & (A.r | A.w):
            return "dep"
        if (A.wmem and (B.rmem or B.wmem)) or (B.wmem and A.rmem):
            if A.call or B.call or not (A.exact and B.exact):
                return "dep"
            if (A.mw & (B.mr | B.mw)) or (B.mw & A.mr):
                return "dep"
            return "alias"
        return None

    def _node_at(self, i):
        """The innermost statement holding token i."""
        best = None
        for n in self.fn.nodes:
            if n.t0 <= i < n.t1:
                best = n
        return best

    def _kid_of(self, blk, i):
        return next((k for k in blk.kids if k.t0 <= i < k.t1), None)

    def _loop_between(self, i, outer):
        """A loop that holds token i and lies inside `outer` (the token is evaluated more than once
        for each time `outer` runs)."""
        n = self._node_at(i)
        while n is not None and n is not outer:
            if n.kind in ("for", "while", "do"):
                return True
            n = n.parent
        return False

    def _before(self, a, u):
        """Something in t[a:u] is evaluated before t[u] could be, or decides whether it is: a call
        that closes before u, an increment, a `&&`, `||` or `?`."""
        t = self.fn.t
        for k in range(a, u):
            if t[k].text in ("&&", "||", "?", "++", "--"):
                return True
            if t[k].text == "(" and self._is_call(k) and match_close(t, k) < u:
                return True
        return False

    def _numcls(self, a, b):
        """'int', 'float' or 'ptr' for the arithmetic expression t[a:b], None when a type is unknown."""
        fn = self.fn
        t = fn.t
        a, b = self._unparen(a, b)
        if a >= b:
            return None
        if t[a].text == "(":
            c = match_close(t, a, b)
            inner = [x.text for x in t[a + 1:c] if x.text not in _QUAL]
            if c < b - 1 and inner and all(w in SCALARS or w == "*" for w in inner):
                return "ptr" if "*" in inner else _numclass(" ".join(inner))
        got = set()
        i = a
        while i < b:
            x = t[i]
            if x.kind == "num":
                got.add("float" if re.search(r"[.eE]|[fF]$", x.text) and not x.text.lower().startswith("0x") else "int")
            elif x.kind == "chr":
                got.add("int")
            elif x.kind == "str":
                return None
            elif x.kind == "id" and not (i > 0 and t[i - 1].text in (".", "->", "::")):
                if x.text == "sizeof":
                    got.add("int")
                    i = match_close(t, i + 1) + 1 if i + 1 < b and t[i + 1].text == "(" else i + 1
                    continue
                if x.text in ("true", "false"):
                    got.add("int")
                    i += 1
                    continue
                e = fn.chain_end(i, b)
                if e is None or (e < len(t) and t[e].text == "("):
                    return None
                ty = fn.type_of(i, e) if fn.types is not None else fn.type_of_name(x.text, i) if e == i + 1 else None
                c = _numclass(ty)
                if c is None:
                    return None
                got.add(c)
                i = e
                continue
            elif x.text == "(" and i > a and self._is_call(i):
                return None
            i += 1
        if not got:
            return None
        if "ptr" in got:
            return "ptr"
        return "float" if "float" in got else "int"

    def _exprs(self):
        """Every expression of the function as a token range: conditions, return values, statements,
        initialisers, and inside them each argument and bracketed group, split at commas."""
        fn = self.fn
        t = fn.t
        top = []
        for n in fn.nodes:
            if n.kind in ("if", "while", "do", "switch"):
                top.append(n.cond)
            elif n.kind == "for":
                a, b = n.cond
                semis = [k for k in range(a, b) if t[k].text == ";" and not any(
                    t[j].text in ("(", "[") and match_close(t, j) > k for j in range(a, k))]
                if len(semis) == 2:
                    fi = fn.for_init(n)
                    if fi:
                        top += [d[2] for d in fi.decls if d[2]]
                    else:
                        top.append((a, semis[0]))
                    top += [(semis[0] + 1, semis[1]), (semis[1] + 1, b)]
            elif n.kind == "return" and n.t1 - n.t0 > 2:
                top.append((n.t0 + 1, n.t1 - 1))
            elif n.kind == "simple":
                if n.decl:
                    for d in n.decl.decls:
                        if d[2] and t[d[2][0]].text != "{":
                            top.append(d[2])
                        if d[3]:
                            top += self._commas(*d[3])
                else:
                    top.append((n.t0, n.t1 - 1))
        out, seen = [], set()
        stack = [r for r in top if r[0] < r[1]]
        while stack:
            a, b = stack.pop()
            if (a, b) in seen or a >= b:
                continue
            seen.add((a, b))
            out.append((a, b))
            i = a
            while i < b:
                if t[i].text in ("(", "[") and t[i].kind == "op":
                    c = match_close(t, i, b)
                    inner = [x.text for x in t[i + 1:c]]
                    cast = inner and (inner[-1] in ("*", "&") or (len(inner) == 1 and c + 1 < b and _operand_start(t[c + 1])
                                                                  and not self._is_call(i)))
                    if not cast and c > i + 1:
                        stack += [r for r in self._commas(i + 1, c)]
                    i = c + 1
                else:
                    i += 1
        return sorted(out)

    def _templatey(self, a, b):
        t = self.fn.t
        if any(t[k].text.endswith("_cast") or t[k].text == "template" for k in range(a, b)):
            return True
        for k in range(a, b - 1):
            if t[k].text == "<" and t[k - 1].kind == "id":
                j = k + 1
                while j < b and (t[j].kind == "id" or t[j].text in ("*", "::", ",", "&")):
                    j += 1
                if j < b and t[j].text in (">", ">>"):
                    return True
        return False

    def _binnodes(self, a, b, out):
        """The binary operators of t[a:b] (outside brackets) as a tree: (op index, left, right, level)."""
        t = self.fn.t
        ops = [o for o in top_ops(t, a, b) if o[1] != ","]
        if not ops or a >= b:
            return
        lv = min(o[2] for o in ops)
        if lv == 2:
            tr = self._ternary(a, b)
            if tr:
                for r in tr:
                    self._binnodes(*r, out)
                return
            i = next(o[0] for o in ops if o[2] == 2)
            if t[i].text in _ASSIGN:
                self._binnodes(i + 1, b, out)
            return
        i = [o for o in ops if o[2] == lv][-1][0]
        if a < i < b - 1:
            out.append((i, (a, i), (i + 1, b), lv))
            self._binnodes(a, i, out)
            self._binnodes(i + 1, b, out)

    # ---- onceuse [1]: a local read once inlined; and the reverse, a member chain named ---------------
    def onceuses(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        self._locals()
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block":
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or arr or t[init[0]].text == "{":
                continue
            name = t[name_i].text
            uses = [i for i in fn.mentions(name) if i >= n.t1]
            if len(uses) != 1 or declared[name] != 1:
                continue
            k = "onceuse"
            if "&" in ptr:
                self.refuse(k, "a reference local")
                continue
            if "*" not in ptr:
                base = [x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL]
                if not base or not all(w in SCALARS for w in base):
                    self.refuse(k, "a class type (a temporary in place changes construction)")
                    continue
                if set(base) & _NARROW:
                    self.refuse(k, "a narrow or bool local (its conversion would move to the use)")
                    continue
            u = uses[0]
            if t[u + 1].text in _ASSIGN or t[u + 1].text in ("++", "--") or t[u - 1].text in ("&", "++", "--"):
                self.refuse(k, "the one use writes the local or takes its address")
                continue
            st = self._kid_of(n.parent, u)
            if st is None:
                continue
            if self._loop_between(u, n.parent):
                self.refuse(k, "the use is in a loop the declaration is outside of")
                continue
            a, b = init
            if pure(t, a, b):
                why = self._changed(n.t1, u, self._eff(a, b))
                if why:
                    self.refuse(k, why)
                    continue
            else:
                kids = n.parent.kids
                if kids.index(st) != kids.index(n) + 1:
                    self.refuse(k, "an initialiser with a call, and a statement between it and the use")
                    continue
                if st.kind in ("if", "switch") and not (st.cond[0] <= u < st.cond[1]):
                    self.refuse(k, "an initialiser with a call, used inside a branch")
                    continue
                if st.kind not in ("simple", "return", "if", "switch"):
                    self.refuse(k, "an initialiser with a call, used inside a loop statement")
                    continue
                if self._before(st.t0, u):
                    self.refuse(k, "an initialiser with a call, and something evaluated before the use")
                    continue
            if st.decl and norm(fn.tx(st.decl.a, st.decl.b) + st.decl.decls[0][1]) != norm(fn.tx(n.decl.a, n.decl.b) + ptr):
                self.refuse(k, "the use initialises a local of another type (the conversion would move)")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "the declaration is not on its own lines")
                continue
            self.add(k, fn.S(n), "T %s = e; .. %s -> e at its one use" % (name, name),
                     [(reg[0], reg[1] + 1, ""), self._put(u, a, b)])
        self._name_values(declared)

    def _changed(self, a, u, R):
        """Why a value whose reads are R could differ at token u from what it was at token a: a store
        to what it reads, or (when it reads memory) a store through memory or a call, in the statements
        run between; within the statement holding u, only what is evaluated before u counts (a call
        that closes before it, an increment).  None when nothing can."""
        t = self.fn.t
        s = self._node_at(u)
        while s is not None and s.kind == "block":
            s = s.parent
        s0 = max(a, s.t0) if s is not None else u
        E = self._eff(a, s0) if s0 > a else _Eff()
        if E.w & R.r:
            return "a store to what it reads, between the declaration and the use"
        if R.rmem and E.wmem:
            return "a call or a store through memory between the declaration and the use"
        for k in range(s0, u):
            if t[k].text in ("++", "--") and ({t[k - 1].text, t[k + 1].text} & R.r):
                return "a store to what it reads, between the declaration and the use"
            if R.rmem and t[k].text == "(" and self._is_call(k) and match_close(t, k) < u:
                return "a call between the declaration and the use"
        return None

    def _put(self, u, a, b):
        """An edit putting t[a:b] in place of the name at token u, parenthesised unless it stands alone."""
        fn = self.fn
        t = fn.t
        et = fn.tx(a, b)
        lv = level(t, a, b)
        whole = t[u - 1].text in ("(", ",", "=", "return") and t[u + 1].text in (")", ",", ";")
        return (t[u].s, t[u].e, et if lv >= 15 or whole else fn.P(et))

    def _const_member(self, a, e):
        """Whether the member chain t[a:e]'s last member is declared const (types are kept without it)."""
        fn = self.fn
        t = fn.t
        if fn.types is None:
            return False
        if e - a == 1 and fn.cls:
            owner = fn.cls                                  # a bare member of the class (setSelected's m_hardPoint)
        elif e - a < 3:
            return False
        else:
            owner = fn.type_of(a, e - 2)
            if owner is None:
                return False
            if t[e - 2].text == "->":
                owner = _deref(owner)
        name = t[e - 1].text

        def declared_const(cname, depth=0):
            """True/False where class cname (or a base, the first that declares the member) declares it, None when
            no class in view does."""
            hit = fn.types._class(re.sub(r"<.*", "", cname or "").split("::")[-1]) if cname else None
            if hit is None or depth > 8:
                return None
            text, brace = hit[0], hit[1]
            body = text[brace:_brace_end(text, brace)]
            if re.search(r"\b%s\b\s*[;,\[=]" % re.escape(name), body):
                return re.search(r"\bconst\b[^;{}()]*\b%s\b\s*[;,\[=]" % re.escape(name), body) is not None
            for b in hit[3]:
                r = declared_const(b, depth + 1)
                if r is not None:
                    return r
            return None
        r = declared_const(owner)
        if r is None:
            # as before this looked in the bases: the class unknown, say const; known, and the member declared in
            # none of it and its bases in view, not const
            return fn.types._class(re.sub(r"<.*", "", owner or "").split("::")[-1]) is None
        return r

    def _name_values(self, declared):
        """The reverse of onceuse: a member chain read once, as an argument or a compared operand, named
        on the line before (`T x = e;`)."""
        fn = self.fn
        t = fn.t
        k = "onceuse"
        count = Counter()
        sites = []
        for i in range(fn.body.t0, fn.body.t1):
            if t[i].kind != "id" or t[i - 1].text in (".", "->", "::") or t[i].text in _NOT_TYPE:
                continue
            e = fn.chain_end(i, fn.body.t1)
            if e is None or e < i + 3 or t[e].text == "(" or any(t[j].text in ("(", "[") for j in range(i, e)):
                continue
            count[fn.tx(i, e)] += 1
            sites.append((i, e))
        done = 0
        for i, e in sites:
            if count[fn.tx(i, e)] != 1 or done >= 16:
                continue
            arg = self._call_arg_range(i, e)
            cmp_ = (t[i - 1].text in _CMP or t[e].text in _CMP)
            if not (arg or cmp_):
                continue
            if t[e].text in _ASSIGN or t[e].text in ("++", "--") or t[i - 1].text in ("&", "++", "--"):
                continue
            n = self._node_at(i)
            blk = n
            while blk is not None and not (blk.parent is not None and blk.parent.kind == "block"):
                blk = blk.parent
            if blk is None:
                continue
            st = blk
            if st.kind in ("for", "while", "do") or (st.kind in ("if", "switch") and not (st.cond[0] <= i < st.cond[1])):
                continue
            if st.kind not in ("simple", "return", "if", "switch"):
                continue
            done += 1
            if self._before(st.t0 if st.kind in ("simple", "return") else st.cond[0], i):
                self.refuse(k, "name a value: something before it in the statement is evaluated first or decides")
                continue
            ty = fn.type_of(i, e)
            if ty is None:
                self.refuse(k, "name a value: its type is not known")
                continue
            ty = ty.rstrip("&")
            if not (ty.endswith("*") or ty in SCALARS):
                self.refuse(k, "name a value: not a scalar or pointer")
                continue
            if st.parent.parent is not None and st.parent.parent.kind == "switch":
                self.refuse(k, "name a value: a declaration directly in a switch")
                continue
            name = t[e - 1].text
            if declared[name] or fn.mentions(name) or name in _NOT_TYPE:
                self.refuse(k, "name a value: a local named after the member would clash")
                continue
            reg = fn.region(st)
            if reg is None:
                self.refuse(k, "name a value: the statement is not on its own lines")
                continue
            cst = "const " if ty.endswith("*") and self._const_member(i, e) else ""
            base = ty.rstrip("*")
            decl = "%s%s%s %s%s = %s;\n" % (fn.indent(st), cst, base, "*" * (len(ty) - len(base)), name, fn.tx(i, e))
            self.add(k, t[i].s, "%s -> T %s = ..; named on the line before" % (fn.tx(i, e)[:40], name),
                     [(reg[0], reg[0], decl), (t[i].s, t[e - 1].e, name)])

    def _call_arg_range(self, i, e):
        t = self.fn.t
        if not (t[i - 1].text in ("(", ",") and t[e].text in (")", ",")):
            return False
        d = 0
        for k in range(i - 1, self.fn.body.t0, -1):
            if t[k].text in (")", "]"):
                d += 1
            elif t[k].text in ("(", "["):
                if d == 0:
                    return self._is_call(k)
                d -= 1
        return False

    # ---- swapstmt [2]: two adjacent independent statements swapped ------------------------------
    def swapstmts(self):
        fn = self.fn
        for blk in fn.blocks():
            kids = blk.kids
            ok = [k.kind == "simple" and fn.region(k) is not None and not self._neff(k).label for k in kids]
            pairs = [(i, i + 1) for i in range(len(kids) - 1)]
            if self.depth > 1:
                pairs += [(i, j) for i in range(len(kids)) for j in range(i + 2, min(len(kids), i + 5))]
            for i, j in pairs:
                if not (ok[i] and ok[j]):
                    if j == i + 1 and kids[i].kind == "simple" and kids[j].kind == "simple":
                        self.refuse("swapstmt", "a statement not on its own lines")
                    continue
                if any(not ok[m] for m in range(i, j + 1)):
                    continue
                A, B = self._neff(kids[i]), self._neff(kids[j])
                deps = [self._dep(A, B)]
                for m in range(i + 1, j):
                    M = self._neff(kids[m])
                    deps += [self._dep(A, M), self._dep(M, B)]
                if "dep" in deps:
                    if j == i + 1:
                        self.refuse("swapstmt", "the statements depend on each other")
                    continue
                kind = "swapunsafe" if "alias" in deps else "swapstmt"
                ra, rb = fn.region(kids[i]), fn.region(kids[j])
                what = " (may change meaning: check the pointers do not alias)" if kind == "swapunsafe" else ""
                self.add(kind, fn.S(kids[i]), "swap statements L%d, L%d%s" % (fn.line(ra[0]), fn.line(rb[0]), what),
                         [(ra[0], ra[1], fn.text[rb[0]:rb[1]]), (rb[0], rb[1], fn.text[ra[0]:ra[1]])])

    # ---- splitasgn [6]: x = a op b; <-> x = a; x op= b; ------------------------------------------------
    def _plain_asgn(self, n, ops=("=",)):
        """`x = e;` (x a plain name) or `T x = e;` -> (x, op, e range, decl or None)."""
        t = self.fn.t
        if n.kind != "simple":
            return None
        if n.decl:
            if len(n.decl.decls) != 1 or n.decl.decls[0][2] is None or n.decl.decls[0][4] or "=" not in ops:
                return None
            if t[n.decl.decls[0][2][0]].text == "{":
                return None
            return t[n.decl.decls[0][0]].text, "=", n.decl.decls[0][2], n.decl
        if n.t1 - n.t0 >= 4 and t[n.t0].kind == "id" and t[n.t0 + 1].text in ops and t[n.t0].text not in _NOT_TYPE:
            r = (n.t0 + 2, n.t1 - 1)
            if any(o[2] < 2 or (o[2] == 2 and o[1] in _ASSIGN) for o in top_ops(t, *r)):
                return None
            return t[n.t0].text, t[n.t0 + 1].text, r, None
        return None

    def splitasgns(self):
        fn = self.fn
        t = fn.t
        loc = self._locals()
        k = "splitasgn"
        for blk in fn.blocks():
            kids = blk.kids
            for j, n in enumerate(kids):
                pa = self._plain_asgn(n)
                if pa is None:
                    continue
                x, _, (ra, rb), decl = pa
                if x not in loc:
                    continue
                xc = _numclass(fn.type_of_name(x, n.t1))
                ops = top_ops(t, ra, rb)
                if ops and min(o[2] for o in ops) in _SPLIT_LV:
                    lv = min(o[2] for o in ops)
                    at = [o for o in ops if o[2] == lv]
                    i, op = at[-1][0], at[-1][1]
                    A, B = (ra, i), (i + 1, rb)
                    self._split_one(n, x, xc, decl, op, A, B, len(at) == 1)
                # the reverse: x = a; x op= b;
                if j + 1 < len(kids):
                    m = self._plain_asgn(kids[j + 1], tuple(o for o in _ASSIGN if o != "="))
                    if m is None or m[0] != x or m[1] == "=" or m[3] is not None:
                        continue
                    op = m[1][:-1]
                    B = m[2]
                    if x in idents(t, *B):
                        self.refuse(k, "x = a; x op= b;: b reads x")
                        continue
                    ac = self._numcls(ra, rb)
                    if xc is None or ac != xc:
                        self.refuse(k, "x = a; x op= b;: a's type is not known to be x's")
                        continue
                    reg = fn.region(n, kids[j + 1])
                    if reg is None:
                        self.refuse(k, "the statements are not on their own lines")
                        continue
                    p = _BIN[op]
                    at_ = wrap(fn, fn.tx(ra, rb), level(t, ra, rb), p)
                    bt = wrap(fn, fn.tx(*B), level(t, *B), p + 1)
                    head = fn.text[fn.S(n):t[n.t0 + (0 if decl is None else 0)].s] if decl is None else \
                        fn.text[fn.S(n):t[decl.decls[0][0]].s]
                    self.add(k, fn.S(n), "%s = a; %s %s= b; -> %s = a %s b;" % (x, x, op, x, op),
                             [(reg[0], reg[1], "%s%s%s = %s %s %s;" % (fn.indent(n), head, x, at_, op, bt))])

    def _split_one(self, n, x, xc, decl, op, A, B, single):
        fn = self.fn
        t = fn.t
        k = "splitasgn"
        reg = fn.region(n)
        if reg is None:
            self.refuse(k, "the statement is not on its own lines")
            return
        # the variable is assigned twice now: its own const goes (`const float span = 2.0f; span *= r;` does not
        # compile, aiManeuverFiring.cpp)
        head = self._head(n, decl.decls[0][0]) if decl else ""
        ind = fn.indent(n)
        forms = [(A, B)]
        if single and op in ("+", "*", "&", "|", "^") and (pure(t, *A) or pure(t, *B)):
            forms.append((B, A))
        for L, R in forms:
            if x in idents(t, *R):
                self.refuse(k, "x = a op b: b reads x")
                continue
            lc = self._numcls(*L)
            if xc is None or lc != xc:
                self.refuse(k, "x = a op b: the split-off operand's type is not known to be x's")
                continue
            text = "%s%s%s = %s;\n%s%s %s= %s;" % (ind, head, x, fn.tx(*self._unparen(*L)), ind, x, op, fn.tx(*R))
            self.add(k, fn.S(n), "%s = a %s b; -> %s = %s; %s %s= %s;" % (
                x, op, x, "a" if L == A else "b", x, op, "b" if L == A else "a"), [(reg[0], reg[1], text)])

    # ---- commute [7]: the operands of == != < > <= >= + * & | ^ swapped ------------------------------
    def commutes(self):
        fn = self.fn
        t = fn.t
        k = "commute"
        for a, b in self._exprs():
            if self._templatey(a, b):
                continue
            nodes = []
            self._binnodes(a, b, nodes)
            for i, L, R, lv in nodes:
                op = t[i].text
                if op not in _COMMUTE:
                    continue
                if any(t[j].text in _ASSIGN or t[j].text in ("++", "--") for j in range(L[0], R[1])):
                    self.refuse(k, "an operand assigns or increments")
                    continue
                if not pure(t, *L) and not pure(t, *R):
                    self.refuse(k, "both operands call something (their order would change)")
                    continue
                if op in ("+", "*"):
                    cl, cr = self._numcls(*L), self._numcls(*R)
                    if cl is None or cr is None:
                        self.refuse(k, "an operand of + or * whose type is not known (an operator of a class)")
                        continue
                new = "%s %s %s" % (fn.tx(*R), _MIRROR.get(op, op), wrap(fn, fn.tx(*L), level(t, *L), lv + 1))
                self.add(k, t[L[0]].s, "%s %s %s -> %s" % (fn.tx(*L)[:24], op, fn.tx(*R)[:24], new[:60]),
                         [(t[L[0]].s, t[R[1] - 1].e, new)])

    # ---- chainasgn [10]: a = k; b = k; <-> a = b = k; ---------------------------------------------
    def _dest_asgn(self, n):
        """`D = K;` with D a pure chain and one `=` -> (D range, K range); else None."""
        fn = self.fn
        t = fn.t
        if n.kind != "simple" or n.decl:
            return None
        ops = top_ops(t, n.t0, n.t1 - 1)
        if not ops or ops[0][1] != "=" or min(o[2] for o in ops) < 2:
            return None
        i = ops[0][0]
        if fn.chain_end(n.t0, i) != i or not pure(t, n.t0, i):
            return None
        if any(o[1] in _ASSIGN or o[1] in ("?", ":") for o in ops[1:]):
            return None
        return (n.t0, i), (i + 1, n.t1 - 1)

    def _dtype(self, d):
        fn = self.fn
        ty = fn.type_of(*d) if fn.types is not None else None
        if ty is None and d[1] == d[0] + 1:
            ty = fn.type_of_name(fn.t[d[0]].text, d[0])
        return norm(ty).rstrip("&") if ty else None

    def chainasgns(self):
        fn = self.fn
        t = fn.t
        k = "chainasgn"
        for blk in fn.blocks():
            kids = blk.kids
            da = [self._dest_asgn(n) for n in kids]
            for i in range(len(kids)):
                if da[i] is None or not pure(t, *da[i][1]):
                    continue
                kt = fn.tx(*da[i][1])
                for j in range(i + 1, min(len(kids), i + 5)):
                    if da[j] is None or fn.tx(*da[j][1]) != kt or fn.tx(*da[i][0]) == fn.tx(*da[j][0]):
                        continue
                    D1, D2 = da[i][0], da[j][0]
                    if (roots(t, *D1) | roots(t, *D2)) & idents(t, *da[i][1]):
                        self.refuse(k, "the value reads a destination")
                        break
                    t1, t2 = self._dtype(D1), self._dtype(D2)
                    if t1 is None or t1 != t2:
                        self.refuse(k, "the destinations' types are not known to be one")
                        break
                    A, B = self._neff(kids[i]), self._neff(kids[j])
                    if any(self._dep(B, self._neff(kids[m])) or self._dep(A, self._neff(kids[m])) for m in range(i + 1, j)):
                        self.refuse(k, "a statement between reads or writes a destination or the value")
                        break
                    r1, r2 = fn.region(kids[i]), fn.region(kids[j])
                    if r1 is None or r2 is None:
                        self.refuse(k, "the assignments are not on their own lines")
                        break
                    ind = fn.indent(kids[i])
                    for x, y in ((D1, D2), (D2, D1)):
                        self.add(k, fn.S(kids[i]), "%s = k; %s = k; -> %s = %s = k;" % (
                            fn.tx(*D1), fn.tx(*D2), fn.tx(*x), fn.tx(*y)),
                            [(r1[0], r1[1], "%s%s = %s = %s;" % (ind, fn.tx(*x), fn.tx(*y), kt)), (r2[0], r2[1] + 1, "")])
                    break
            # three or more adjacent
            i = 0
            while i < len(kids):
                j = i
                while j + 1 < len(kids) and da[j + 1] is not None and da[i] is not None and \
                        fn.tx(*da[j + 1][1]) == fn.tx(*da[i][1]) and pure(t, *da[i][1]):
                    j += 1
                if j - i >= 2:
                    ds = [da[m][0] for m in range(i, j + 1)]
                    tys = {self._dtype(d) for d in ds}
                    names = set().union(*[roots(t, *d) for d in ds])
                    reg = fn.region(kids[i], kids[j])
                    if len(tys) == 1 and None not in tys and not names & idents(t, *da[i][1]) and reg and \
                            len({fn.tx(*d) for d in ds}) == len(ds):
                        ind = fn.indent(kids[i])
                        for seq, what in ((ds, "in order"), (ds[::-1], "reversed")):
                            self.add(k, fn.S(kids[i]), "%d stores of one value -> one chain, %s" % (len(ds), what),
                                     [(reg[0], reg[1], "%s%s = %s;" % (ind, " = ".join(fn.tx(*d) for d in seq), fn.tx(*da[i][1])))])
                    i = j + 1
                else:
                    i += 1
        # the reverse: a = b = k;
        for n in fn.nodes:
            if n.kind != "simple" or n.decl:
                continue
            ops = top_ops(t, n.t0, n.t1 - 1)
            eqs = [o[0] for o in ops if o[1] == "="]
            if len(eqs) < 2 or any(o[1] in _ASSIGN and o[1] != "=" for o in ops) or min(o[2] for o in ops) < 2 \
                    or any(o[1] in ("?", ":") for o in ops):
                continue
            bounds = [n.t0] + [e + 1 for e in eqs]
            ds = [(bounds[m], eqs[m]) for m in range(len(eqs))]
            kr = (eqs[-1] + 1, n.t1 - 1)
            if any(fn.chain_end(*d) != d[1] for d in ds) or not pure(t, *kr):
                self.refuse(k, "a = b = k: a destination or the value is not plain")
                continue
            tys = {self._dtype(d) for d in ds}
            if len(tys) != 1 or None in tys:
                self.refuse(k, "a = b = k: the destinations' types are not known to be one")
                continue
            if set().union(*[roots(t, *d) for d in ds]) & idents(t, *kr):
                self.refuse(k, "a = b = k: the value reads a destination")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "the statement is not on its own lines")
                continue
            ind = fn.indent(n)
            kt = fn.tx(*kr)
            split = "\n".join("%s%s = %s;" % (ind, fn.tx(*d), kt) for d in ds[::-1])
            self.add(k, fn.S(n), "a = b = k; -> b = k; a = k;", [(reg[0], reg[1], split)])
            via = "\n".join(["%s%s = %s;" % (ind, fn.tx(*ds[-1]), kt)] +
                            ["%s%s = %s;" % (ind, fn.tx(*ds[m]), fn.tx(*ds[m + 1])) for m in range(len(ds) - 2, -1, -1)])
            self.add(k, fn.S(n), "a = b = k; -> b = k; a = b;", [(reg[0], reg[1], via)])

    # ---- helpers of the statement-moving kinds -----------------------------------------------------------
    _VERB = re.compile(r"^(get|find|first|lookup|fetch|make|create|alloc|read|load|calc|compute)(?=[A-Z])")

    def _derive(self, a, b, avoid=()):
        """A local's name from what initialises it: the callee or the last member (`list->getNext()` ->
        `next`, `a->peer` -> `peer`); None when that name is taken."""
        fn = self.fn
        t = fn.t
        cand = None
        for i in range(a, b):
            if t[i].kind == "id" and i + 1 < b and t[i + 1].text == "(" and t[i].text not in _NOT_TYPE:
                cand = t[i].text
        if cand is None:
            ids = [t[i].text for i in range(a, b) if t[i].kind == "id" and t[i].text not in _NOT_TYPE]
            cand = ids[-1] if ids else None
        if not cand:
            return None
        cand = self._VERB.sub("", cand)
        cand = cand[0].lower() + cand[1:]
        if cand in avoid or fn.declared()[cand] or fn.mentions(cand) or cand in _NOT_TYPE or cand in SCALARS \
                or cand in _QUAL or cand in _BUILTIN_WORDS:
            return None
        return cand

    def _written(self, name, a=None, b=None):
        """A mention of name (in t[a:b]) that stores to it or takes its address."""
        t = self.fn.t
        if getattr(self, "_dnames", None) is None:
            self._dnames = set()
            for n in self.fn.nodes:
                dd = n.decl or (self.fn.for_init(n) if n.kind == "for" else None)
                if dd:
                    self._dnames |= {d[0] for d in dd.decls}
        for i in self.fn.mentions(name, a, b):
            if i in self._dnames:
                continue
            if t[i + 1].text in _ASSIGN or t[i + 1].text in ("++", "--") or t[i - 1].text in ("++", "--") or \
                    (t[i - 1].text == "&" and not _operand_end(t[i - 2])):
                return True
        return False

    def _arm(self, n):
        return n.kids if n.kind == "block" else [n]

    # ---- splitvar / mergevar [11]: one reused local -> two; two of disjoint lives -> one ------------------
    def splitvars(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        loc = self._locals()
        k = "splitvar"
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            name = t[name_i].text
            if arr or ctor or declared[name] != 1 or name not in loc or not self._splittable(n.decl, name_i):
                continue
            ms = [i for i in fn.mentions(name) if i >= n.t1]
            asg = [m for m in fn.nodes if m.kind == "simple" and not m.decl and m.t1 - m.t0 >= 4 and
                   t[m.t0].text == name and t[m.t0 + 1].text == "=" and m.parent is not None and m.parent.kind == "block"]
            if len(asg) + (1 if init else 0) < 2:
                continue
            for s in asg:
                if init is None and s is asg[0]:
                    continue
                B = s.parent
                kids = B.kids
                i0 = kids.index(s)
                nxt = next((m for m in kids[i0 + 1:] if m in asg), None)
                hi = nxt.t1 if nxt else B.t1
                inr = [i for i in ms if s.t1 <= i < hi and not (nxt and i == nxt.t0)]
                if not inr:
                    continue
                if nxt is None and any(i >= B.t1 for i in ms):
                    self.refuse(k, "the local is read after the block of the assignment")
                    continue
                if any(i < s.t0 or i >= hi for i in ms if self._loop_holding(s, i)):
                    self.refuse(k, "the value is carried around a loop")
                    continue
                rng = kids[i0:kids.index(nxt) + 1] if nxt else kids[i0:]
                if any(self._neff(m).label or m.kind == "goto" or any(t[j].text == "goto" for j in range(m.t0, m.t1)) for m in rng):
                    self.refuse(k, "a label, case or goto in the range")
                    continue
                if B.parent is not None and B.parent.kind == "switch":
                    self.refuse(k, "a declaration directly in a switch")
                    continue
                new = self._derive(s.t0 + 2, s.t1 - 1, {name})
                if new is None:
                    self.refuse(k, "no natural name for the second variable (the callee's or member's is taken)")
                    continue
                reg = fn.region(s)
                if reg is None:
                    self.refuse(k, "the assignment is not on its own lines")
                    continue
                edits = [(reg[0], reg[1], "%s%s%s = %s;" % (fn.indent(s), self._head(n, name_i), new, fn.tx(s.t0 + 2, s.t1 - 1)))]
                edits += [(t[i].s, t[i].e, new) for i in inr]
                self.add(k, fn.S(s), "%s = e; .. -> T %s = e; .. (%s split)" % (name, new, name), edits)

    def _loop_holding(self, s, i):
        """A loop holding statement s also holds token i."""
        p = s.parent
        while p is not None:
            if p.kind in ("for", "while", "do") and p.t0 <= i < p.t1:
                return True
            p = p.parent
        return False

    @staticmethod
    def _stem(name):
        s = re.sub(r"\d+$", "", name).lower()
        return s

    def mergevars(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        loc = self._locals()
        k = "mergevar"
        ds = [n for n in fn.nodes if n.decl and len(n.decl.decls) == 1 and n.decl.decls[0][2] is not None and
              not n.decl.decls[0][3] and not n.decl.decls[0][4] and self._splittable(n.decl, n.decl.decls[0][0])
              and declared[t[n.decl.decls[0][0]].text] == 1 and t[n.decl.decls[0][0]].text in loc]
        for n1 in ds:
            x = t[n1.decl.decls[0][0]].text
            tx_ = norm(fn.tx(n1.decl.a, n1.decl.b) + n1.decl.decls[0][1])
            mx = fn.mentions(x)
            for n2 in ds:
                if n2.t0 <= n1.t0:
                    continue
                y = t[n2.decl.decls[0][0]].text
                if norm(fn.tx(n2.decl.a, n2.decl.b) + n2.decl.decls[0][1]) != tx_ or mx[-1] >= n2.t0:
                    continue
                s1, s2 = self._stem(x), self._stem(y)
                if not (s1 == s2 or (min(len(s1), len(s2)) >= 3 and (s1.startswith(s2) or s2.startswith(s1)))):
                    self.refuse(k, "the two names mean different things (one variable reused is not natural)")
                    continue
                if not (n1.parent.t0 <= n2.t0 < n1.parent.t1):
                    self.refuse(k, "the second is declared outside the first's scope")
                    continue
                if any(self._loop_holding(n2, i) and not self._loop_holding(n2, n1.t0) for i in mx):
                    self.refuse(k, "a loop holds the second's declaration and a use of the first")
                    continue
                name_i = n2.decl.decls[0][0]
                edits = [(fn.S(n2), t[name_i].e, x)] + [(t[i].s, t[i].e, x) for i in fn.mentions(y) if i > name_i]
                self.add(k, fn.S(n2), "T %s; .. T %s = e; -> %s = e; (one variable)" % (x, y, x), edits)
        self._merge_hoists(k, declared, loc)

    def _merge_hoists(self, k, declared, loc):
        """Two locals of one type whose scopes do not hold each other's declaration (a loop body's and a later
        statement's, two sibling blocks') -> ONE `T x;` after the function's leading declarations, uninitialised, each
        declaration an assignment (`T x = e;` -> `x = e;`; a bare `T x;` goes), the second renamed.  Names: the same
        stem, or two pointers to one class (ssPostLoadoutActionEvents' `slot` and `rec`: the merged one is `slot`)."""
        fn = self.fn
        t = fn.t
        ds = [n for n in fn.nodes if n.decl and len(n.decl.decls) == 1 and not n.decl.decls[0][3] and
              not n.decl.decls[0][4] and n.parent is not None and n.parent is not fn.body and
              self._splittable(n.decl, n.decl.decls[0][0]) and t[n.decl.decls[0][0]].text in loc]
        ds += [n for n in fn.nodes if n.decl and n.parent is fn.body and len(n.decl.decls) == 1 and
               not n.decl.decls[0][3] and not n.decl.decls[0][4] and n.decl.decls[0][2] is not None and
               self._splittable(n.decl, n.decl.decls[0][0]) and t[n.decl.decls[0][0]].text in loc and
               n not in fn.body.kids[:len(self._top_run())]]
        ds.sort(key=lambda n: n.t0)
        top = self._top_place()
        for a, n1 in enumerate(ds):
            if n1.parent is fn.body:
                continue
            x = t[n1.decl.decls[0][0]].text
            ty = norm(self._head(n1, n1.decl.decls[0][0]) + n1.decl.decls[0][1])
            for n2 in ds[a + 1:]:
                y = t[n2.decl.decls[0][0]].text
                if norm(self._head(n2, n2.decl.decls[0][0]) + n2.decl.decls[0][1]) != ty:
                    continue
                if n1.parent.t0 <= n2.t0 < n1.parent.t1:
                    continue                                # in its scope: the plain merge above
                if declared[x] != (2 if x == y else 1) or (x != y and declared[y] != 1):
                    self.refuse(k, "a name is declared elsewhere in the function too")
                    continue
                s1, s2 = self._stem(x), self._stem(y)
                same = s1 == s2 or (min(len(s1), len(s2)) >= 3 and (s1.startswith(s2) or s2.startswith(s1)))
                cls_ptr = ty.endswith("*") and not all(w in SCALARS for w in ty.rstrip("*").split())
                if not same and not cls_ptr:
                    self.refuse(k, "the two names mean different things (one variable reused is not natural)")
                    continue
                s1_, e1 = n1.parent.t0, n1.parent.t1
                if any(not (s1_ <= i < e1) for i in fn.mentions(x) if x != y) or \
                        (x == y and any(not (s1_ <= i < e1 or n2.parent.t0 <= i < n2.parent.t1) for i in fn.mentions(x))):
                    self.refuse(k, "the name is used outside its scope for something else")
                    continue
                if any(i < n2.t0 for i in fn.mentions(y) if x != y):
                    self.refuse(k, "the second name is used before its declaration")
                    continue
                if top is None or top[0] > fn.S(n1):
                    self.refuse(k, "no leading declarations to put the merged one after")
                    continue
                edits = [(top[0], top[0], "%s%s%s;\n" % (top[1], self._head(n1, n1.decl.decls[0][0]), x))]
                for m in (n1, n2):
                    name_i = m.decl.decls[0][0]
                    if m.decl.decls[0][2] is None:
                        r = fn.region(m)
                        if r is None:
                            edits = None
                            break
                        edits.append((r[0], r[1] + 1, ""))
                    else:
                        edits.append((fn.S(m), t[name_i].e, x))
                if edits is None:
                    self.refuse(k, "a declaration is not on its own lines")
                    continue
                if x != y:
                    edits += [(t[i].s, t[i].e, x) for i in fn.mentions(y) if i > n2.decl.decls[0][0]]
                self.add(k, fn.S(n2), "T %s; in one scope, T %s; in another -> one T %s; at the function's top%s"
                         % (x, y, x, "" if x == y else " (%s renamed %s)" % (y, x)), edits)

    def _top_run(self):
        out = []
        for n in self.fn.body.kids:
            if not n.decl:
                break
            out.append(n)
        return out

    # ---- samereg: two locals of one type whose lives do not meet -> one variable (the allocator's one entry fewer) ----
    def _all_decls(self):
        """[(name, node, scope (t0, t1))] of every declaration of the function: statements (scope: the declaration to
        its block's end), for-inits (the for), parameters (the whole body, node None)."""
        fn = self.fn
        t = fn.t
        out = []
        for n in fn.nodes:
            if n.decl and n.parent is not None:
                for d in n.decl.decls:
                    out.append((t[d[0]].text, n, (n.t0, n.parent.t1)))
            if n.kind == "for":
                fi = fn.for_init(n)
                if fi:
                    for d in fi.decls:
                        out.append((t[d[0]].text, n, (n.t0, n.t1)))
        for p in fn.params:
            out.append((p, None, (fn.body.t0, fn.body.t1)))
        return out

    def _exclusive(self, a, b):
        """Tokens a and b sit in the two arms of one if/else (neither runs when the other does)."""
        ifs = getattr(self, "_ifelse", None)
        if ifs is None:
            ifs = self._ifelse = [(n.then, n.els) for n in self.fn.nodes if n.kind == "if" and n.els is not None]
        for th, el in ifs:
            if (th.t0 <= a < th.t1 and el.t0 <= b < el.t1) or (el.t0 <= a < el.t1 and th.t0 <= b < th.t1):
                return True
        return False

    def _merge_decl(self, n):
        """A one-declarator statement samereg can merge -> dict(name, i (name token), init, ref, key, head) or None:
        a scalar or pointer (`_splittable`), or a reference bound to a postfix chain (`T &a = p->m[ i ];`), which
        becomes a pointer (`T *a = &p->m[ i ];`, `a.f` -> `a->f`)."""
        fn = self.fn
        t = fn.t
        if not n.decl or n.parent is None or n.parent.kind != "block" or len(n.decl.decls) != 1:
            return None
        name_i, ptr, init, ctor, arr = n.decl.decls[0]
        if arr or ctor:
            return None
        ref = "&" in ptr
        if ref:
            if init is None or ptr.count("&") != 1 or "*" in ptr or t[init[0]].text == "{" or \
                    fn.chain_end(init[0], init[1]) != init[1]:
                return None
            head = self._head(n, name_i, False).replace("&", "*")
        else:
            if not self._splittable(n.decl, name_i) or (init is not None and t[init[0]].text == "{"):
                return None
            head = self._head(n, name_i)
        k = head.rfind("*")
        pointee_const = "const" in head[:k] if k >= 0 else False
        return dict(name=t[name_i].text, i=name_i, init=init, ref=ref, head=head,
                    key=(int_class(head).replace("&", "*"), pointee_const))

    def _first_def(self, n, d):
        """Where a merged declaration's variable is first given a value: its declaration with an initialiser, or a
        bare one whose next mention starts a plain assignment statement in the same block -> token index, or None."""
        fn = self.fn
        t = fn.t
        if d["init"] is not None:
            return n.t0
        ms = [i for i in fn.mentions(d["name"], n.t1, n.parent.t1)]
        if not ms:
            return None
        s = next((m for m in n.parent.kids if m.t0 == ms[0]), None)
        if s is None or s.kind != "simple" or s.decl or t[s.t0 + 1].text != "=" or \
                fn.mentions(d["name"], s.t0 + 2, s.t1):
            return None
        return s.t0

    def _counter_spans(self, n, d):
        """A bare `T x;` (no initialiser) used only as a loop counter -> the token spans [(t0, t1)] of the loops that
        set it on entry: a for whose init is `x = e` (e not reading x), or a while/do right after the statement `x =
        e;` (the span starts there); every mention of x after its declaration lies in one of them.  None otherwise.
        Inside such a span x holds nothing it had before, and outside every span it is never read: two such counters
        whose spans do not meet are one variable however their loops interleave (ESCSDelegate::onConnectionAccepted's
        `Int32 i; int k;`, k, i, k, i, i, i: one counter, 2026-12-09)."""
        fn = self.fn
        t = fn.t
        x = d["name"]
        if d["init"] is not None or d["ref"]:
            return None
        ms = fn.mentions(x, n.t1, n.parent.t1)
        if not ms:
            return None
        spans = []
        for L in fn.nodes:
            if not (n.t1 <= L.t0 < n.parent.t1):
                continue
            if L.kind == "for":
                parts = self._for_parts(L)
                if parts is None:
                    continue
                a, b = parts[0]
                head = top_ops(t, a, b)
                end = next((o[0] for o in head if o[1] == ","), b)
                if end - a >= 3 and t[a].text == x and t[a + 1].text == "=" and not fn.mentions(x, a + 2, end):
                    spans.append((L.t0, L.t1))
            elif L.kind in ("while", "do") and L.parent is not None:
                prev = None
                for s in L.parent.kids:
                    if s is L:
                        break
                    prev = s
                if prev is not None and prev.kind == "simple" and not prev.decl and prev.t1 - prev.t0 >= 4 and \
                        t[prev.t0].text == x and t[prev.t0 + 1].text == "=" and \
                        not fn.mentions(x, prev.t0 + 2, prev.t1):
                    spans.append((prev.t0, L.t1))
        if not spans or any(not any(a <= u < b for a, b in spans) for u in ms):
            return None
        return spans

    def samereg_pairs(self, hints=(), cap=None, near=None):
        """[(n1, d1, n2, d2)]: the pairs samereg merges, the `--cut` hints first (pairs of names), then by each second
        local the nearest first; at most `cap` (SAMEREG_CAP) beyond the hints, `near` (SAMEREG_NEAR) first locals
        tried for each second."""
        cap = cap or SAMEREG_CAP
        near = near or SAMEREG_NEAR
        fn = self.fn
        t = fn.t
        k = "samereg"
        if not hasattr(self, "_counter_pairs"):
            self._counter_pairs = set()     # (first, second) declarations merged as loop counters (_counter_spans)
        loc = self._locals()
        addr = set(getattr(self, "_addr", set()))
        decls = [(n, self._merge_decl(n)) for n in fn.nodes]
        decls = [(n, d) for n, d in decls if d is not None]
        decls.sort(key=lambda nd: nd[0].t0)
        alld = self._all_decls()
        body_amp = {t[i + 1].text for i in range(fn.body.t0 + 1, fn.body.t1 - 1)
                    if t[i].text == "&" and t[i + 1].kind == "id" and not _operand_end(t[i - 1])}
        want = set(map(tuple, hints or ()))
        hint, rest = [], []
        for b, (n2, d2) in enumerate(decls):
            seen = 0
            for n1, d1 in reversed(decls[:b]):
                if d1["key"] != d2["key"] or n1.t1 > n2.t0:
                    continue
                hinted = (d1["name"], d2["name"]) in want
                if seen >= near and not hinted:
                    continue
                seen += 1
                why = self._samereg_refusal(n1, d1, n2, d2, alld, loc, addr, body_amp)
                if why:
                    self.refuse(k, why)
                    continue
                (hint if hinted else rest).append((seen, n2.t0, (n1, d1, n2, d2)))
        # by each second local, the nearest first local first, then the next nearest: one round per distance
        rest.sort(key=lambda p: p[:2])
        if len(rest) > cap:
            self.refuse(k, "over %d pairs: the nearest kept (an `alloc --cut` candidate is always kept)" % cap)
            rest = rest[:cap]
        return [p[2] for p in hint] + [p[2] for p in rest]

    def _samereg_refusal(self, n1, d1, n2, d2, alld, loc, addr, body_amp):
        """Why the two locals cannot be one variable, or None."""
        fn = self.fn
        t = fn.t
        x, y = d1["name"], d2["name"]
        for d, n in ((d1, n1), (d2, n2)):
            nm = d["name"]
            if not d["ref"] and (nm not in loc or nm in addr):
                return "an address is taken (or the name is not a plain local)"
            if d["ref"] and nm in body_amp:
                return "a reference's address is taken"
        # other declarations of either name: none may hold the other's scope, or be the same block's
        sc1, sc2 = (n1.t0, n1.parent.t1), (n2.t0, n2.parent.t1)
        for nm, n, (a, b) in alld:
            if n is n1 or n is n2 or nm not in (x, y):
                continue
            if n is None:
                return "a parameter has one of the names"
            if a < sc1[1] and sc1[0] < b or a < sc2[1] and sc2[0] < b:
                return "a name is declared again where the other is in scope"
        # two bare counters: their lives are judged by the loops that set them, not by first and last line
        s1, s2 = self._counter_spans(n1, d1), self._counter_spans(n2, d2)
        if s1 and s2:
            if any(a < d and c < b for a, b in s1 for c, d in s2):
                return "the counters' loops nest: one counts inside a loop of the other"
            self._counter_pairs.add((n1.t0, n2.t0))
            return None
        X = [i for i in fn.mentions(x, n1.t1, sc1[1])]
        Y = [i for i in fn.mentions(y, n2.t1, sc2[1])]
        if not Y:
            return "the second is never used"
        d0x, d0y = self._first_def(n1, d1), self._first_def(n2, d2)
        if d0x is None or d0y is None:
            return "a bare declaration whose first mention is not a plain assignment"
        last_y = max(Y)
        # the first is not used, nor assigned, while the second is live (except in the other arm of an if/else); read
        # in the second's initialiser it may be (`T *b = a->next;` -> `a = a->next;`) when nothing reads it later
        init2 = d2["init"] if d2["init"] is not None and not d2["ref"] else (0, 0)
        for u in X:
            if init2[0] <= u < init2[1] and not any(v > u and v not in range(*init2) for v in X):
                continue
            if d0y <= u <= last_y and not all(self._exclusive(u, v) for v in [n2.t0] + Y):
                return "the lives overlap: the first is used while the second is live"
        # after the second's last use, a read of the first must be in the other arm, or follow an assignment to it
        kills = []
        for s in fn.nodes:
            if s.kind == "simple" and not s.decl and s.t1 - s.t0 >= 3 and t[s.t0].text == x and t[s.t0 + 1].text == "=" \
                    and not fn.mentions(x, s.t0 + 2, s.t1) and s.t0 > last_y:
                kills.append(s)
        for u in X:
            if u <= last_y:
                continue
            if any(s.t0 <= u < s.t1 for s in kills):
                continue
            if any(s.t0 < u and s.parent is not None and s.parent.t0 <= u < s.parent.t1 for s in kills):
                continue
            if all(self._exclusive(u, v) for v in [n2.t0] + Y):
                continue
            return "the lives overlap: the first is read after the second's definition"
        # a loop around the second's definition that also holds a read of the first must redefine the first in it
        p = n2.parent
        while p is not None:
            if p.kind in ("for", "while", "do") and any(p.t0 <= u < p.t1 for u in X) and not (p.t0 <= n1.t0 < p.t1):
                return "the first is carried around a loop that holds the second's definition"
            p = p.parent
        return None

    def sameregs(self):
        """Two locals of one type (a reference and a pointer to one class count as one) whose lives do not meet ->
        one variable: the first's declaration kept (moved, bare, to the innermost block holding both when it sits
        deeper), the second's an assignment (`T *b = e;` -> `a = e;`), each use of the second renamed; a reference
        among them becomes a pointer.  The tool keeps the first's name (`ssm alloc --cut` says which pairs the
        colouring gives one register)."""
        fn = self.fn
        k = "samereg"
        hints = cut_hints(getattr(self, "cfg", None), fn)
        pairs = self.samereg_pairs(hints)
        for n1, d1, n2, d2 in pairs:
            x, y = d1["name"], d2["name"]
            ptr = d1["ref"] or d2["ref"]
            edits = self._samereg_edits(n1, d1, [(n2, d2)])
            if edits is None:
                continue
            if (n1.t0, n2.t0) in self._counter_pairs:
                self.add(k, fn.S(n2), "T %s; T %s; for( %s = .. ) .. for( %s = .. ) -> one counter %s (the loops apart; "
                         "the merged name is the tool's)" % (x, y, x, y, x), edits)
                continue
            self.add(k, fn.S(n2), "T %s; .. T %s = e; -> %s = e; (one variable%s; the merged name is the tool's)"
                     % (x, y, x, ", a reference as a pointer" if ptr else ""), edits)
        # every group of three or more whose lives are pairwise apart, all as one variable (the round's four one-use
        # `ActiveCtrl *` pointers of loadTeamDisableSettings: one entry instead of four, the weights added up)
        for members in self.samereg_groups(hints):
            (n1, d1), rest = members[0], members[1:]
            edits = self._samereg_edits(n1, d1, rest)
            if edits is None:
                continue
            x = d1["name"]
            self.add(k, fn.S(rest[0][0]), "T %s; .. %s -> one variable %s (%d locals of one type whose lives are apart; "
                     "the merged name is the tool's)" % (x, " .. ".join("T %s = e;" % d["name"] for _, d in rest), x,
                                                          len(members)), edits)

    def samereg_groups(self, hints=(), most=SAMEREG_GROUPS):
        """[[(node, decl), ..]]: groups of three or more mergeable locals of one key, every two of them a samereg pair
        (a clique of the pair graph, grown greedily in declaration order from each first local), larger first; at
        most `most`, none a subset of another."""
        pairs = self.samereg_pairs(hints, cap=SAMEREG_GROUP_CAP, near=SAMEREG_GROUP_NEAR)
        ok = set()
        by = {}
        for n1, d1, n2, d2 in pairs:
            ok.add((n1.t0, n2.t0))
            by[n1.t0] = (n1, d1)
            by[n2.t0] = (n2, d2)
        order = sorted(by)
        groups = []
        for a in order:
            g = [a]
            for b in order:
                if b > g[-1] and all((m, b) in ok for m in g):
                    g.append(b)
            if len(g) >= 3 and not any(set(g) <= set(h) for h in groups):
                groups.append(g)
        groups.sort(key=lambda g: (-len(g), g[0]))
        return [[by[x] for x in g] for g in groups[:most]]

    def _samereg_edits(self, n1, d1, rest):
        """The edits that make the locals `rest` ([(node, decl)], declared after n1) the first's variable: its
        declaration kept (or a bare `T x;` in the innermost block holding them all), each other's an assignment (a bare
        one removed), every use renamed, a reference as a pointer -> [edits] or None (refused, said)."""
        fn = self.fn
        t = fn.t
        k = "samereg"
        x = d1["name"]
        nodes = [n1] + [n for n, _ in rest]
        place = self._decl_place(nodes, k)
        if place is None:
            return None
        blk = n1.parent
        while blk is not None and not (blk.kind == "block" and all(blk.t0 <= n.t0 < blk.t1 for n in nodes)):
            blk = blk.parent
        edits = []
        head1 = d1["head"]
        if blk is n1.parent:
            # the first's declaration stays; a reference as a pointer, its own const dropped
            if fn.text[fn.S(n1):t[d1["i"]].s] != head1:
                edits.append((fn.S(n1), t[d1["i"]].s, head1))
            if d1["ref"]:
                edits.append((t[d1["init"][0]].s, t[d1["init"][0]].s, "&"))
        else:
            at, ind = place
            edits.append((at, at, "%s%s%s;\n" % (ind, head1, x)))
            if d1["init"] is None:
                r = fn.region(n1)
                if r is None:
                    self.refuse(k, "a declaration is not on its own lines")
                    return None
                edits.append((r[0], r[1] + 1, ""))
            else:
                edits.append((fn.S(n1), t[d1["init"][0]].s, "%s = %s" % (x, "&" if d1["ref"] else "")))
        for n2, d2 in rest:
            if d2["init"] is None:
                r = fn.region(n2)
                if r is None:
                    self.refuse(k, "a declaration is not on its own lines")
                    return None
                edits.append((r[0], r[1] + 1, ""))
            else:
                edits.append((fn.S(n2), t[d2["init"][0]].s, "%s = %s" % (x, "&" if d2["ref"] else "")))
        for n, d in [(n1, d1)] + list(rest):
            for i in fn.mentions(d["name"], n.t1, n.parent.t1):
                edits.append(self._ref_use(i, x) if d["ref"] else (t[i].s, t[i].e, x))
        if any(e is None for e in edits):
            self.refuse(k, "a reference used in a way the pointer cannot spell")
            return None
        return [e for e in edits if not (e[0] < e[1] and fn.text[e[0]:e[1]] == e[2])]

    def _ref_use(self, i, x):
        """A reference's use at token i as the pointer x's: `r.f` -> `x->f`, `&r` -> `x`, else `*x` (in parentheses
        unless it stands alone as an argument, an initialiser or a return value)."""
        fn = self.fn
        t = fn.t
        if t[i + 1].text == ".":
            return (t[i].s, t[i + 1].e, x + "->")
        if t[i - 1].text == "&" and not _operand_end(t[i - 2]):
            return (t[i - 1].s, t[i].e, x)
        if t[i - 1].text in ("(", ",", "=", "return") and t[i + 1].text in (")", ",", ";"):
            return (t[i].s, t[i].e, "*" + x)
        if t[i + 1].text in ("->", "[", "(", "++", "--"):
            return None
        return (t[i].s, t[i].e, "( *%s )" % x)

    # ---- movetouse [12]: an assignment moved down to its first use, or up to what it reads ----------------
    def movetouses(self):
        fn = self.fn
        t = fn.t
        loc = self._locals()
        k = "movetouse"
        for blk in fn.blocks():
            kids = blk.kids
            sw = blk.parent is not None and blk.parent.kind == "switch"
            for i, S in enumerate(kids):
                pa = self._plain_asgn(S)
                if pa is None or pa[0] not in loc:
                    continue
                x, decl = pa[0], pa[3]
                if sw and decl is not None:
                    continue
                reg = fn.region(S)
                if reg is None:
                    continue
                ES = self._neff(S)
                stext = fn.text[reg[0]:reg[1]] + "\n"
                # down: to just before the first statement that mentions x, as far as is legal
                j = i + 1
                while j < len(kids) and not fn.mentions(x, kids[j].t0, kids[j].t1):
                    P = kids[j]
                    EP = self._neff(P)
                    if P.kind == "label" or EP.label or EP.jump or self._dep(ES, EP) is not None:
                        break
                    j += 1
                if j > i + 1 and (j < len(kids) or decl is None) and j <= len(kids):
                    if j < len(kids) and fn.mentions(x, kids[j].t0, kids[j].t1) or decl is None:
                        last = kids[j - 1]
                        pos = fn.lend(fn.E(last)) + 1
                        if fn.region(last) is not None and pos <= len(fn.text):
                            self.add(k, fn.S(S), "%s moved down %d statements%s" % (
                                fn.ntx(S)[:40], j - i - 1, " (to its first use)" if j < len(kids) and fn.mentions(x, kids[j].t0, kids[j].t1) else ""),
                                [(reg[0], reg[1] + 1, ""), (pos, pos, stext)])
                # up: to just after the last statement that writes what it reads
                j = i - 1
                while j >= 0:
                    P = kids[j]
                    EP = self._neff(P)
                    if P.kind == "label" or EP.label or EP.jump or self._dep(EP, ES) is not None or \
                            fn.mentions(x, P.t0, P.t1):
                        break
                    j -= 1
                if j < i - 1:
                    first = kids[j + 1]
                    r = fn.region(first)
                    if r is not None:
                        self.add(k, fn.S(S), "%s moved up %d statements" % (fn.ntx(S)[:40], i - j - 1),
                                 [(r[0], r[0], stext), (reg[0], reg[1] + 1, "")])
        # `T x;` used only in one body below it, assigned first there -> declared at that assignment (bodydecl's reverse)
        self.declare_in_body(k)

    # ---- callternary [14]: f( a, c ? x : y ); <-> if( c ) f( a, x ); else f( a, y ); ----------------------
    def _call_parts(self, n):
        """`[D =] CALLEE( args );` -> (callee's first token, its `(`, its `)`); else None."""
        fn = self.fn
        t = fn.t
        if n.kind != "simple" or n.decl:
            return None
        a, b = n.t0, n.t1 - 1
        ops = top_ops(t, a, b)
        c0 = a
        if ops:
            if ops[0][1] != "=" or len(ops) != 1:
                return None
            i = ops[0][0]
            if fn.chain_end(a, i) != i or not pure(t, a, i):
                return None
            c0 = i + 1
        e = fn.chain_end(c0, b) if c0 < b else None
        if e is None or e >= b or t[e].text != "(" or match_close(t, e, b) != b - 1 or not pure(t, c0, e):
            return None
        return c0, e, b - 1

    def callternaries(self):
        fn = self.fn
        t = fn.t
        k = "callternary"
        for n in fn.nodes:
            if n.parent is None or n.parent.kind != "block":
                continue
            cp = self._call_parts(n)
            if cp is None:
                continue
            c0, op_, cl = cp
            args = self._commas(op_ + 1, cl) if cl > op_ + 1 else []
            for idx, (a, b) in enumerate(args):
                tr = self._ternary(*self._unparen(a, b))
                if tr is None:
                    continue
                if not all(pure(t, *r) for j, r in enumerate(args) if j != idx):
                    self.refuse(k, "another argument calls something (its order against the condition would change)")
                    continue
                reg = fn.region(n)
                if reg is None:
                    self.refuse(k, "the call is not on its own lines")
                    continue
                c, x, y = tr
                pre, post = fn.text[t[n.t0].s:t[a].s], fn.text[t[b - 1].e:t[n.t1 - 1].e]
                ind, u = fn.indent(n), " " * fn.unit
                text = "%s%s\n%s%s%s%s\n%selse\n%s%s%s%s" % (ind, fn.kw("if", fn.tx(*self._unparen(*c))), ind + u, pre,
                                                           fn.tx(*x), post, ind, ind + u, pre, fn.tx(*y), post)
                self.add(k, fn.S(n), "f( .., c ? x : y ) -> if( c ) f( .., x ); else f( .., y );", [(reg[0], reg[1], text)])
        for n in fn.nodes:
            if n.kind != "if" or n.els is None or n.parent is None or n.parent.kind != "block":
                continue
            th, el = self._arm(n.then), self._arm(n.els)
            if len(th) != 1 or len(el) != 1:
                continue
            th, el = th[0], el[0]
            p1, p2 = self._call_parts(th), self._call_parts(el)
            if p1 is None or p2 is None or fn.tx(th.t0, p1[1]) != fn.tx(el.t0, p2[1]):
                continue
            a1 = self._commas(p1[1] + 1, p1[2]) if p1[2] > p1[1] + 1 else []
            a2 = self._commas(p2[1] + 1, p2[2]) if p2[2] > p2[1] + 1 else []
            if len(a1) != len(a2):
                continue
            diff = [j for j in range(len(a1)) if fn.tx(*a1[j]) != fn.tx(*a2[j])]
            if len(diff) != 1:
                if len(diff) > 1:
                    self.refuse(k, "the two calls differ in more than one argument")
                continue
            j = diff[0]
            if not all(pure(t, *r) for m, r in enumerate(a1) if m != j):
                self.refuse(k, "another argument calls something (its order against the condition would change)")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "the if/else is not on its own lines")
                continue
            c = n.cond
            tern = "%s ? %s : %s" % (wrap(fn, fn.tx(*c), level(t, *c), 3), wrap(fn, fn.tx(*a1[j]), level(t, *a1[j]), 3),
                                     wrap(fn, fn.tx(*a2[j]), level(t, *a2[j]), 3))
            text = fn.indent(n) + fn.text[t[th.t0].s:t[a1[j][0]].s] + tern + fn.text[t[a1[j][1] - 1].e:t[th.t1 - 1].e]
            self.add(k, fn.S(n), "if( c ) f( .., x ); else f( .., y ); -> f( .., c ? x : y );", [(reg[0], reg[1], text)])

    # ---- retvar [15]: several returns <-> one result variable and one return ------------------------------
    def _rname(self):
        fn = self.fn
        d = fn.declared()
        return next((x for x in ("result", "ret", "found", "rc") if not d[x] and not fn.mentions(x)), None)

    def _rdecl(self, name):
        rt = self.fn.rtype
        base = rt.rstrip("* ")
        return "%s %s%s" % (base, "*" * rt[len(base):].count("*"), name)

    def retvars(self):
        fn = self.fn
        t = fn.t
        k = "retvar"
        if fn.void:
            return
        rets = [n for n in fn.nodes if n.kind == "return"]
        words = [w for w in fn.rtype.split() if w != "*"]
        if not fn.rtype or "&" in fn.rtype or not (fn.rtype.endswith("*") or all(w in SCALARS or w in _QUAL for w in words)):
            if len(rets) >= 2:
                self.refuse(k, "the function returns a class or a reference")
            return
        kids = fn.body.kids
        ind, u = (fn.indent(kids[0]) if kids else ""), " " * fn.unit
        # forward: a run of guard returns at the top level, then the rest, then the last return
        if len(rets) >= 2 and kids and kids[-1].kind == "return" and kids[-1].t1 - kids[-1].t0 > 2:
            g0 = next((i for i, n in enumerate(kids) if n.kind == "if" and n.els is None and self._ret_expr(n.then)), None)
            g1 = g0
            while g1 is not None and g1 < len(kids) and kids[g1].kind == "if" and kids[g1].els is None and self._ret_expr(kids[g1].then):
                g1 += 1
            name = self._rname()
            if g0 is None:
                self.refuse(k, "the returns are not guards at the function's top level")
            elif len(rets) != g1 - g0 + 1:
                self.refuse(k, "a return elsewhere than the guards and the last statement")
            elif name is None:
                self.refuse(k, "no free name for the result")
            elif fn.region(kids[g0], kids[-1]) is None:
                self.refuse(k, "the returns are not on lines of their own")
            else:
                guards, prest, final = kids[g0:g1], kids[g1:-1], kids[-1]
                reg = fn.region(kids[g0], final)
                ind = fn.indent(kids[g0])
                vN = fn.tx(final.t0 + 1, final.t1 - 1)
                lines = [ind + self._rdecl(name) + ";"]
                for m, g in enumerate(guards):
                    lines.append(ind + ("else " if m else "") + fn.kw("if", fn.tx(*self._unparen(*g.cond))))
                    lines.append(ind + u + "%s = %s;" % (name, fn.tx(*self._ret_expr(g.then))))
                inner = self._lines_of(prest, self._inner(ind)) if prest else None
                if prest and inner is None:
                    self.refuse(k, "the statements before the last return are not on lines of their own")
                else:
                    lines.append(ind + "else")
                    if prest:
                        lines.append(self._block(ind, "%s\n%s%s = %s;" % (inner, self._inner(ind), name, vN)))
                    else:
                        lines.append(ind + u + "%s = %s;" % (name, vN))
                    lines.append(ind + "return %s;" % name)
                    self.add(k, fn.S(kids[g0]), "%d returns -> one %s and one return" % (len(rets), name),
                             [(reg[0], reg[1], "\n".join(lines))])
                    v1 = self._ret_expr(guards[0].then)
                    if len(guards) == 1 and self._literal(*v1):
                        tag, (neg,) = spell(fn, [guards[0].cond])[0]
                        body = ("%s\n" % inner if prest else "") + "%s%s = %s;" % (self._inner(ind), name, vN)
                        text = "%s%s = %s;\n%s%s\n%s\n%sreturn %s;" % (ind, self._rdecl(name), fn.tx(*v1), ind, fn.kw("if", neg[0]),
                                                                    self._block(ind, body), ind, name)
                        self.add(k, fn.S(kids[g0]), "if( c ) return k; .. return e; -> T %s = k; if( !c ) { .. %s = e; } "
                                 "return %s;" % (name, name, name), [(reg[0], reg[1], text)])
        # the reverse: T r [= k]; .. if( .. ) r = a; else if( .. ) r = b; [else r = c;] return r;
        if len(kids) >= 2 and kids[-1].kind == "return" and kids[-1].t1 - kids[-1].t0 == 3 and kids[-2].kind == "if":
            r = t[kids[-1].t0 + 1].text
            D = next((n for n in kids if n.decl and len(n.decl.decls) == 1 and t[n.decl.decls[0][0]].text == r), None)
            if D is None or fn.declared()[r] != 1:
                return
            I = kids[-2]
            arms, cur, complete = [], I, False
            while True:
                if fn.mentions(r, *cur.cond):
                    arms = None
                    break
                arms.append(cur.then)
                if cur.els is None:
                    break
                if cur.els.kind == "if":
                    cur = cur.els
                    continue
                arms.append(cur.els)
                complete = True
                break
            if arms is None:
                self.refuse(k, "the result is read in a condition")
                return
            sets, falls = [], False
            for arm in arms:
                ms = fn.mentions(r, arm.t0, arm.t1)
                if not ms:
                    falls = True
                    continue
                last = self._arm(arm)[-1]
                if last.kind != "simple" or last.t1 - last.t0 < 4 or t[last.t0].text != r or t[last.t0 + 1].text != "=" \
                        or ms != [last.t0] or fn.region(last) is None:
                    self.refuse(k, "the result is set other than by the last statement of each branch")
                    return
                sets.append(last)
            between = fn.mentions(r, D.t1, I.t0)
            init = D.decl.decls[0][2]
            need = falls or not complete
            if between or not sets:
                return
            if need and (init is None or not self._literal(*init)):
                self.refuse(k, "a path keeps the result's first value, which is not a constant")
                return
            dr, fr = fn.region(D), fn.region(kids[-1])
            if dr is None or fr is None:
                return
            edits = [(dr[0], dr[1] + 1, "")]
            edits += [(fn.S(s), fn.E(s), "return %s;" % fn.tx(s.t0 + 2, s.t1 - 1)) for s in sets]
            edits.append((fr[0], fr[1], "%sreturn %s;" % (fn.indent(kids[-1]), fn.tx(*init))) if need else (fr[0] - 1, fr[1], ""))
            self.add(k, fn.S(D), "T %s; .. %s = a; .. return %s; -> return a; at each" % (r, r, r), edits)

    def _literal(self, a, b):
        t = self.fn.t
        if b - a == 2 and t[a].text == "-":
            a += 1
        return b == a + 1 and (t[a].kind in ("num", "chr") or t[a].text in ("NULL", "true", "false"))

    # ---- elsereturn [16]: if( c ) { ..; return; } rest <-> if( c ) { ..; return; } else { rest } ----------
    def elsereturns(self):
        fn = self.fn
        t = fn.t
        k = "elsereturn"
        declared = fn.declared()
        for blk in fn.blocks():
            ft = fn.falls_to(blk)
            if ft not in ("end", "continue"):
                continue
            # a function's last block after `if( c ) { ..; return; }`; a loop body's after `if( c ) continue;` (or
            # a return): bcc32 halves the rest after `if( c ) continue;` and not in the else (the fold: lessons/registers.md)
            jumps = ("return",) if ft == "end" else ("return", "continue")
            kids = blk.kids
            for i, n in enumerate(kids[:-1]):
                if n.kind != "if" or n.els is not None or self._arm(n.then)[-1].kind not in jumps:
                    continue
                rest = kids[i + 1:]
                if any(r.kind == "label" or self._neff(r).label for r in rest):
                    self.refuse(k, "a label in the rest")
                    continue
                rn = fn.region(n)
                body = self._lines_of(rest, self._inner(fn.indent(n))) if rn else None
                if body is None:
                    self.refuse(k, "the if or the rest is not on lines of its own")
                    continue
                ind = fn.indent(n)
                end = fn.region(rest[0], rest[-1])[1]
                jk = self._arm(n.then)[-1].kind
                self.add(k, fn.S(n), "if( c ) { ..%s } rest -> .. else { rest }" % jk,
                         [(rn[0], end, fn.text[rn[0]:rn[1]] + "\n%selse\n%s" % (ind, self._block(ind, body)))])
                if len(rest) == 1 and rest[0].kind not in ("if",):
                    one = self._lines_of(rest, ind + " " * fn.unit)
                    self.add(k, fn.S(n), "if( c ) { ..%s } stmt -> .. else stmt" % jk,
                             [(rn[0], end, fn.text[rn[0]:rn[1]] + "\n%selse\n%s" % (ind, one))])
        # anywhere: `if( a ) { ..; return; } if( b ) {..}` -> `.. else if( b ) {..}` (the then-arm leaves, so the else
        # changes no code; it leaves the first if's end label in the list, which keeps an enclosing arm from folding:
        # Damage::repair's self arm)
        for blk in fn.blocks():
            kids = blk.kids
            for i, n in enumerate(kids[:-1]):
                nxt = kids[i + 1]
                if n.kind != "if" or n.els is not None or nxt.kind != "if" or \
                        self._arm(n.then)[-1].kind not in ("return", "continue", "break"):
                    continue
                rn, rx = fn.region(n), fn.region(nxt)
                if rn is None or rx is None:
                    self.refuse(k, "the if or the next if is not on lines of its own")
                    continue
                ind = fn.indent(n)
                nt = fn.text[fn.S(nxt):rx[1]]
                # the next if's later lines keep their place relative to its first
                lab = "if( a ) { ..%s } if( b ) .. -> .. else if( b ) .." % self._arm(n.then)[-1].kind
                self.add(k, fn.S(n), lab, [(rn[0], rx[1], fn.text[rn[0]:rn[1]] + "\n%selse %s" % (ind, nt))])
                # inside an arm of an if/else: composed (generate) with that if/else's arms swapped and every local
                # declared where it is first assigned -- Damage::repair's match, whose three parts each score below
                # the text they start from (155 layout: 139, 140, 155 by themselves)
                p = blk.parent
                while p is not None and not (p.kind == "if" and p.els is not None):
                    p = p.parent
                if p is not None and k in self.kinds:
                    self.compose.append((fn.line(fn.S(n)), lab, fn.line(fn.S(p))))
        for n in fn.nodes:
            if n.kind != "if" or n.els is None or n.parent is None or n.parent.kind != "block" or \
                    self._arm(n.then)[-1].kind not in ("return", "continue", "break"):
                continue
            reg = fn.region(n)
            if reg is None:
                continue
            ind = fn.indent(n)
            els = n.els
            kw = n.then.t1
            if t[kw].text != "else" or fn.text[fn.lstart(t[kw].s):t[kw].s].strip() or not fn._tail_ok(t[kw].e):
                self.refuse(k, "the else does not stand on a line of its own")
                continue
            if els.kind == "block":
                if not els.kids or not fn.indent_ok(els):
                    continue
                inner = self._lines_of(els.kids, ind)
                tops = [x for x in els.kids if x.decl]
            else:
                inner = self._lines_of([els], ind)
                tops = [els] if els.decl else []
            if inner is None:
                self.refuse(k, "the else branch is not on lines of its own")
                continue
            if any(declared[t[d[0]].text] > 1 for x in tops for d in x.decl.decls):
                self.refuse(k, "a declaration of the else branch would clash in the enclosing block")
                continue
            then_end = fn.lend(fn.E(n.then))
            self.add(k, fn.S(n), "if( c ) { ..%s } else { rest } -> .. rest" % self._arm(n.then)[-1].kind,
                     [(reg[0], reg[1], fn.text[reg[0]:then_end] + "\n" + inner)])
        self._breakelses(k)

    def elsebreaks(self):
        """The else after an arm that leaves, anywhere (a switch arm, a loop body, a block): `if( c ) { ..; J } S..`
        <-> `.. else { S.. }` (J break, continue or return; S.. the statements up to the next case label or the
        block's end; also with a trailing jump of S.. left after the else, and `else S` for one statement); and `if( c )
        { A } else { B } J` <-> `if( c ) { A J } else { B J }`.  The same jumps either way; the labels the lowered ifs
        leave differ, so which ifs fold (bcc32 halves the statement of an if that folds: reference/BCC32-ALLOCATOR.md,
        "Which ifs are halved") and the weights do.  ChatPlugin::consoleCallback's flushChannel (ca4a5e7c): `if( c ) {
        ..; break; } delete event;` -> `.. else delete event;`.  elsereturn keeps the forms it had (a loop body's or the
        function's last block); the duplicates are dropped by text."""
        fn = self.fn
        t = fn.t
        k = "elsebreak"
        jumps = ("break", "continue", "return")
        for blk in fn.blocks():
            kids = blk.kids
            for i, n in enumerate(kids):
                if n.kind != "if":
                    continue
                arm = self._arm(n.then)
                if n.els is None and arm and arm[-1].kind in jumps and i + 1 < len(kids):
                    j = i + 1
                    while j < len(kids) and kids[j].kind != "label":
                        j += 1
                    rest = kids[i + 1:j]
                    if not rest or rest[0].kind == "if":
                        continue                            # `else if`: elsereturn's
                    names = {t[d[0]].text for x in rest if x.decl for d in x.decl.decls}
                    if any(fn.mentions(nm, rest[-1].t1, blk.t1) for nm in names):
                        self.refuse(k, "a declaration of the rest is used after it")
                        continue
                    rn = fn.region(n)
                    rr = fn.region(rest[0], rest[-1])
                    if rn is None or rr is None or any(self._neff(r).label for r in rest):
                        self.refuse(k, "the if or the rest is not on lines of its own")
                        continue
                    ind = fn.indent(n)
                    head = ""                               # the edit starts after the if: a rewrite inside it combines
                    jk = arm[-1].kind
                    forms = [("if( c ) { ..%s } rest -> .. else { rest }" % jk,
                              rest, None)]
                    if len(rest) >= 2 and rest[-1].kind in jumps:
                        forms.append(("if( c ) { ..%s } rest %s -> .. else { rest } %s" % (jk, rest[-1].kind, rest[-1].kind),
                                      rest[:-1], rest[-1]))
                    for lab, inner_nodes, tail in forms:
                        inner = self._lines_of(inner_nodes, self._inner(ind))
                        if inner is None:
                            continue
                        new = head + "\n%selse\n%s" % (ind, self._block(ind, inner))
                        one = None
                        if len(inner_nodes) == 1 and inner_nodes[0].kind not in ("if",) and not inner_nodes[0].decl:
                            one = head + "\n%selse\n%s" % (ind, self._lines_of(inner_nodes, ind + " " * fn.unit))
                        if tail is not None:
                            tl = "\n" + self._lines_of([tail], ind)
                            new += tl
                            one = one + tl if one else None
                        self.add(k, fn.S(n), lab, [(rn[1], rr[1], new)])
                        if one:
                            self.add(k, fn.S(n), lab.replace("else { rest }", "else stmt"), [(rn[1], rr[1], one)])
                # `if( c ) { A } else { B } J` <-> the jump in both arms
                if n.els is None or n.els.kind == "if":
                    continue
                nxt = kids[i + 1] if i + 1 < len(kids) else None
                rn = fn.region(n)
                ind = fn.indent(n) if rn else ""
                head = fn.text[rn[0]:fn.lend(t[n.cond[1]].e)] if rn else None
                if head is None or "\n" in head or not fn._tail_ok(t[n.cond[1]].e):
                    continue
                a_arm, b_arm = self._arm(n.then), self._arm(n.els)
                if nxt is not None and nxt.kind in jumps and a_arm and b_arm and a_arm[-1].kind not in jumps and b_arm[-1].kind not in jumps:
                    rx = fn.region(n, nxt)
                    ta = self._stmt_body(n.then, ind)
                    tb = self._stmt_body(n.els, ind)
                    if rx is None or ta is None or tb is None:
                        self.refuse(k, "the if/else or the jump after it is not on lines of its own")
                        continue
                    jt = fn.ntx(nxt)
                    inner = self._inner(ind)
                    new = "%s\n%s\n%selse\n%s" % (head, self._block(ind, ta + "\n" + inner + jt), ind,
                                                  self._block(ind, tb + "\n" + inner + jt))
                    self.add(k, fn.S(n), "if( c ) { A } else { B } %s -> the %s in both arms" % (jt, jt), [(rx[0], rx[1], new)])
                elif (a_arm and b_arm and a_arm[-1].kind in jumps and b_arm[-1].kind in jumps and len(a_arm) > 1
                      and len(b_arm) > 1 and fn.ntx(a_arm[-1]) == fn.ntx(b_arm[-1])):
                    rx = fn.region(n)
                    ta = self._lines_of(a_arm[:-1], self._inner(ind))
                    tb = self._lines_of(b_arm[:-1], self._inner(ind))
                    if rx is None or ta is None or tb is None:
                        continue
                    jt = fn.ntx(a_arm[-1])
                    new = "%s\n%s\n%selse\n%s\n%s%s" % (head, self._block(ind, ta), ind, self._block(ind, tb), ind, jt)
                    self.add(k, fn.S(n), "if( c ) { A %s } else { B %s } -> .. %s after the if/else" % (jt, jt, jt),
                             [(rx[0], rx[1], new)])

    def _breakelses(self, k):
        """At the end of a loop body: `if( c ) break; S;` (S one statement, the body's last) <-> `if( !c ) S; else
        break;`.  bcc32 counts a statement in an if's arm at half the weight around it, so S's mentions weigh less
        inside the arm (PlayerManager::sendScoreboardColumns: `start += ev->taken;` moved into the arm matched)."""
        fn = self.fn
        t = fn.t

        def one(n, kinds):
            """n's single statement (a block of one, or the statement), when its kind is in kinds."""
            x = n.kids[0] if n.kind == "block" and len(n.kids) == 1 else n
            return x if x.kind in kinds and not x.decl else None
        for blk in fn.blocks():
            if fn.falls_to(blk) != "continue" or not blk.kids:
                continue
            kids = blk.kids
            self._breakelse_blocks(k, blk, one)
            last = kids[-1]
            ind = fn.indent(last)
            arm = ind + " " * fn.unit
            # `if( a ) { body }` ending the loop body <-> `if( !a ) continue; else { body }`: the same code; the body
            # halved in the first, whole in the second (`if( c ) continue;`'s fold is undone by the else: the matched
            # playingAnimationsChanged)
            if last.kind == "if" and last.els is None and not (self._arm(last.then) and
                                                                self._arm(last.then)[-1].kind in ("continue", "break", "return")):
                reg = fn.region(last)
                inner = self._stmt_body(last.then, ind) if reg is not None else None
                if reg is not None and inner is None:
                    self.refuse(k, "the if's body is not on lines of its own")
                for tag, (neg,) in (spell(fn, [last.cond]) if inner is not None else []):
                    self.add(k, fn.S(last), "if( a ) { body } -> if( !a ) continue; else { body }%s"
                             % (" [%s]" % tag if tag else ""),
                             [(reg[0], reg[1], "%s%s\n%scontinue;\n%selse\n%s" % (
                                 ind, fn.kw("if", neg[0]), arm, ind, self._block(ind, inner)))])
            if last.kind == "if" and last.els is not None and one(last.then, ("continue",)):
                reg = fn.region(last)
                inner = self._stmt_body(last.els, ind) if reg is not None else None
                if reg is not None and inner is None:
                    self.refuse(k, "the else is not on lines of its own")
                for tag, (neg,) in (spell(fn, [last.cond]) if inner is not None else []):
                    self.add(k, fn.S(last), "if( c ) continue; else { body } -> if( !c ) { body }%s"
                             % (" [%s]" % tag if tag else ""),
                             [(reg[0], reg[1], "%s%s\n%s" % (ind, fn.kw("if", neg[0]), self._block(ind, inner)))])
            if last.kind == "if" and last.els is not None and one(last.els, ("break",)):
                s = one(last.then, ("simple",))
                reg = fn.region(last) if s is not None else None
                body = self._lines_of([s], ind) if reg is not None else None
                if s is not None and body is None:
                    self.refuse(k, "the if/else is not on lines of its own")
                for tag, (neg,) in (spell(fn, [last.cond]) if body is not None else []):
                    self.add(k, fn.S(last), "if( c ) S; else break; -> if( !c ) break; S%s" % (" [%s]" % tag if tag else ""),
                             [(reg[0], reg[1], "%s%s\n%sbreak;\n%s" % (ind, fn.kw("if", neg[0]), arm, body))])
            if len(kids) >= 2 and kids[-2].kind == "if" and kids[-2].els is None and one(kids[-2].then, ("break",)):
                n, s = kids[-2], last
                if s.kind != "simple" or s.decl or self._neff(s).label:
                    self.refuse(k, "after `if( c ) break;` the loop body's last statement is no plain statement")
                    continue
                reg, body = fn.region(n, s), self._lines_of([s], arm)
                if reg is None or body is None:
                    self.refuse(k, "the if or the statement after it is not on lines of its own")
                    continue
                for tag, (neg,) in spell(fn, [n.cond]):
                    self.add(k, fn.S(n), "if( c ) break; S -> if( !c ) S; else break;%s" % (" [%s]" % tag if tag else ""),
                             [(reg[0], reg[1], "%s%s\n%s\n%selse\n%sbreak;" % (ind, fn.kw("if", neg[0]), body, ind, arm))])

    def _breakelse_blocks(self, k, blk, one):
        """`if( c ) break; S1; S2; ..` (the rest of a loop body, two statements or more, declarations too) <-> `if( !c )
        { S1; S2; .. } else break;`: Vehicle::buildDamageRegionNodeTables' region loop (6bf1491d) matched in the second
        form, the rest's statements (and `next`'s declaration) weighed in the arm."""
        fn = self.fn
        t = fn.t
        kids = blk.kids
        declared = fn.declared()
        for j, n in enumerate(kids[:-2]):
            if not (n.kind == "if" and n.els is None and one(n.then, ("break",))):
                continue
            rest = kids[j + 1:]
            if any(x.kind == "label" or self._neff(x).label for x in rest):
                self.refuse(k, "a label in the loop body's rest after `if( c ) break;`")
                continue
            ind = fn.indent(n)
            reg = fn.region(n, rest[-1])
            body = self._lines_of(rest, self._inner(ind)) if reg is not None else None
            if body is None:
                self.refuse(k, "the if or the rest of the loop body is not on lines of its own")
                continue
            for tag, (neg,) in spell(fn, [n.cond]):
                self.add(k, fn.S(n), "if( c ) break; S.. -> if( !c ) { S.. } else break;%s" % (" [%s]" % tag if tag else ""),
                         [(reg[0], reg[1], "%s%s\n%s\n%selse\n%sbreak;" % (
                             ind, fn.kw("if", neg[0]), self._block(ind, body), ind, self._inner(ind)))])
        last = kids[-1] if kids else None
        if last is not None and last.kind == "if" and last.els is not None and one(last.els, ("break",)) \
                and last.then.kind == "block" and len(last.then.kids) >= 2:
            a = last.then.kids
            names = {t[d[0]].text for x in a if x.decl for d in x.decl.decls}
            ind = fn.indent(last)
            reg = fn.region(last)
            body = self._lines_of(a, ind) if reg is not None else None
            if any(declared[nm] > 1 for nm in names):
                self.refuse(k, "a declaration of the arm would clash in the loop body")
            elif any(x.kind == "label" or self._neff(x).label for x in a):
                self.refuse(k, "a label in the arm")
            elif body is None:
                self.refuse(k, "the if/else is not on lines of its own")
            else:
                for tag, (neg,) in spell(fn, [last.cond]):
                    self.add(k, fn.S(last), "if( c ) { S.. } else break; -> if( !c ) break; S..%s" % (
                        " [%s]" % tag if tag else ""),
                        [(reg[0], reg[1], "%s%s\n%sbreak;\n%s" % (ind, fn.kw("if", neg[0]), self._inner(ind), body))])

    # ---- paramcopy [21]: T x = param; -> the parameter itself; and the reverse ---------------------------
    def paramcopies(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        self._locals()
        k = "paramcopy"
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or init[1] - init[0] != 1 or t[init[0]].text not in fn.params:
                continue
            p, x = t[init[0]].text, t[name_i].text
            if declared[x] != 1 or declared[p] != 1:
                self.refuse(k, "the copy or the parameter is declared twice")
                continue
            if norm(fn.tx(n.decl.a, n.decl.b) + " " + ptr) != fn.params[p] or p in self._addr:
                self.refuse(k, "the copy's type is not the parameter's (or the parameter is a reference)")
                continue
            xs = [i for i in fn.mentions(x) if i > name_i]
            wx, wp = self._written(x), self._written(p)
            if (wx or wp) and fn.mentions(p, n.t1):
                self.refuse(k, "the copy or the parameter is written, and the parameter is read after the copy")
                continue
            reg = fn.region(n)
            if reg is None or not xs:
                continue
            self.add(k, fn.S(n), "T %s = %s; -> %s at every use" % (x, p, p), [(reg[0], reg[1] + 1, "")] + [(t[i].s, t[i].e, p) for i in xs])
            if not wx and not wp and len(xs) >= 2:
                self.add(k, t[xs[0]].s, "%s -> %s at its first use only" % (x, p), [(t[xs[0]].s, t[xs[0]].e, p)])
                self.add(k, t[xs[-1]].s, "%s -> %s at its last use only" % (x, p), [(t[xs[-1]].s, t[xs[-1]].e, p)])
        # the reverse: a parameter read twice or more gets a copy, declared first
        kids = fn.body.kids
        if not kids or fn.region(kids[0]) is None:
            return
        for p, ty in fn.params.items():
            ms = fn.mentions(p)
            if len(ms) < 2 or p not in fn.phead or _numclass(ty) is None or self._written(p) or p in self._addr:
                continue
            if declared[p] != 1:
                continue
            new = next((c for c in (p[0], p[:2]) if c != p and not declared[c] and not fn.mentions(c) and c not in _NOT_TYPE), None)
            if new is None:
                self.refuse(k, "the reverse: no free name for the copy")
                continue
            at = fn.region(kids[0])[0]
            self.add(k, fn.S(kids[0]), "parameter %s -> a copy %s declared first" % (p, new),
                     [(at, at, "%s%s%s = %s;\n" % (fn.indent(kids[0]), fn.phead[p], new, p))] + [(t[i].s, t[i].e, new) for i in ms])

    # ---- derefhoist [22]: ( *list )[ i ] -> a named reference to *list; and back -------------------------
    def derefhoists(self):
        fn = self.fn
        t = fn.t
        k = "derefhoist"
        groups = {}
        for i in range(fn.body.t0, fn.body.t1 - 3):
            if t[i].text == "(" and t[i + 1].text == "*" and t[i + 2].kind == "id":
                c = match_close(t, i)
                if fn.chain_end(i + 2, c) == c and c + 1 < len(t) and t[c + 1].text in ("[", ".") and \
                        not (i > 0 and (t[i - 1].kind == "id" and t[i - 1].text not in _NOT_TYPE)):
                    groups.setdefault(fn.tx(i + 2, c), []).append((i, c))
        for p, occ in groups.items():
            a, b = occ[0][0] + 2, occ[0][1]
            dty = _deref(fn.type_of(a, b))
            if dty is None:
                self.refuse(k, "the pointer's type is not known")
                continue
            blk = None
            for x in fn.blocks():
                if x.kids and x.kids[0].t0 <= occ[0][0] and occ[-1][1] < x.kids[-1].t1 and (blk is None or x.t0 > blk.t0):
                    blk = x
            kid = self._kid_of(blk, occ[0][0]) if blk else None
            if kid is None or fn.region(kid) is None or (blk.parent is not None and blk.parent.kind == "switch"):
                self.refuse(k, "no statement of its own lines to declare the reference before")
                continue
            names = roots(t, a, b) - {"this"}
            ptr_copy = dty.endswith("*")
            mem = ptr_copy or any(t[j].text in ("->", "[") for j in range(a, b)) or not (names <= self._locals())
            why = self._writes(kid.t0, occ[-1][0], names, mem) if mem else self._writes(kid.t0, occ[-1][0], names, False, plain=True)
            if why:
                self.refuse(k, why)
                continue
            name = "items" if "<" in dty and not fn.declared()["items"] and not fn.mentions("items") else \
                self._fresh(dty, fn.declared())
            if name is None:
                continue
            base = dty.rstrip("*")
            decl = ("%s *%s = *%s;" % (base, name, p)) if ptr_copy else ("%s &%s = *%s;" % (dty, name, p))
            r = fn.region(kid)
            self.add(k, t[occ[0][0]].s, "( *%s ) at %d uses -> %s" % (p, len(occ), decl),
                     [(r[0], r[0], "%s%s\n" % (fn.indent(kid), decl))] + [(t[i].s, t[c].e, name) for i, c in occ])
        # the reverse: T &x = *p; used as x[ .. ] / x. -> ( *p )
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or t[init[0]].text != "*" or fn.chain_end(init[0] + 1, init[1]) != init[1] or \
                    ("&" not in ptr and "*" not in ptr):
                continue
            x = t[name_i].text
            uses = [i for i in fn.mentions(x) if i > name_i]
            ok = ("[", ".") if "&" in ptr else ("[",)
            if not uses or any(t[i + 1].text not in ok for i in uses) or fn.declared()[x] != 1:
                continue
            names = roots(t, init[0] + 1, init[1]) - {"this"}
            why = self._writes(n.t1, uses[-1], names, "*" in ptr or any(t[j].text in ("->", "[") for j in range(*init)))
            if why:
                self.refuse(k, "the reverse: " + why)
                continue
            reg = fn.region(n)
            if reg is None:
                continue
            p = fn.tx(init[0] + 1, init[1])
            self.add(k, fn.S(n), "%s = *%s; -> ( *%s ) at its %d uses" % (x, p, p, len(uses)),
                     [(reg[0], reg[1] + 1, "")] + [(t[i].s, t[i].e, "( *%s )" % p if fn.sp == " " else "(*%s)" % p) for i in uses])

    # ---- scopeblock [23]: a declaration into the innermost block of its uses; and one level up ------------
    def scopeblocks(self):
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        k = "scopeblock"
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block":
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            name = t[name_i].text
            if declared[name] != 1 or ctor:
                continue
            ms = [i for i in fn.mentions(name) if i > name_i]
            if not ms:
                continue
            B = n.parent
            C = None
            for x in fn.blocks():
                if x is not B and B.t0 < x.t0 and x.t0 <= ms[0] and ms[-1] < x.t1 and (C is None or x.t0 > C.t0):
                    C = x
            if C is None:
                continue
            path = []
            m = C
            while m is not None and m is not B:
                path.append(m)
                m = m.parent
            target = None
            for m in reversed(path):
                if m.kind in ("for", "while", "do"):
                    break
                if m.kind == "block" and not (m.parent is not None and m.parent.kind == "switch") and m.kids:
                    target = m
            if target is None:
                self.refuse(k, "the uses are inside a loop the declaration is outside of")
                continue
            if init is not None:
                if not pure(t, *init):
                    self.refuse(k, "an initialiser with a call would run only when the block does")
                    continue
                why = self._writes(n.t1, target.t0, idents(t, *init) - {"this"}, self._eff(*init).rmem)
                if why:
                    self.refuse(k, why)
                    continue
            reg, r2 = fn.region(n), fn.region(target.kids[0])
            if reg is None or r2 is None:
                self.refuse(k, "the declaration or the block's first statement is not on its own lines")
                continue
            text = fn.place((fn.text[reg[0]:reg[1]].split("\n"), len(fn.indent(n))), fn.indent(target.kids[0]))
            self.add(k, fn.S(n), "T %s; into the block of its uses (L%d)" % (name, fn.line(t[target.t0].s)),
                     [(reg[0], reg[1] + 1, ""), (r2[0], r2[0], text + "\n")])
        # the reverse: a declaration hoisted one block up
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block" or n.parent is fn.body:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            name = t[name_i].text
            if declared[name] != 1 or ctor or arr:
                continue
            if init is not None and not self._splittable(n.decl, name_i):
                self.refuse(k, "hoist: a class object or reference (no bare form)")
                continue
            if init is None and not self._splittable(n.decl, name_i):
                continue
            B = n.parent.parent
            while B is not None and B.kind != "block":
                B = B.parent
            if B is None or (B.parent is not None and B.parent.kind == "switch"):
                continue
            kidB = self._kid_of(B, n.t0)
            rb, reg = fn.region(kidB), fn.region(n)
            if rb is None or reg is None:
                self.refuse(k, "hoist: not on lines of its own")
                continue
            line = "%s%s%s;\n" % (fn.indent(kidB), self._head(n, name_i), name)
            edits = [(rb[0], rb[0], line), (fn.S(n), t[name_i].s, "") if init is not None else (reg[0], reg[1] + 1, "")]
            self.add(k, fn.S(n), "T %s; hoisted one block up (L%d)" % (name, fn.line(rb[0])), edits)

    # ---- constlocal [24]: a literal used twice or more held in a local --------------------------------------
    def constlocals(self):
        fn = self.fn
        t = fn.t
        k = "constlocal"
        declared = fn.declared()
        cands = []
        floats = {}
        for i in range(fn.body.t0, fn.body.t1):
            x = t[i]
            if x.kind == "num" and not x.text.lower().startswith("0x") and re.search(r"[.eE]|[fF]$", x.text) and \
                    t[i - 1].text != "case":
                floats.setdefault(x.text, []).append(i)
        cands += [(lit, occ, "float" if lit[-1] in "fF" else "double") for lit, occ in floats.items() if len(occ) >= 2]
        for L in fn.nodes:
            if L.kind not in ("for", "while", "do"):
                continue
            ints = {}
            for i in range(L.body.t0, L.body.t1):
                x = t[i]
                if x.kind == "num" and not re.search(r"[.eE]|[fF]$", x.text) and x.text not in ("0", "1") and \
                        t[i - 1].text not in ("case", "[") and t[i + 1].text != "]":
                    ints.setdefault(x.text, []).append(i)
            cands += [(lit, occ, "Int32") for lit, occ in ints.items() if len(occ) >= 2 and lit not in floats]
        seen = set()
        for lit, occ, ty in sorted(cands, key=lambda c: -len(c[1]))[:4]:
            if (lit, occ[0]) in seen:
                continue
            seen.add((lit, occ[0]))
            name = self._litname(occ[0])
            if declared[name] or fn.mentions(name):
                self.refuse(k, "the literal's local would clash with a name in use")
                continue
            blk = None
            for x in fn.blocks():
                if x.kids and x.kids[0].t0 <= occ[0] and occ[-1] < x.kids[-1].t1 and (blk is None or x.t0 > blk.t0):
                    blk = x
            kid = self._kid_of(blk, occ[0]) if blk else None
            if kid is None or fn.region(kid) is None or (blk.parent is not None and blk.parent.kind == "switch"):
                self.refuse(k, "no statement of its own lines to declare the local before")
                continue
            places = [kid] + ([fn.body.kids[0]] if blk is not fn.body and fn.region(fn.body.kids[0]) else [])
            for where in places:
                r = fn.region(where)
                for const in ("", "const "):
                    self.add(k, t[occ[0]].s, "%s at %d uses -> %s%s %s = %s;%s" % (lit, len(occ), const, ty, name, lit,
                                                                                  " at the top" if where is not kid else ""),
                             [(r[0], r[0], "%s%s%s %s = %s;\n" % (fn.indent(where), const, ty, name, lit))] +
                             [(t[i].s, t[i].e, name) for i in occ])

    def _litname(self, i):
        t = self.fn.t
        near = {t[i - 1].text, t[i + 1].text}
        if near & {"<", ">", "<=", ">="}:
            return "limit"
        if near & {"*", "/", "*=", "/="}:
            return "scale"
        if near & {"+", "-", "+=", "-="}:
            return "step"
        return "value"

    # ---- reversecond [26]: the arms of an if/else or ?: swapped, the condition negated ---------------------
    def reverseconds(self):
        fn = self.fn
        t = fn.t
        k = "reversecond"
        for n in fn.nodes:
            if n.kind != "if" or n.els is None:
                continue
            if n.els.kind == "if":
                self.refuse(k, "an else-if chain")
                continue
            reg = fn.region(n)
            ind = fn.indent(n) if reg else ""
            arms = []
            for arm, braced_needed in ((n.els, n.els.kind in ("if", "for", "while", "do")), (n.then, False)):
                if arm.kind == "block" or braced_needed:
                    body = self._stmt_body(arm, ind)
                    arms.append(self._block(ind, body) if body is not None else None)
                else:
                    bl = fn.body_lines(arm)
                    arms.append(fn.place(bl, ind + " " * fn.unit) if bl is not None and fn.region(arm) else None)
            if reg is None or None in arms:
                self.refuse(k, "the if/else is not on lines of its own")
                continue
            for tag, (neg,) in spell(fn, [n.cond]):
                text = "%s%s\n%s\n%selse\n%s" % (ind, fn.kw("if", neg[0]), arms[0], ind, arms[1])
                self.add(k, fn.S(n), "if( c ) A else B -> if( !c ) B else A%s" % (" [%s]" % tag if tag else ""), [(reg[0], reg[1], text)])
        for a, b in self._exprs():
            ops = top_ops(t, a, b)
            asg = next((o[0] for o in ops if o[1] in _ASSIGN), None)
            if asg is not None:
                a = asg + 1
            tr = self._ternary(a, b)
            if tr is None:
                continue
            c, x, y = tr
            for tag, (neg,) in spell(fn, [c]):
                new = "%s ? %s : %s" % (wrap(fn, neg[0], neg[1], 3), wrap(fn, fn.tx(*y), level(t, *y), 3), wrap(fn, fn.tx(*x), level(t, *x), 3))
                self.add(k, t[a].s, "c ? x : y -> !c ? y : x%s" % (" [%s]" % tag if tag else ""), [(t[a].s, t[b - 1].e, new)])

    # ---- caseblock [27]: case K: { .. } break; <-> case K: { ..; break; } -----------------------------------
    def caseblocks(self):
        fn = self.fn
        k = "caseblock"
        for sw in fn.nodes:
            if sw.kind != "switch" or sw.body.kind != "block":
                continue
            kids = sw.body.kids
            for i in range(1, len(kids)):
                blk = kids[i]
                if blk.kind != "block" or kids[i - 1].kind != "label" or not blk.kids or not fn.indent_ok(blk):
                    continue
                last = blk.kids[-1]
                if i + 1 < len(kids) and kids[i + 1].kind == "break":
                    brk = kids[i + 1]
                    rb, rl = fn.region(brk), fn.region(last)
                    if rb is None or rl is None or last.kind in ("break", "return", "continue", "goto"):
                        self.refuse(k, "the arm's block or break is not on lines of its own, or ends in a jump")
                        continue
                    self.add(k, fn.S(blk), "case K: { .. } break; -> case K: { ..; break; }",
                             [(rl[1], rl[1], "\n%sbreak;" % fn.indent(last)), (rb[0] - 1, rb[1], "")])
                elif last.kind == "break" and len(blk.kids) > 1 and (i + 1 == len(kids) or kids[i + 1].kind == "label"):
                    rl = fn.region(last)
                    close = fn.t[blk.t1 - 1]
                    if rl is None or fn.text[fn.lstart(fn.S(blk)):fn.S(blk)].strip():
                        self.refuse(k, "the arm's block or break is not on lines of its own")
                        continue
                    self.add(k, fn.S(blk), "case K: { ..; break; } -> case K: { .. } break;",
                             [(rl[0] - 1, rl[1], ""), (fn.lend(close.s), fn.lend(close.s), "\n%sbreak;" % fn.indent(blk))])

    # ---- inlineapply [25]: written-out code replaced by the one-expression inline whose body it is ------------
    def _sites(self):
        """Every subexpression that could be a call's place: whole expressions, assignment right sides,
        operands of binary operators and of ?:, without their parentheses."""
        t = self.fn.t
        out = set()
        for a, b in self._exprs():
            ops = top_ops(t, a, b)
            asg = next((o[0] for o in ops if o[1] in _ASSIGN), None)
            rngs = [(a, b)] + ([(asg + 1, b)] if asg is not None else [])
            for r in rngs:
                nodes = []
                self._binnodes(*r, nodes)
                tr = self._ternary(*r)
                for x in [r] + [y for nd in nodes for y in (nd[1], nd[2])] + (list(tr) if tr else []):
                    out.add(x)
                    out.add(self._unparen(*x))
        return sorted(x for x in out if x[1] - x[0] >= 3)

    def _unify(self, pat, a, b):
        """Bind the pattern's variables to primary expressions so that it spells t[a:b] exactly."""
        t = self.fn.t
        bind = {}

        def ends(si):
            x = t[si]
            if x.kind in ("num", "chr", "str"):
                return [si + 1]
            if x.text == "-" and si + 1 < b and t[si + 1].kind == "num":
                return [si + 2]
            if x.kind == "id" and (x.text not in _NOT_TYPE or x.text == "this"):
                i = si + 1
            elif x.text == "(":
                i = match_close(t, si, b) + 1
            else:
                return []
            out = [i]
            while i < b:
                if t[i].text in (".", "->") and i + 1 < b and t[i + 1].kind == "id":
                    i += 2
                elif t[i].text in ("[", "("):
                    i = match_close(t, i, b) + 1
                else:
                    break
                out.append(i)
            return out

        def go(pi, si):
            if pi == len(pat):
                return si == b
            if si >= b:
                return False
            item = pat[pi]
            if item[0] == "tok":
                return t[si].text == item[1] and go(pi + 1, si + 1)
            if item[0] == "acc":
                if t[si].text not in (".", "->") or bind.get("acc", t[si].text) != t[si].text:
                    return False
                had = "acc" in bind
                bind["acc"] = t[si].text
                if go(pi + 1, si + 1):
                    return True
                if not had:
                    del bind["acc"]
                return False
            v = item[1]
            if v in bind:
                s0, s1 = bind[v]
                L = s1 - s0
                return si + L <= b and [x.text for x in t[si:si + L]] == [x.text for x in t[s0:s1]] and go(pi + 1, si + L)
            for e in reversed(ends(si)):
                if e <= b:
                    bind[v] = (si, e)
                    if go(pi + 1, e):
                        return True
                    del bind[v]
            return False
        try:
            return dict(bind) if go(0, a) else None
        except (ParseError, RecursionError, IndexError):
            return None

    def _derives(self, ty, cls, seen=None):
        """Type ty is class cls or derives from it."""
        types = self.fn.types
        ty = re.sub(r"<.*", "", norm(ty or "").rstrip("&*")).split("::")[-1]
        if ty == cls:
            return True
        hit = types._class(ty) if types else None
        seen = seen or set()
        if hit is None or ty in seen:
            return False
        seen.add(ty)
        return any(self._derives(b, cls, seen) for b in hit[3])

    def inlineapplies(self):
        fn = self.fn
        t = fn.t
        k = "inlineapply"
        cfg = getattr(self, "cfg", None)
        fk = hash(fn.text[:fn.lo])
        if _FILE_INL.get("k") != fk:
            _FILE_INL.clear()
            _FILE_INL.update(k=fk, v=scan_inlines(fn.text[:fn.lo], "<file>"))
        inls = inline_index(cfg) + _FILE_INL["v"]
        if not inls or fn.types is None:
            return
        heads = reachable_headers(cfg, fn.text)
        pats = []
        for inl in inls:
            if inl.name == fn.name:
                continue
            members = None
            if inl.cls:
                r = fn.types.members(inl.cls)
                members = set(r[0]) if r else None
                if members is None:
                    continue
            pat, toks, bad = [], inl.pat, False
            for j, x in enumerate(toks):
                after = j > 0 and toks[j - 1].text in (".", "->", "::")
                if x.kind == "id" and x.text in inl.params and not after:
                    pat.append(("var", x.text))
                elif members and x.kind == "id" and x.text in members and not after and \
                        not (j + 1 < len(toks) and toks[j + 1].text == "("):
                    pat += [("var", "this"), ("acc",), ("tok", x.text)]
                elif x.text == "this":
                    bad = True
                else:
                    pat.append(("tok", x.text))
            if bad or (inl.cls and not any(p == ("acc",) for p in pat)) or \
                    any(("var", p) not in pat for p in inl.params):
                continue
            lits = {p[1] for p in pat if p[0] == "tok"}
            pats.append((inl, pat, lits))
        done = 0
        for a, b in self._sites():
            texts = {x.text for x in t[a:b]}
            for inl, pat, lits in pats:
                if not lits <= texts or done >= 24:
                    continue
                bind = self._unify(pat, a, b)
                if bind is None:
                    continue
                done += 1
                if any(not pure(t, *r) for v, r in bind.items() if v != "acc"):
                    self.refuse(k, "an argument has a side effect (the inline evaluates it a different number of times)")
                    continue
                args = [fn.tx(*bind[p]) for p in inl.params]
                if inl.cls:
                    obj = bind["this"]
                    ty = fn.type_of(*obj)
                    if ty is not None and bind["acc"] == "->":
                        ty = _deref(ty)
                    if ty is None:
                        self.refuse(k, "the object's type is not known")
                        continue
                    if not self._derives(ty, inl.cls):
                        continue
                    if inl.private and fn.cls != inl.cls:
                        self.refuse(k, "a private member of another class")
                        continue
                    o = fn.tx(*obj)
                    if level(t, *obj) < 15:
                        o = fn.P(o)
                    call = "%s%s%s%s" % (o, bind["acc"], inl.name, fn.P(", ".join(args)) if args else "()")
                else:
                    if inl.path != "<file>" and os.path.basename(inl.path).lower() not in heads:
                        self.refuse(k, "the inline's header is not included")
                        continue
                    bad = False
                    for p, pty in zip(inl.params, inl.ptypes):
                        want = pty.rstrip("&")
                        r = bind[p]
                        got = fn.type_of(*r) if fn.chain_end(r[0], r[1]) == r[1] else None
                        if VALUE_CLASS.match(want) or not _numclass(want):
                            if got is None or norm(got).rstrip("&") != want:
                                bad = True
                        elif self._numcls(*r) is None:
                            bad = True
                    if bad:
                        self.refuse(k, "an argument's type is not known to be the parameter's")
                        continue
                    call = "%s%s" % (inl.name, fn.P(", ".join(args)))
                self.add(k, t[a].s, "%s -> %s" % (fn.tx(a, b)[:40], call[:60]), [(t[a].s, t[b - 1].e, call)])

    # ---- addrinline: T *p = &obj->m; .. f( p ) .. -> &obj->m at every use; and the reverse -------------------
    def addrinlines(self):
        fn = self.fn
        t = fn.t
        k = "addrinline"
        declared = fn.declared()
        loc = self._locals()
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or "*" not in ptr or "&" in ptr or t[init[0]].text != "&" or \
                    fn.chain_end(init[0] + 1, init[1]) != init[1] or init[1] - init[0] < 4:
                continue
            p = t[name_i].text
            c0, c1 = init[0] + 1, init[1]
            uses = [i for i in fn.mentions(p) if i > name_i]
            if not uses or declared[p] != 1:
                continue
            if self._written(p):
                self.refuse(k, "the pointer local is assigned or its address taken")
                continue
            if any(t[j].text == "(" for j in range(c0, c1)):
                self.refuse(k, "the address is of a call's result")
                continue
            names = roots(t, c0, c1) - {"this"}
            mem = any(t[j].text in ("->", "[") for j in range(c0 + 2, c1)) or not names <= loc
            why = self._writes(n.t1, uses[-1], names, mem) if mem else self._writes(n.t1, uses[-1], names, False, plain=True)
            if why:
                self.refuse(k, why)
                continue
            chain = fn.tx(c0, c1)
            edits = []
            for u in uses:
                if t[u + 1].text == "->":
                    edits.append((t[u].s, t[u + 1].e, chain + "."))
                elif t[u - 1].text == "*" and not _operand_end(t[u - 2]):
                    edits.append((t[u - 1].s, t[u].e, chain))
                elif t[u + 1].text in ("[", "(", "."):
                    edits = None
                    break
                else:
                    edits.append((t[u].s, t[u].e, "&" + chain))
            reg = fn.region(n)
            if edits is None or reg is None:
                self.refuse(k, "the pointer is indexed or the declaration is not on its own lines")
                continue
            self.add(k, fn.S(n), "T *%s = &%s; -> &%s at its %d uses" % (p, chain[:30], chain[:30], len(uses)),
                     [(reg[0], reg[1] + 1, "")] + edits)
        # the reverse: a repeated &a->b named once
        for blk in fn.blocks():
            if not blk.kids:
                continue
            seen = {}
            for i in range(blk.kids[0].t0, blk.kids[-1].t1):
                if t[i].text == "&" and not _operand_end(t[i - 1]) and t[i + 1].kind == "id":
                    e = fn.chain_end(i + 1, blk.t1)
                    if e and e > i + 2 and not (e < len(t) and t[e].text in ("(", "[", ".", "->")):
                        seen.setdefault(fn.tx(i + 1, e), []).append((i, e))
            for key, occ in seen.items():
                if len(occ) < 2:
                    continue
                first = self._kid_of(blk, occ[0][0])
                ty = fn.type_of(occ[0][0] + 1, occ[0][1])
                if ty is None or ty.endswith("[]"):
                    self.refuse(k, "the reverse: the member's type is not known")
                    continue
                name = t[occ[0][1] - 1].text
                if declared[name] or fn.mentions(name) or name in _NOT_TYPE:
                    self.refuse(k, "the reverse: a local named after the member would clash")
                    continue
                names = roots(t, occ[0][0] + 1, occ[0][1]) - {"this"}
                mem = any(t[j].text in ("->", "[") for j in range(occ[0][0] + 3, occ[0][1])) or not names <= loc
                why = self._writes(first.t0, occ[-1][0], names, mem) if mem else \
                    self._writes(first.t0, occ[-1][0], names, False, plain=True)
                if why:
                    self.refuse(k, "the reverse: " + why)
                    continue
                reg = fn.region(first)
                if reg is None or (blk.parent is not None and blk.parent.kind == "switch"):
                    continue
                cst = "const " if fn.const_decl(t[occ[0][0] + 1].text) else ""
                decl = "%s%s%s *%s = &%s;\n" % (fn.indent(first), cst, ty.rstrip("&"), name, key)
                self.add(k, t[occ[0][0]].s, "&%s at its %d uses -> one T *%s" % (key[:30], len(occ), name),
                         [(reg[0], reg[0], decl)] + [(t[i].s, t[e - 1].e, name) for i, e in occ])

    # ---- loophoist: a loop body's declarations before the loop, assigned inside; and the reverse ---------------
    def loophoists(self):
        fn = self.fn
        t = fn.t
        k = "loophoist"
        declared = fn.declared()
        for L in fn.nodes:
            if L.kind not in ("for", "while", "do") or L.body.kind != "block" or L.parent is None or L.parent.kind != "block":
                continue
            run = []
            for m in L.body.kids:
                if not m.decl:
                    break
                run.append(m)
            ok = []
            for m in run:
                good = all(declared[t[d[0]].text] == 1 and not d[3] and not d[4] and
                           all(L.t0 <= i < L.t1 for i in fn.mentions(t[d[0]].text)) for d in m.decl.decls) and \
                    self._splittable(m.decl, m.decl.decls[0][0]) and (len(m.decl.decls) == 1 or all(d[2] is None for d in m.decl.decls)) \
                    and fn.region(m) is not None
                if not good:
                    self.refuse(k, "a declaration of the loop body that cannot stand bare before the loop")
                    break
                ok.append(m)
            rl = fn.region(L)
            if not ok or rl is None:
                continue
            ind = fn.indent(L)
            sets = [ok] + ([[m] for m in ok] if len(ok) > 1 else [])
            for S in sets:
                lines, edits, cur = [], [], None
                for m in S:
                    base = self._head(m, m.decl.decls[0][0]).rstrip()
                    base = base.rstrip("*& ").rstrip() if base.endswith(("*", "&")) else base
                    dcl = ["%s%s" % (d[1].replace(" ", ""), t[d[0]].text) for d in m.decl.decls]
                    if cur is not None and cur[0] == base:
                        cur[1].extend(dcl)
                    else:
                        cur = (base, dcl)
                        lines.append(cur)
                    reg = fn.region(m)
                    d = m.decl.decls[0]
                    if d[2] is not None:
                        edits.append((reg[0], reg[1], "%s%s = %s;" % (fn.indent(m), t[d[0]].text, fn.tx(*d[2]))))
                    else:
                        edits.append((reg[0], reg[1] + 1, ""))
                text = "".join("%s%s %s;\n" % (ind, b, ", ".join(ds)) for b, ds in lines)
                edits.append((rl[0], rl[0], text))
                names = ", ".join(t[d[0]].text for m in S for d in m.decl.decls)
                self.add(k, fn.S(L), "loop body's %s declared before the loop, assigned inside" % names, edits)
        # the reverse: bare declarations before a loop whose body assigns them first
        for D in fn.nodes:
            if not D.decl or D.parent is None or D.parent.kind != "block" or any(d[2] or d[3] or d[4] for d in D.decl.decls):
                continue
            if not self._splittable(D.decl, D.decl.decls[0][0]):
                continue
            rd = fn.region(D)
            if rd is None:
                continue
            got = []
            for d in D.decl.decls:
                x = t[d[0]].text
                ms = [i for i in fn.mentions(x) if i > d[0]]
                if not ms or declared[x] != 1:
                    break
                L = self._kid_of(D.parent, ms[0])
                if L is None or L.kind not in ("for", "while", "do") or L.body.kind != "block" or \
                        not all(L.body.t0 <= i < L.body.t1 for i in ms):
                    break
                s = self._kid_of(L.body, ms[0])
                if s is None or s.kind != "simple" or s.decl or s.t0 != ms[0] or t[s.t0 + 1].text != "=" or \
                        fn.mentions(x, s.t0 + 1, s.t1) or fn.region(s) is None:
                    break
                got.append((d, s))
            if len(got) != len(D.decl.decls):
                if got or any(fn.mentions(t[d[0]].text) for d in D.decl.decls):
                    self.refuse(k, "the reverse: a declared name is not first assigned at the top level of one loop's body")
                continue
            head = fn.tx(D.decl.a, D.decl.b)
            edits = [(rd[0], rd[1] + 1, "")]
            for d, s in got:
                edits.append((fn.S(s), fn.S(s), "%s %s" % (head, d[1].replace(" ", ""))))
            self.add(k, fn.S(D), "T %s; before the loop -> declared where the body assigns it" %
                     ", ".join(t[d[0]].text for d, _ in got), edits)

    # ---- inequality [36]: x < k <-> x <= k - 1 and kin, the adjusted literal written --------------------------
    _UNSIGNED = re.compile(r"\b(unsigned|UInt8|UInt16|UInt32|DWORD|WORD|BYTE|UINT|size_t)\b")

    def inequalities(self):
        fn = self.fn
        t = fn.t
        k = "inequality"
        for a, b in self._exprs():
            nodes = []
            self._binnodes(a, b, nodes)
            for i, L, R, lv in nodes:
                op = t[i].text
                if op not in ("<", "<=", ">", ">="):
                    continue
                lit, other, left = (R, L, False) if self._intlit(*R) is not None else (L, R, True)
                v = self._intlit(*lit)
                if v is None:
                    continue
                if self._numcls(*other) != "int":
                    self.refuse(k, "the other operand is not known to be an integer")
                    continue
                d = {"<": -1, "<=": 1, ">": 1, ">=": -1}[op] * (-1 if left else 1)
                nop = {"<": "<=", "<=": "<", ">": ">=", ">=": ">"}[op]
                nv = v + d
                ty = fn.type_of(*other) if fn.chain_end(other[0], other[1]) == other[1] else None
                if nv < 0 and (ty is None or self._UNSIGNED.search(ty)):
                    self.refuse(k, "the adjusted literal is negative against an unsigned or unknown type")
                    continue
                if abs(nv) > 0x7fffffff:
                    self.refuse(k, "the literal is at the type's limit")
                    continue
                old = t[lit[1] - 1].text
                suf = re.search(r"[uUlL]*$", old).group(0)
                num = ("0x%x" % nv if nv >= 0 else "-0x%x" % -nv) if old.lower().startswith("0x") else str(nv)
                self.add(k, t[L[0]].s, "%s %s %s -> %s %s" % (fn.tx(*L)[:20], op, fn.tx(*R)[:20], nop, num + suf),
                         [(t[i].s, t[i].e, nop), (t[lit[0]].s, t[lit[1] - 1].e, num + suf)])

    def _intlit(self, a, b):
        t = self.fn.t
        neg = b - a == 2 and t[a].text == "-"
        if b - a != 1 + neg or t[b - 1].kind != "num":
            return None
        s = t[b - 1].text.rstrip("uUlL")
        try:
            v = int(s, 16) if s.lower().startswith("0x") else int(s) if s.isdigit() else None
        except ValueError:
            return None
        return None if v is None else (-v if neg else v)

    # ---- expandpartial [37]: one use of a local replaced by its initialiser --------------------------------
    def expandpartials(self):
        fn = self.fn
        t = fn.t
        k = "expandpartial"
        declared = fn.declared()
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block":
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or arr or "&" in ptr or t[init[0]].text == "{":
                continue
            name = t[name_i].text
            uses = [i for i in fn.mentions(name) if i > name_i]
            if len(uses) < 2 or declared[name] != 1 or not self._splittable(n.decl, name_i) or self._written(name):
                continue
            if not pure(t, *init):
                self.refuse(k, "an initialiser with a call")
                continue
            base = [x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL]
            if "*" not in ptr and set(base) & _NARROW:
                self.refuse(k, "a narrow or bool local (its conversion would move)")
                continue
            R = self._eff(*init)
            for u in uses[:6]:
                if self._loop_between(u, n.parent):
                    self.refuse(k, "the use is in a loop the declaration is outside of")
                    continue
                why = self._changed(n.t1, u, R)
                if why:
                    self.refuse(k, why)
                    continue
                self.add(k, t[u].s, "%s -> its initialiser at this use only" % name, [self._put(u, *init)])

    # ---- returnbreak [39]: a dead break; after a case arm's return, added or dropped ----------------------
    def returnbreaks(self):
        fn = self.fn
        k = "returnbreak"
        for sw in fn.nodes:
            if sw.kind != "switch" or sw.body.kind != "block":
                continue
            kids = sw.body.kids
            for i, n in enumerate(kids):
                nxt = kids[i + 1] if i + 1 < len(kids) else None
                ret = n if n.kind == "return" else (n.kids[-1] if n.kind == "block" and n.kids and n.kids[-1].kind == "return" else None)
                if ret is not None and (nxt is None or nxt.kind == "label"):
                    r = fn.region(ret)
                    if r is None:
                        self.refuse(k, "the return is not on its own lines")
                        continue
                    self.add(k, fn.S(ret), "case ..: return x; -> return x; break;", [(r[1], r[1], "\n%sbreak;" % fn.indent(ret))])
                if n.kind == "return" and nxt is not None and nxt.kind == "break":
                    r = fn.region(nxt)
                    if r is not None:
                        self.add(k, fn.S(nxt), "return x; break; -> return x;", [(r[0] - 1, r[1], "")])
                if n.kind == "block" and len(n.kids) >= 2 and n.kids[-1].kind == "break" and n.kids[-2].kind == "return":
                    r = fn.region(n.kids[-1])
                    if r is not None:
                        self.add(k, fn.S(n.kids[-1]), "return x; break; } -> return x; }", [(r[0] - 1, r[1], "")])

    # ---- boolset [40]: b = false; if( c ) b = true; <-> b = c; ----------------------------------------------
    def boolsets(self):
        fn = self.fn
        t = fn.t
        k = "boolset"
        for blk in fn.blocks():
            kids = blk.kids
            for j, n in enumerate(kids):
                pa = self._plain_asgn(n)
                if pa is None:
                    continue
                x, _, (a, b), decl = pa
                if fn.type_of_name(x, n.t1) != "bool":
                    continue
                reg = fn.region(n)
                head = self._head(n, decl.decls[0][0]) if decl else ""          # a const flag loses its const
                ind = fn.indent(n) if reg else ""
                v = fn.tx(a, b)
                m = kids[j + 1] if j + 1 < len(kids) else None
                if v in ("false", "true") and m is not None and m.kind == "if" and m.els is None:
                    th = self._arm(m.then)
                    if len(th) == 1 and th[0].kind == "simple" and fn.ntx(th[0]).replace(" ", "") == "%s=%s;" % (x, "true" if v == "false" else "false"):
                        if fn.mentions(x, *m.cond):
                            self.refuse(k, "the flag is read in its own condition")
                            continue
                        r2 = fn.region(n, m)
                        if r2 is None:
                            self.refuse(k, "not on lines of its own")
                            continue
                        c = fn.tx(*self._unparen(*m.cond))
                        if v == "true":
                            tag, (neg,) = spell(fn, [m.cond])[0]
                            c = neg[0]
                        self.add(k, fn.S(n), "%s = %s; if( c ) %s = %s; -> %s = %sc;" % (x, v, x, v == "false" and "true" or "false", x,
                                                                                      "!" if v == "true" else ""),
                                 [(r2[0], r2[1], "%s%s%s = %s;" % (ind, head, x, c))])
                        continue
                # the reverse: b = c; (c a test) -> b = false; if( c ) b = true;
                ops = {o[1] for o in top_ops(t, a, b)}
                if reg is None or not (ops & (_CMP | {"&&", "||"}) or t[a].text == "!") or fn.mentions(x, a, b):
                    continue
                self.add(k, fn.S(n), "%s = c; -> %s = false; if( c ) %s = true;" % (x, x, x),
                         [(reg[0], reg[1], "%s%s%s = false;\n%s%s\n%s%s = true;" % (ind, head, x, ind, fn.kw("if", fn.tx(*self._unparen(a, b))),
                                                                              ind + " " * fn.unit, x))])

    # ---- addrindex [41]: &p[ i ] <-> p + i; p = &p[ i ]; <-> p += i; ----------------------------------------
    def addrindexes(self):
        fn = self.fn
        t = fn.t
        k = "addrindex"
        for i in range(fn.body.t0 + 1, fn.body.t1 - 3):
            if t[i].text == "&" and not _operand_end(t[i - 1]) and t[i + 1].kind == "id" and t[i + 2].text == "[":
                c = match_close(t, i + 2)
                if t[c + 1].text in (".", "->", "[", "(", "++", "--"):
                    continue
                ty = fn.type_of_name(t[i + 1].text, i)
                if ty is None or not ty.endswith(("*", "[]")) or t[i - 1].text in (".", "->"):
                    self.refuse(k, "&p[ i ]: p is not a pointer or array of a known type")
                    continue
                idx = fn.tx(i + 3, c)
                lv = level(t, i + 3, c)
                new = "%s + %s" % (t[i + 1].text, idx if lv > 11 else fn.P(idx))
                if t[i - 1].text not in ("(", ",", "=", "return") or t[c + 1].text not in (")", ",", ";"):
                    new = fn.P(new)
                # p = &p[ i ];  ->  p += i;
                st = self._node_at(i)
                if st is not None and st.kind == "simple" and not st.decl and st.t0 + 2 == i and t[st.t0].text == t[i + 1].text \
                        and t[st.t0 + 1].text == "=" and c + 2 == st.t1:
                    self.add(k, t[i].s, "%s = &%s[ i ]; -> %s += i;" % ((t[i + 1].text,) * 3),
                             [(t[st.t0].s, t[c].e, "%s += %s" % (t[i + 1].text, idx))])
                self.add(k, t[i].s, "&%s[ i ] -> %s + i" % (t[i + 1].text, t[i + 1].text), [(t[i].s, t[c].e, new)])
        for a, b in self._exprs():
            nodes = []
            self._binnodes(a, b, nodes)
            for i, L, R, lv in nodes:
                if t[i].text != "+" or L[1] - L[0] != 1 or t[L[0]].kind != "id":
                    continue
                ty = fn.type_of_name(t[L[0]].text, L[0])
                if ty is None or not ty.endswith("*") or self._numcls(*R) != "int":
                    continue
                self.add(k, t[i].s, "%s + i -> &%s[ i ]" % (t[L[0]].text, t[L[0]].text),
                         [(t[L[0]].s, t[R[1] - 1].e, "&%s[ %s ]" % (t[L[0]].text, fn.tx(*R)))])
        for n in fn.nodes:
            if n.kind == "simple" and not n.decl and n.t1 - n.t0 >= 4 and t[n.t0].kind == "id" and t[n.t0 + 1].text == "+=":
                ty = fn.type_of_name(t[n.t0].text, n.t0)
                if ty and ty.endswith("*") and self._numcls(n.t0 + 2, n.t1 - 1) == "int":
                    p = t[n.t0].text
                    self.add(k, fn.S(n), "%s += i; -> %s = &%s[ i ];" % (p, p, p),
                             [(t[n.t0].s, t[n.t1 - 2].e, "%s = &%s[ %s ]" % (p, p, fn.tx(n.t0 + 2, n.t1 - 1)))])

    # ---- preinc [42]: x++; if( x > n ) <-> if( ++x > n ) ------------------------------------------------------
    def preincs(self):
        fn = self.fn
        t = fn.t
        k = "preinc"
        loc = self._locals()
        for blk in fn.blocks():
            kids = blk.kids
            for j in range(len(kids) - 1):
                n, m = kids[j], kids[j + 1]
                if n.kind != "simple" or n.t1 - n.t0 != 3 or m.kind != "if" or m.cond[1] - m.cond[0] < 1:
                    continue
                if t[n.t0].text in ("++", "--"):
                    op, x = t[n.t0].text, t[n.t0 + 1].text
                elif t[n.t0 + 1].text in ("++", "--"):
                    op, x = t[n.t0 + 1].text, t[n.t0].text
                else:
                    continue
                if x not in loc or t[m.cond[0]].text != x:
                    if x in loc and fn.mentions(x, *m.cond):
                        self.refuse(k, "the condition does not start with the variable")
                    continue
                if t[m.cond[0] + 1].text in (".", "->", "[", "("):
                    # `--p->flags` is `--( p->flags )` (ssTargetPrevContact)
                    self.refuse(k, "the variable is dereferenced first (++p->x increments the member)")
                    continue
                reg = fn.region(n)
                if reg is None:
                    continue
                c0 = t[m.cond[0]]
                self.add(k, fn.S(n), "%s%s; if( %s .. ) -> if( %s%s .. )" % (x, op, x, op, x),
                         [(reg[0], reg[1] + 1, ""), (c0.s, c0.e, op + x)])
        for n in fn.nodes:
            if n.kind != "if" or n.parent is None or n.parent.kind != "block":
                continue
            c = n.cond[0]
            if t[c].text in ("++", "--") and t[c + 1].kind == "id" and t[c + 1].text in loc and \
                    not (c + 2 < len(t) and t[c + 2].text in (".", "->", "[")):
                reg = fn.region(n)
                if reg is None:
                    continue
                x = t[c + 1].text
                self.add(k, fn.S(n), "if( %s%s .. ) -> %s%s; if( %s .. )" % (t[c].text, x, x, t[c].text, x),
                         [(reg[0], reg[0], "%s%s%s;\n" % (fn.indent(n), x, t[c].text)), (t[c].s, t[c + 1].e, x)])

    # ---- incdec [43]: x++; / ++x; / x += 1; ------------------------------------------------------------------
    def incdecs(self):
        fn = self.fn
        t = fn.t
        k = "incdec"
        for n in fn.nodes:
            if n.kind != "simple" or n.decl:
                continue
            a, b = n.t0, n.t1 - 1
            if a + 1 < b and t[a].text in ("++", "--") and fn.chain_end(a + 1, b) == b:
                xr, d = (a + 1, b), t[a].text
            elif b - 1 > a and t[b - 1].text in ("++", "--") and fn.chain_end(a, b - 1) == b - 1:
                xr, d = (a, b - 1), t[b - 1].text
            elif b - a >= 3 and t[b - 2].text in ("+=", "-=") and t[b - 1].text == "1" and fn.chain_end(a, b - 2) == b - 2:
                xr, d = (a, b - 2), "++" if t[b - 2].text == "+=" else "--"
            else:
                continue
            if not pure(t, *xr):
                continue
            x = fn.tx(*xr)
            have = fn.tx(a, b)
            for new in ("%s%s" % (x, d), "%s%s" % (d, x), "%s %s= 1" % (x, d[0])):
                if new.replace(" ", "") != have.replace(" ", ""):
                    self.add(k, t[a].s, "%s; -> %s;" % (have, new), [(t[a].s, t[b - 1].e, new)])

    # ---- negate [44]: x = -x; <-> x *= -1; ------------------------------------------------------------------
    def negates(self):
        fn = self.fn
        t = fn.t
        k = "negate"
        for n in fn.nodes:
            if n.kind != "simple" or n.decl:
                continue
            a, b = n.t0, n.t1 - 1
            ops = top_ops(t, a, b)
            if not ops or ops[0][2] != 2:
                continue
            i, op = ops[0][0], ops[0][1]
            if not pure(t, a, i) or fn.chain_end(a, i) != i:
                continue
            x = fn.tx(a, i)
            if op == "=" and t[i + 1].text == "-" and fn.tx(i + 2, b) == x:
                self.add(k, t[a].s, "%s = -%s; -> %s *= -1;" % (x, x, x), [(t[i].s, t[b - 1].e, "*= -1")])
            elif op == "*=" and fn.tx(i + 1, b).replace(" ", "") in ("-1", "-1.0f", "-1.0"):
                self.add(k, t[a].s, "%s *= -1; -> %s = -%s;" % (x, x, x), [(t[i].s, t[b - 1].e, "= -%s" % x)])

    # ---- demorgan [45]: !( a && b ) <-> !a || !b ---------------------------------------------------------------
    def demorgans(self):
        fn = self.fn
        t = fn.t
        k = "demorgan"
        for a, b in self._exprs():
            ops = top_ops(t, a, b)
            asg = next((o[0] for o in ops if o[1] in _ASSIGN), None)
            if asg is not None:
                a = asg + 1
                ops = top_ops(t, a, b)
            if t[a].text == "!" and t[a + 1].text == "(" and match_close(t, a + 1, b) == b - 1:
                iops = top_ops(t, a + 2, b - 1)
                lo = min((o[2] for o in iops), default=15)
                if lo in (3, 4):
                    jop = "&&" if lo == 3 else "||"
                    cut = [o[0] for o in iops if o[2] == lo]
                    parts = list(zip([a + 2] + [c + 1 for c in cut], cut + [b - 1]))
                    for tag, negs in spell(fn, parts):
                        self.add(k, t[a].s, "!( a %s b ) -> !a %s !b%s" % ("||" if lo == 3 else "&&", jop, " [%s]" % tag if tag else ""),
                                 [(t[a].s, t[b - 1].e, conj(fn, negs, jop))])
                continue
            lo = min((o[2] for o in ops), default=15)
            if lo in (3, 4) and not any(o[2] < lo for o in ops):
                jop = "&&" if lo == 3 else "||"
                cut = [o[0] for o in ops if o[2] == lo]
                parts = list(zip([a] + [c + 1 for c in cut], cut + [b]))
                for tag, negs in spell(fn, parts):
                    self.add(k, t[a].s, "a %s b -> !( !a %s !b )%s" % (t[cut[0]].text, jop, " [%s]" % tag if tag else ""),
                             [(t[a].s, t[b - 1].e, "!" + fn.P(conj(fn, negs, jop)))])

    # ---- condzero [46]: if( p ) <-> if( p != NULL ), if( !n ) <-> if( n == 0 ) ------------------------------------
    def condzeros(self):
        fn = self.fn
        t = fn.t
        k = "condzero"
        null = re.search(r"[!=]=\s*NULL\b", fn.text[fn.lo:fn.hi]) is not None
        conds = [n.cond for n in fn.nodes if n.kind in ("if", "while", "do")]
        for a, b in self._exprs():
            tr = self._ternary(a, b)
            if tr:
                conds.append(tr[0])
        for a, b in conds:
            a, b = self._unparen(a, b)
            ops = top_ops(t, a, b)
            lo = min((o[2] for o in ops), default=15)
            parts = [(a, b)]
            if lo in (3, 4):
                cut = [o[0] for o in ops if o[2] == lo]
                parts = list(zip([a] + [c + 1 for c in cut], cut + [b]))
            for x, y in parts:
                x, y = self._unparen(x, y)
                neg = t[x].text == "!"
                c0 = x + 1 if neg else x
                if c0 < y and fn.chain_end(c0, y) == y and t[c0].kind == "id":
                    ty = fn.type_of(c0, y) if fn.types is not None else fn.type_of_name(t[c0].text, c0)
                    if ty is None or ty == "bool" or (not ty.endswith("*") and _numclass(ty) != "int"):
                        self.refuse(k, "a tested name whose type is not known to be a pointer or integer")
                        continue
                    zero = "NULL" if ty.endswith("*") and null else "0"
                    new = "%s %s %s" % (fn.tx(c0, y), "==" if neg else "!=", zero)
                    self.add(k, t[x].s, "%s -> %s" % (fn.tx(x, y), new), [(t[x].s, t[y - 1].e, new)])
                    continue
                o = top_ops(t, x, y)
                if len(o) == 1 and o[0][1] in ("==", "!=") and o[0][0] + 2 == y and t[y - 1].text in ("0", "NULL") and \
                        fn.chain_end(x, o[0][0]) == o[0][0]:
                    ty = fn.type_of(x, o[0][0]) if fn.types is not None else None
                    if ty == "bool":
                        continue
                    v = fn.tx(x, o[0][0])
                    new = v if o[0][1] == "!=" else "!" + v
                    self.add(k, t[x].s, "%s -> %s" % (fn.tx(x, y), new), [(t[x].s, t[y - 1].e, new)])

    # ---- structref [47]: ( *p ).x and p[ 0 ].x <-> p->x ------------------------------------------------------
    def structrefs(self):
        fn = self.fn
        t = fn.t
        k = "structref"
        for i in range(fn.body.t0, fn.body.t1 - 4):
            if t[i].text == "(" and t[i + 1].text == "*" and t[i + 2].kind == "id" and t[i + 3].text == ")" and t[i + 4].text == "." \
                    and not (t[i - 1].kind == "id" and t[i - 1].text not in _NOT_TYPE):
                self.add(k, t[i].s, "( *%s ). -> %s->" % (t[i + 2].text, t[i + 2].text), [(t[i].s, t[i + 4].e, t[i + 2].text + "->")])
            if t[i].kind == "id" and t[i + 1].text == "[" and t[i + 2].text == "0" and t[i + 3].text == "]" and t[i + 4].text == "." \
                    and t[i - 1].text not in (".", "->"):
                ty = fn.type_of_name(t[i].text, i)
                if ty and ty.endswith(("*", "[]")):
                    self.add(k, t[i].s, "%s[ 0 ]. -> %s->" % (t[i].text, t[i].text), [(t[i].s, t[i + 4].e, t[i].text + "->")])
        loc = self._locals()
        by = {}
        for i in range(fn.body.t0, fn.body.t1 - 1):
            if t[i].kind == "id" and t[i + 1].text == "->" and t[i].text in loc and t[i - 1].text not in (".", "->", "::"):
                by.setdefault(t[i].text, []).append(i)
        for p, occ in by.items():
            ty = fn.type_of_name(p, occ[0])
            if not ty or not ty.endswith("*"):
                continue
            for form in ("( *%s )." if fn.sp == " " else "(*%s).", "%s[ 0 ]." if fn.sp == " " else "%s[0]."):
                self.add(k, t[occ[0]].s, "%s-> -> %s at its %d uses" % (p, form % p, len(occ)),
                         [(t[i].s, t[i + 1].e, form % p) for i in occ])

    # ---- locators [52-54]: never source, asked for by name ------------------------------------------------------
    def emptyblocks(self):
        """`{ S }` and `do { S } while( 0 );` around one statement: a hit says a scope or a statement macro is missing."""
        fn = self.fn
        k = "emptyblock"
        for blk in fn.blocks():
            if blk.parent is not None and blk.parent.kind == "switch":
                continue
            for n in blk.kids:
                if n.kind != "simple" or n.decl:
                    continue
                reg = fn.region(n)
                if reg is None:
                    continue
                ind = fn.indent(n)
                inner = fn.place(([fn.text[reg[0]:reg[1]]], len(ind)), self._inner(ind))
                self.add(k, fn.S(n), "[locator] { S } around L%d" % fn.line(reg[0]), [(reg[0], reg[1], self._block(ind, inner))])
                self.add(k, fn.S(n), "[locator] do { S } while( 0 ); around L%d" % fn.line(reg[0]),
                         [(reg[0], reg[1], "%sdo\n%s\n%s%s;" % (ind, self._block(ind, inner), ind, fn.kw("while", "0")))])

    def addrderefs(self):
        """`*&x` at a local's first read: the `(void) &x;` probe's twin."""
        fn = self.fn
        t = fn.t
        k = "addrderef"
        for x in sorted(self._locals()):
            ty = fn.type_of_name(x, fn.body.t1 - 1)
            if ty is None or _numclass(ty) is None:
                continue
            for u in fn.mentions(x):
                if t[u + 1].text in _ASSIGN or t[u + 1].text in ("++", "--") or t[u - 1].text in ("&", "++", "--", "*") or \
                        u in getattr(self, "_dnames", set()) or (t[u - 1].kind == "id" and t[u - 1].text not in _NOT_TYPE) or \
                        t[u - 1].text in ("*", "&") or t[u + 1].text in ("(", "["):
                    continue
                self.add(k, t[u].s, "[locator] *&%s at L%d" % (x, fn.line(t[u].s)), [(t[u].s, t[u].e, fn.P("*&" + x))])
                break

    # ---- parens [57]: redundant parentheses around a member operand (expected inert on Borland) ---------------
    def parenses(self):
        fn = self.fn
        t = fn.t
        k = "parens"
        for a, b in self._exprs():
            nodes = []
            self._binnodes(a, b, nodes)
            for i, L, R, lv in nodes:
                if t[i].text not in ("+", "-", "*", "/"):
                    continue
                for x, y in (L, R):
                    if y - x >= 3 and fn.chain_end(x, y) == y and t[x].kind == "id":
                        self.add(k, t[x].s, "( %s ) in parentheses" % fn.tx(x, y)[:40], [(t[x].s, t[y - 1].e, fn.P(fn.tx(x, y)))])

    # ---- tailjoin [28]: equal last statements of both arms after the if/else; and the reverse ---------------
    def tailjoins(self):
        fn = self.fn
        t = fn.t
        k = "tailjoin"
        for n in fn.nodes:
            if n.kind != "if" or n.els is None or n.els.kind == "if" or n.parent is None or n.parent.kind != "block":
                continue
            A, B = self._arm(n.then), self._arm(n.els)
            m = 0
            while m < min(len(A), len(B)) and fn.ntx(A[-1 - m]) == fn.ntx(B[-1 - m]):
                m += 1
            if m == 0:
                continue
            X = A[len(A) - m:]
            if any(self._neff(x).jump or self._neff(x).label or x.decl or x.kind == "label" for x in X):
                self.refuse(k, "the shared tail jumps or declares")
                continue
            mine = {t[d[0]].text for x in A[:len(A) - m] + B[:len(B) - m] if x.decl for d in x.decl.decls}
            if any(fn.mentions(v, X[0].t0, X[-1].t1) for v in mine):
                self.refuse(k, "the shared tail reads a local of an arm")
                continue
            kids = n.parent.kids
            j = kids.index(n)
            if j + 1 < len(kids) and kids[j + 1].kind == "label":
                self.refuse(k, "a label follows the if/else")
                continue
            A2, B2 = A[:len(A) - m], B[:len(B) - m]
            reg = fn.region(n)
            ind = fn.indent(n) if reg else ""
            xt = self._lines_of(X, ind) if reg else None
            if reg is None or xt is None:
                self.refuse(k, "the if/else is not on lines of its own")
                continue
            if not A2 and not B2:
                self.refuse(k, "both arms would be empty")
                continue
            def arm(nodes, braced):
                if braced or len(nodes) > 1 or nodes[0].kind in ("if", "for", "while", "do"):
                    inner = self._lines_of(nodes, self._inner(ind))
                    return None if inner is None else self._block(ind, inner)
                return self._lines_of(nodes, ind + " " * fn.unit)
            pa = arm(A2, n.then.kind == "block") if A2 else ""
            pb = arm(B2, n.els.kind == "block") if B2 else ""
            if pa is None or pb is None:
                self.refuse(k, "an arm is not on lines of its own")
                continue
            if A2 and B2:
                head = "%s%s\n%s\n%selse\n%s" % (ind, fn.kw("if", fn.tx(*n.cond)), pa, ind, pb)
            elif A2:
                head = "%s%s\n%s" % (ind, fn.kw("if", fn.tx(*n.cond)), pa)
            else:
                tag, (neg,) = spell(fn, [n.cond])[0]
                head = "%s%s\n%s" % (ind, fn.kw("if", neg[0]), pb)
            self.add(k, fn.S(n), "if( c ) { A; X; } else { B; X; } -> if( c ) A else B X (%d)" % m, [(reg[0], reg[1], head + "\n" + xt)])
        # the reverse: the statements after an if/else into both arms
        for blk in fn.blocks():
            kids = blk.kids
            for i, n in enumerate(kids):
                if n.kind != "if" or n.els is None or n.els.kind == "if":
                    continue
                if any(self._arm(a)[-1].kind in ("return", "break", "continue", "goto") for a in (n.then, n.els)):
                    continue
                reg = fn.region(n)
                if reg is None:
                    continue
                ind = fn.indent(n)
                a1, a2 = self._stmt_body(n.then, ind), self._stmt_body(n.els, ind)
                if a1 is None or a2 is None:
                    continue
                for m in range(1, min(3, len(kids) - i - 1) + 1):
                    X = kids[i + 1:i + 1 + m]
                    if any(x.decl or x.kind != "simple" or self._neff(x).label or self._neff(x).jump for x in X):
                        self.refuse(k, "the reverse: a statement after the if/else declares, jumps or is compound")
                        break
                    xt = self._lines_of(X, self._inner(ind))
                    if xt is None:
                        break
                    r = fn.region(n, X[-1])
                    text = "%s%s\n%s\n%selse\n%s" % (ind, fn.kw("if", fn.tx(*n.cond)), self._block(ind, a1 + "\n" + xt), ind,
                                                    self._block(ind, a2 + "\n" + xt))
                    self.add(k, fn.S(n), "if( c ) A else B X -> if( c ) { A X } else { B X } (%d)" % m, [(r[0], r[1], text)])

    # ---- switchchain: a small switch against an if chain on one value -------------------------------
    def _binds(self, nodes, word):
        """A `break` (word "break") or `continue` among nodes that binds outside them: a break not inside a
        loop or switch of theirs, a continue not inside a loop of theirs."""
        for top in nodes:
            stack = [(top, False, False)]
            while stack:
                n, in_loop, in_switch = stack.pop()
                if n.kind == word and not (in_loop or (word == "break" and in_switch)):
                    return True
                lp = in_loop or n.kind in ("for", "while", "do")
                sw = in_switch or n.kind == "switch"
                for k in n.kids + [x for x in (n.then, n.els, n.body) if x is not None]:
                    stack.append((k, lp, sw))
        return False

    def _arms(self, sw):
        """A switch's body as arms [(label nodes, statement nodes)], or None when a statement precedes the
        first label."""
        arms = []
        for n in sw.body.kids:
            if n.kind == "label":
                if arms and not arms[-1][1]:
                    arms[-1][0].append(n)
                else:
                    arms.append(([n], []))
            elif not arms:
                return None
            else:
                arms[-1][1].append(n)
        return arms

    def _case_value(self, lab):
        """`case K:` -> K's token range; `default:` -> None."""
        t = self.fn.t
        if t[lab.t0].text != "case":
            return None
        return lab.t0 + 1, lab.t1 - 1

    def _int_const(self, a, b):
        """t[a:b] reads as an integer constant a case label takes: a number, a character, an upper-case
        name (a macro or enumerator), `A::B`, or one of those negated."""
        t = self.fn.t
        if a < b and t[a].text == "-":
            a += 1
        if b - a == 1:
            x = t[a]
            return x.kind == "chr" or (x.kind == "num" and not re.search(r"[.eE]|[fF]$", x.text) or
                                      x.kind == "id" and (bool(_MACRO.match(x.text)) or bool(re.match(r"^[A-Z][a-z]*_|^k[A-Z]|^ID", x.text))))
        if b - a == 3 and t[a].kind == "id" and t[a + 1].text == "::" and t[a + 2].kind == "id":
            return True
        return False

    def _switch_lines(self, ind, value, arms):
        """`switch( v ) { case K: .. break; default: .. }` as text: arms [(label texts, body text or None,
        whether the body ends in a jump)]."""
        fn = self.fn
        inner = self._inner(ind)
        stmt = inner + " " * fn.unit
        lines = []
        for labels, body, jumps in arms:
            for lab in labels:
                lines.append("%s%s" % (inner, lab))
            if body:
                lines.append(fn.place((body.split("\n"), len(inner)), stmt))
            if not jumps:
                lines.append("%sbreak;" % stmt)
        return "%s%s\n%s" % (ind, fn.kw("switch", value), self._block(ind, "\n".join(lines)))

    def switchchains(self):
        fn = self.fn
        t = fn.t
        k = "switchchain"
        jumps = ("break", "return", "continue", "goto")
        for sw in fn.nodes:
            if sw.kind != "switch" or sw.body.kind != "block":
                continue
            arms = self._arms(sw)
            reg = fn.region(sw)
            if not arms or reg is None or not fn.indent_ok(sw.body):
                continue
            ncase = sum(1 for labs, _ in arms for lab in labs if t[lab.t0].text == "case")
            has_def = any(t[lab.t0].text == "default" for labs, _ in arms for lab in labs)
            # an empty arm: `case K: break;` removed (no default, or an empty default: the value goes nowhere
            # either way), `default: break;` added where there is none and removed where it is empty
            empty_def = all(not st or (len(st) == 1 and st[0].kind == "break")
                            for labs, st in arms if any(t[lab.t0].text == "default" for lab in labs))
            for labs, st in arms:
                if len(st) == 1 and st[0].kind == "break" and len(arms) > 1:
                    r = fn.region(labs[0], st[0])
                    if r is None:
                        self.refuse(k, "an empty arm not on lines of its own")
                        continue
                    if any(t[lab.t0].text == "default" for lab in labs):
                        self.add(k, fn.S(labs[0]), "default: break; -> (none)", [(r[0] - 1, r[1], "")])
                    elif not has_def or empty_def:
                        self.add(k, fn.S(labs[0]), "case K: break; -> (none)", [(r[0] - 1, r[1], "")])
                    else:
                        self.refuse(k, "an empty case arm beside a default that does something")
            last = arms[-1][1]
            if not has_def and last and fn.region(last[-1]):
                r = fn.region(last[-1])
                ind = fn.indent(arms[-1][0][0])
                tail = "" if last[-1].kind in jumps else "\n%s%sbreak;" % (ind, " " * fn.unit)
                self.add(k, fn.S(sw), "switch without default -> with `default: break;`",
                         [(r[1], r[1], "%s\n%sdefault:\n%s%sbreak;" % (tail, ind, ind, " " * fn.unit))])
            # the switch as an if chain
            if ncase > 4 or ncase == 0:
                continue
            a, b = sw.cond
            if not pure(t, a, b):
                self.refuse(k, "the switched value has a side effect (an if chain evaluates it once per test)")
                continue
            ind = fn.indent(sw)
            value = fn.tx(a, b)
            vt = value if level(t, a, b) >= 9 else fn.P(value)
            out, els, ok = [], None, True
            for j, (labs, st) in enumerate(arms):
                body = [s for s in st]
                ends = bool(body) and body[-1].kind in jumps
                if body and body[-1].kind == "break":
                    body = body[:-1]
                elif j < len(arms) - 1 and not ends:
                    self.refuse(k, "an arm falls through into the next")
                    ok = False
                    break
                if self._binds(body, "break"):
                    self.refuse(k, "a break inside an arm leaves the switch (no if form)")
                    ok = False
                    break
                text = self._lines_of(body, self._inner(ind)) if body else ""
                if text is None:
                    self.refuse(k, "an arm not on lines of its own")
                    ok = False
                    break
                if any(t[lab.t0].text == "default" for lab in labs):
                    els = text
                    continue
                if not body:
                    if has_def:
                        self.refuse(k, "an empty case arm beside a default (its if would be empty)")
                        ok = False
                        break
                    continue
                conds = []
                for lab in labs:
                    ca, cb = self._case_value(lab)
                    kv = fn.tx(ca, cb)
                    conds.append("%s == %s" % (vt, kv if level(t, ca, cb) >= 9 else fn.P(kv)))
                out.append((" || ".join(conds), text))
            if not ok or not out:
                continue
            parts = []
            for j, (c, text) in enumerate(out):
                head = fn.kw("if", c)
                parts.append("%s%s%s\n%s" % (ind, "else " if j else "", head, self._block(ind, text)))
            if els:
                parts.append("%selse\n%s" % (ind, self._block(ind, els)))
            self.add(k, fn.S(sw), "switch( n ) { case .. } -> if( n == K || .. ) .. else ..", [(reg[0], reg[1], "\n".join(parts))])
        # an if chain on one value as a switch
        done = set()
        for n in fn.nodes:
            if n.kind != "if" or id(n) in done or (n.parent is not None and n.parent.kind == "if" and n.parent.els is n):
                continue
            chain = []
            m = n
            while m is not None and m.kind == "if":
                done.add(id(m))
                chain.append(m)
                m = m.els
            els = m
            value, arms, ok = None, [], True
            seen_k = set()
            for c in chain:
                a, b = c.cond
                ops = top_ops(t, a, b)
                lv = min((o[2] for o in ops), default=15)
                pieces = []
                if lv == 3:
                    cuts = [a] + [o[0] + 1 for o in ops if o[2] == 3]
                    ends = [o[0] for o in ops if o[2] == 3] + [b]
                    pieces = list(zip(cuts, ends))
                elif lv == 8:
                    pieces = [(a, b)]
                else:
                    ok = False
                    break
                labels = []
                for pa, pb in pieces:
                    while t[pa].text == "(" and match_close(t, pa, pb) == pb - 1:
                        pa, pb = pa + 1, pb - 1
                    po = [o for o in top_ops(t, pa, pb) if o[2] == 8]
                    if len(po) != 1 or po[0][1] != "==" or min(o[2] for o in top_ops(t, pa, pb)) != 8:
                        ok = False
                        break
                    i = po[0][0]
                    v = fn.tx(pa, i)
                    if value is None:
                        value = (pa, i)
                    if v != fn.tx(*value) or not self._int_const(i + 1, pb):
                        ok = False
                        break
                    kv = fn.tx(i + 1, pb)
                    if kv in seen_k:
                        ok = False
                        break
                    seen_k.add(kv)
                    labels.append("case %s:" % kv)
                if not ok:
                    break
                arms.append((labels, c.then))
            if not ok or value is None:
                continue
            nlab = sum(len(x[0]) for x in arms)
            if nlab > 4 or (nlab < 2 and els is None):
                continue
            va, vb = value
            if not pure(t, va, vb):
                self.refuse(k, "the tested value has a side effect")
                continue
            vty = fn.type_of(va, vb) if fn.types is not None else None
            if _numclass(vty) != "int":
                self.refuse(k, "the tested value is not known to be an integer")
                continue
            bodies = [x[1] for x in arms] + ([els] if els is not None else [])
            if self._binds(bodies, "break"):
                self.refuse(k, "a break in a branch binds to a loop outside (it would bind to the switch)")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "the if chain is not on lines of its own")
                continue
            ind = fn.indent(n)
            inner = self._inner(ind)
            sarms = []
            for labels, body in arms + ([(["default:"], els)] if els is not None else []):
                if body.kind == "empty":
                    sarms.append((labels, "", False))
                    continue
                bl = fn.body_lines(body)
                if bl is None:
                    ok = False
                    break
                lines, base = bl
                while lines and not lines[0].strip():
                    lines = lines[1:]
                while lines and not lines[-1].strip():
                    lines = lines[:-1]
                text = fn.place((lines, base), inner)
                stmts = body.kids if body.kind == "block" else [body]
                if any(s.decl for s in stmts) and body.kind == "block":
                    # a declaration in an arm: the arm keeps its braces (a later label may not bypass it)
                    text = self._block(inner, fn.place((lines, base), inner + " " * fn.bodyoff))
                ends = bool(stmts) and stmts[-1].kind in ("return", "continue", "goto")
                sarms.append((labels, text, ends))
            if not ok:
                self.refuse(k, "a branch not on lines of its own")
                continue
            self.add(k, fn.S(n), "if( n == K || .. ) .. else .. -> switch( n ) { case .. }",
                     [(reg[0], reg[1], self._switch_lines(ind, fn.tx(va, vb), sarms))])

    # ---- forscope: `for( T i = e; ..)` against `T i; for( i = e; ..)` --------------------------------------
    # A block that declares a local (a for-init declaration included) is a scope: bcc32's IR builder makes a scope
    # node at its start and end (0x40847c / 0x4084cc, opcode 0xa6), each a label in the code, and the Pentium
    # scheduler never moves an instruction across a label (0x425fa8).  So the two forms compile to the same
    # instructions, but in the first `i = 0` cannot be scheduled above the statement before the loop
    # (WaitRoomDelegate::load: `xor ebx,ebx` before a home store; reference/BCC32-ALLOCATOR.md, "Scope labels").
    _FRESH = ("j", "k", "n", "m", "c", "ii", "jj")

    def forscopes(self):
        fn = self.fn
        t = fn.t
        k = "forscope"
        declared = fn.declared()
        used = {x.text for x in t if x.kind == "id"}
        for n in fn.nodes:
            if n.kind != "for" or n.parent is None or n.parent.kind != "block":
                continue
            fi = fn.for_init(n)
            if not fi:
                continue
            if any(d[2] is None or d[3] or d[4] for d in fi.decls):
                continue
            # the split is `T x;` then `x = e;`: only for a scalar, a pointer (an iterator that is one: Vector's, SimSet's)
            # or an engine value class; a class with constructors would be default-built and assigned
            base = norm(fn.tx(fi.a, fi.b))
            if not all("*" in d[1] or self._ptr_like(base) or VALUE_CLASS.match(base) for d in fi.decls):
                self.refuse(k, "a class type in the for header (its construction cannot be split): %s" % base)
                continue
            if len(fi.decls) > 1:
                self._forscope_multi(n, fi, declared, used)
                continue
            name_i, ptr, init, ctor, arr = fi.decls[0]
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "the loop does not start a line of its own")
                continue
            x = t[name_i].text
            new = x
            # the name is declared again in the function, or mentioned after the loop (a member or global of that
            # name would be shadowed): the hoisted counter takes a fresh name
            if declared[x] > 1 or fn.mentions(x, n.t1, fn.body.t1):
                new = next((c for c in self._FRESH if c not in used), None)
                if new is None:
                    self.refuse(k, "no fresh name for the hoisted counter")
                    continue
            if any(m.decl and any(t[d[0]].text == x for d in m.decl.decls) for m in fn.nodes if n.t0 < m.t0 < n.t1):
                self.refuse(k, "the loop body declares the counter's name again")
                continue
            head = fn.tx(fi.a, name_i).rstrip()
            sep = "" if head.endswith(("*", "&")) else " "
            ind = fn.indent(n)
            edits = [(reg[0], reg[0], "%s%s%s%s;\n" % (ind, head, sep, new)), (t[fi.a].s, t[name_i].e, new)]
            if new != x:
                edits += [(t[i].s, t[i].e, new) for i in fn.mentions(x, n.t0, n.t1) if i != name_i]
            self.add(k, fn.S(n), "for( %s %s = .. ) -> %s %s; for( %s = .. ): no scope of its own"
                     % (head, x, head, new, new), sorted(edits))
        # the reverse: `T x; for( x = e; ..)` with x declared just before the loop and used only in it
        for blk in fn.blocks():
            kids = blk.kids
            for j in range(1, len(kids)):
                D, n = kids[j - 1], kids[j]
                if n.kind != "for" or not D.decl or len(D.decl.decls) != 1:
                    continue
                name_i, ptr, init, ctor, arr = D.decl.decls[0]
                if init is not None or ctor or arr:
                    continue
                x = t[name_i].text
                a, b = n.cond
                if not (b - a >= 3 and t[a].text == x and t[a + 1].text == "="):
                    continue
                if declared[x] != 1 or any(not n.t0 <= i < n.t1 for i in fn.mentions(x) if i != name_i):
                    self.refuse(k, "the reverse: the counter is used outside the loop or declared again")
                    continue
                rd = fn.region(D)
                if rd is None:
                    continue
                head = fn.tx(D.decl.a, name_i).rstrip()
                sep = "" if head.endswith(("*", "&")) else " "
                self.add(k, fn.S(D), "%s %s; for( %s = .. ) -> for( %s %s = .. ): a scope of its own" % (head, x, x, head, x),
                         [(rd[0], rd[1] + 1, ""), (t[a].s, t[a].s, head + sep)])

    def _forscope_multi(self, n, fi, declared, used):
        """`for( T *p = a, *q = b; ..)` -> `T *p, *q; for( p = a, q = b; ..)` (the comma expression evaluates the
        initialisers in the declarators' order); a name declared again or used after the loop is renamed (name2)."""
        fn = self.fn
        t = fn.t
        k = "forscope"
        reg = fn.region(n)
        if reg is None:
            self.refuse(k, "the loop does not start a line of its own")
            return
        semi = next(i for i in range(*n.cond) if t[i].text == ";")
        taken = set(used)
        ren = {}
        for d in fi.decls:
            x = t[d[0]].text
            if any(m.decl and any(t[e[0]].text == x for e in m.decl.decls) for m in fn.nodes if n.t0 < m.t0 < n.t1):
                self.refuse(k, "the loop body declares the counter's name again")
                return
            if declared[x] > 1 or fn.mentions(x, n.t1, fn.body.t1):
                new = self._scope_name(x, taken)
                if new is None:
                    self.refuse(k, "no fresh name for the hoisted counter")
                    return
                taken.add(new)
                ren[x] = new
        nm = lambda x: ren.get(x, x)
        sub = lambda a, b: self._tx_names(a, b, ren) if ren else fn.tx(a, b)
        base = fn.tx(fi.a, fi.b)
        decl = "%s%s %s;\n" % (fn.indent(n), base, ", ".join("%s%s" % (d[1].replace(" ", ""), nm(t[d[0]].text)) for d in fi.decls))
        init = ", ".join("%s = %s" % (nm(t[d[0]].text), sub(*d[2])) for d in fi.decls)
        edits = [(reg[0], reg[0], decl), (t[fi.a].s, t[semi - 1].e, init)]
        for x, new in ren.items():
            edits += [(t[i].s, t[i].e, new) for i in fn.mentions(x, semi, n.t1)]
        names = ", ".join(t[d[0]].text for d in fi.decls)
        self.add(k, fn.S(n), "for( %s = .., .. ) -> declared before the loop%s: no scope of its own"
                 % (names, " (renamed %s: the tool's names)" % ", ".join("%s -> %s" % xy for xy in ren.items()) if ren else ""),
                 sorted(edits))

    def _tx_names(self, a, b, ren):
        """fn.tx(a, b) with the plain mentions of the names in `ren` replaced."""
        fn = self.fn
        t = fn.t
        out = []
        for i in range(a, b):
            if i > a and t[i].s > t[i - 1].e:
                out.append(" ")
            x = t[i].text
            if t[i].kind == "id" and x in ren and not (i > 0 and t[i - 1].text in (".", "->", "::")):
                x = ren[x]
            out.append(x)
        return "".join(out)

    @staticmethod
    def _scope_name(x, taken):
        """`x2`, `x3`, .. the first not in taken (the tool's name: a person picks the final one)."""
        for j in range(2, 10):
            c = "%s%d" % (x, j)
            if c not in taken:
                return c
        return None

    def _ptr_like(self, ty, depth=0):
        """A type that splits as a scalar does: a scalar, a pointer, or a typedef of one, an `X::iterator` included
        (Vector<T>'s is `T*`; SimSet's is SimObjectList's, a VectorPtr's).  A nested class (`MHashMap::iterator`,
        `ITRBitVector::iterator`) or a type the headers do not show is not."""
        ty = norm(ty)
        if ty.endswith("*"):
            return True
        words = re.findall(r"[A-Za-z_]\w*", ty)
        if words and all(w in SCALARS or w in _BUILTIN_WORDS for w in words):
            return True
        types = self.fn.types
        if types is None or depth > 6:
            return False
        if "::" in ty:
            outer, inner = ty.rsplit("::", 1)
            ob = re.sub(r"<.*", "", outer)
            hit = types._class(ob) or (types._nested(ob) if "::" in ob else None)
            if hit is None:
                return False
            text, brace, tparam = hit[0], hit[1], hit[2]
            body = _strip_comments(text[brace:_brace_end(text, brace)])
            if re.search(r"\b(class|struct|union)\s+%s\b" % re.escape(inner), body):
                return False
            m = re.search(r"\btypedef\s+([^;{}()]+?)\s*\b%s\s*;" % re.escape(inner), body)
            if m:
                td = m.group(1)
                am = re.match(r"^\w+\s*<(.*)>$", outer)
                if tparam and am:
                    td = re.sub(r"\b%s\b" % re.escape(tparam), am.group(1), td)
                return self._ptr_like(td, depth + 1)
            return any(self._ptr_like("%s::%s" % (norm(b), inner), depth + 1) for b in hit[3])
        td = types.local[1].get(ty) or types.typedefs.get(ty)
        if td and norm(td) != ty:
            return self._ptr_like(td, depth + 1)
        return False

    # ---- unwrapblock, wrapblock, bodydecl: the labels of a declaring block (2026-12-02) ---------------------------
    # A block that declares a local is a scope: bcc32 makes a scope node at its start and end (0x40847c / 0x4084cc), each
    # a label in the code, and the scheduler moves nothing across a label (reference/BCC32-ALLOCATOR.md, "Scope labels").
    # The same instructions, another order around the block's edges: Herc::locoTestImage matched with the braces around
    # `CollisionSurface surface; if( .. ) ..` removed, GuiEncyEntry::drawControlBorderBox with its two `{ Point2I from( .. );
    # Point2I to( .. ); sfc->drawLine2d( .. ); }` blocks unwrapped (the second pair renamed).
    _PLAIN_WORDS = {"HANDLE", "HWND", "HDC", "LPARAM", "WPARAM", "COLORREF", "LONG", "ULONG", "USHORT", "UCHAR", "FLOAT",
                    "INT", "SHORT", "CHAR", "LPSTR", "LPCSTR", "GUID", "RECT", "POINT"}

    def _dtor(self, ty, depth=0, member=False):
        """Whether a local of type `ty` has a destructor whose timing its scope decides: True, False, or None (the
        headers do not show the type).  A class has one when its body declares `~Name(`, or a base or a data member's
        type has one (a Vector, a String).  A member of a type the headers do not show (an enum, a Windows typedef) is
        taken as plain data."""
        ty = norm(ty)
        if "*" in ty or "&" in ty:
            return False
        ty = re.sub(r"(\[\])+$", "", ty)
        words = re.findall(r"[A-Za-z_]\w*", re.sub(r"<.*>", "", ty))
        if not words or all(w in SCALARS or w in _BUILTIN_WORDS or w in self._PLAIN_WORDS for w in words):
            return False
        base = re.sub(r"<.*", "", ty)
        if VALUE_CLASS.match(base.split("::")[-1]):
            return False
        types = self.fn.types
        if types is None or depth > 6:
            return False if member else None
        hit = types._class(base) if "::" not in base else (types._nested(base) or types._class(base.split("::")[-1]))
        if hit is None:
            td = types.local[1].get(base) or types.typedefs.get(base) or types.typedefs.get(base.split("::")[-1])
            if td and norm(td) != ty:
                return self._dtor(td, depth + 1, member)
            return False if member else None
        text, brace = hit[0], hit[1]
        if re.search(r"~\s*\w+\s*\(", _strip_comments(text[brace:_brace_end(text, brace)])):
            return True
        if any(self._dtor(b, depth + 1, True) for b in hit[3]):
            return True
        r = types.members(ty)
        if r:
            for fty in r[0].values():
                if self._dtor(fty, depth + 1, True):
                    return True
        return False

    def _decl_sites(self):
        """[(name, declarator token, end of its scope)] of every local declaration (statements and for-inits)."""
        fn = self.fn
        out = []
        for n in fn.nodes:
            if n.decl:
                end = n.parent.t1 if n.parent is not None else fn.body.t1
                out += [(fn.t[d[0]].text, d[0], end) for d in n.decl.decls]
            elif n.kind == "for":
                fi = fn.for_init(n)
                if fi:
                    out += [(fn.t[d[0]].text, d[0], n.t1) for d in fi.decls]
        return out

    def _bound(self, i, sites):
        """The declarator token the mention at token i refers to (the latest declaration of its name in scope there),
        or None (a parameter, a member, a global)."""
        x = self.fn.t[i].text
        best = None
        for name, d, end in sites:
            if name == x and d <= i < end and (best is None or d > best):
                best = d
        return best

    def _taken(self):
        """Every name the function mentions, its parameters and its class's members: what a fresh name must avoid."""
        fn = self.fn
        taken = {x.text for x in fn.t if x.kind == "id"} | set(fn.params)
        if fn.types is not None and fn.cls:
            r = fn.types.members(fn.cls)
            if r:
                taken |= set(r[0])
        return taken

    def _jump_into(self, a, b):
        """A goto, a label, or a case label of a switch outside t[a:b] among the statements in t[a:b] -> the reason."""
        fn = self.fn
        for m in fn.nodes:
            if not a <= m.t0 < b:
                continue
            if m.kind == "goto":
                return "a goto inside"
            if m.kind == "label":
                if fn.t[m.t0].text not in ("case", "default"):
                    return "a label inside"
                p = m.parent
                while p is not None and p.kind != "switch":
                    p = p.parent
                if p is None or p.t0 < a:
                    return "a case label of an enclosing switch inside"
        return None

    def _decl_types(self, nodes):
        """The declarations among nodes (direct ones only) -> None when every local's type has no destructor, else the
        reason (a destructor whose call the scope's end times, or a type the headers do not show)."""
        fn = self.fn
        for m in nodes:
            if not m.decl:
                continue
            base = fn.tx(m.decl.a, m.decl.b)
            for d in m.decl.decls:
                r = self._dtor(base + " " + d[1])
                if r is None:
                    return "%s: a type the headers do not show (its destructor cannot be ruled out)" % norm(base)
                if r:
                    return "%s %s has a destructor the block's end times" % (norm(base), fn.t[d[0]].text)
        return None

    def unwrapblocks(self):
        fn = self.fn
        t = fn.t
        k = "unwrapblock"
        sites = self._decl_sites()
        taken = self._taken()
        cands = []
        for B in fn.nodes:
            if B.kind != "block" or B.parent is None or B.parent.kind != "block" or not any(m.decl for m in B.kids):
                continue
            E = B.parent
            why = None
            if E.parent is not None and E.parent.kind == "switch":
                why = "the block sits directly in a switch (its declarations would cross the case labels)"
            why = why or self._jump_into(B.t0 + 1, B.t1) or self._decl_types(B.kids)
            if why is None and (not fn.indent_ok(B) or fn.region(B) is None):
                why = "the block's braces are not on lines of their own"
            if why:
                self.refuse(k, why)
                continue
            cands.append(B)
        for B in cands:
            got = self._unwrap_edits([B], sites, taken)
            if got:
                edits, ren = got
                self.add(k, fn.S(B), "the block at L%d unwrapped into the enclosing scope%s" % (fn.line(fn.S(B)), ren), edits)
        top = [B for B in cands if not any(C is not B and C.t0 < B.t0 < C.t1 for C in cands)]
        if len(top) > 1:
            got = self._unwrap_edits(top, sites, taken)
            if got:
                edits, ren = got
                self.add(k, fn.S(top[0]), "every declaring block unwrapped (%d: L%s)%s"
                         % (len(top), ", L".join(str(fn.line(fn.S(B))) for B in top), ren), edits)

    def _unwrap_edits(self, blocks, sites, taken):
        """The edits that unwrap `blocks` (in order, none inside another) -> (edits, the label's note on renames) or
        None.  A name of a block that is declared earlier in the enclosing scope (or by a block unwrapped before it), or
        that a later statement of the enclosing scope uses for something else, is renamed; a later declaration of the
        name in the enclosing scope is renamed instead where nothing else stands in the way (the LATER one)."""
        fn = self.fn
        t = fn.t
        taken = set(taken)
        ren = {}                                    # declarator token -> its new name
        into = {}                                   # enclosing block -> {name: declarator} unwrapped into it so far
        for B in blocks:
            E = B.parent
            own = {}
            for m in E.kids:
                if m is not B and m.decl:
                    for d in m.decl.decls:
                        own.setdefault(t[d[0]].text, []).append(d[0])
            done = into.setdefault(id(E), {})
            for m in B.kids:
                if not m.decl:
                    continue
                for d in m.decl.decls:
                    x, di = t[d[0]].text, d[0]
                    cap = any((lambda b: b is None or b < B.t0)(self._bound(i, sites)) for i in fn.mentions(x, B.t1, E.t1))
                    earlier = [e for e in own.get(x, []) if e < B.t0] + ([done[x]] if x in done else [])
                    if E is fn.body and x in fn.params:
                        earlier.append(-1)
                    later = [e for e in own.get(x, []) if e > B.t1 and e not in ren]
                    if cap or earlier:
                        new = self._scope_name(x, taken)
                        if new is None:
                            return None
                        taken.add(new)
                        ren[di] = new
                        done[new] = di
                        continue
                    for e in later:
                        new = self._scope_name(x, taken)
                        if new is None:
                            return None
                        taken.add(new)
                        ren[e] = new
                    done[x] = di
        # every mention bound to a renamed declarator
        retok = {}
        for di, new in ren.items():
            for i in fn.mentions(t[di].text):
                if self._bound(i, sites) == di:
                    retok[i] = new
        edits = []
        inside = set()
        for B in blocks:
            reg = fn.region(B)
            s = fn.lend(t[B.t0].s) + 1
            e = fn.lstart(t[B.t1 - 1].s)
            chunk, at = [], s
            for i in sorted(j for j in retok if B.t0 < j < B.t1):
                chunk.append(fn.text[at:t[i].s])
                chunk.append(retok[i])
                at = t[i].e
                inside.add(i)
            chunk.append(fn.text[at:e])
            body = "".join(chunk).rstrip("\n")
            if not B.kids:
                return None
            placed = fn.place((body.split("\n"), len(fn.indent(B.kids[0]))), fn.indent(B))
            edits.append((reg[0], reg[1], placed))
        edits += [(t[i].s, t[i].e, new) for i, new in retok.items() if i not in inside]
        note = ""
        if ren:
            note = " (renamed %s: the tool's names, pick a reader's)" % ", ".join(
                "%s at L%d -> %s" % (t[di].text, fn.line(t[di].s), new) for di, new in sorted(ren.items()))
        return sorted(edits), note

    def wrapblocks(self):
        """A run of declarations and the statements up to their last use -> a bare block of their own, where nothing
        after it uses the names (scopeblock moves a declaration into a block that exists; this makes one)."""
        fn = self.fn
        t = fn.t
        k = "wrapblock"
        for blk in fn.blocks():
            if blk.parent is not None and blk.parent.kind == "switch":
                continue
            kids = blk.kids
            for i, D in enumerate(kids):
                if not D.decl:
                    continue
                j = i
                while j + 1 < len(kids) and kids[j + 1].decl:
                    j += 1
                names = {t[d[0]].text for m in kids[i:j + 1] for d in m.decl.decls}
                end = j
                while True:
                    last = max([m for m in range(end + 1, len(kids))
                                if any(fn.mentions(x, kids[m].t0, kids[m].t1) for x in names)], default=end)
                    if last == end:
                        break
                    end = last
                    names |= {t[d[0]].text for m in kids[i:end + 1] if m.decl for d in m.decl.decls}
                if i == 0 and end == len(kids) - 1:
                    continue                                     # the whole block: a scope already
                if any(fn.mentions(x, kids[end].t1, blk.t1) for x in names):
                    continue
                why = self._jump_into(kids[i].t0, kids[end].t1) or self._decl_types(kids[i:end + 1])
                if why:
                    self.refuse(k, why)
                    continue
                ind = fn.indent(kids[i])
                inner = self._lines_of(kids[i:end + 1], self._inner(ind))
                r = fn.region(kids[i], kids[end])
                if inner is None or r is None:
                    self.refuse(k, "the statements are not on lines of their own")
                    continue
                self.add(k, fn.S(D), "L%d..L%d (%s) in a bare block of their own" % (
                    fn.line(fn.S(D)), fn.line(fn.E(kids[end])), ", ".join(sorted(names))), [(r[0], r[1], self._block(ind, inner))])

    def _body_blocks(self):
        """The braced bodies of if/else, for, while, do, and a switch arm's own braces (`case K: { .. }`)."""
        out = []
        for B in self.fn.nodes:
            if B.kind != "block" or B.parent is None:
                continue
            p = B.parent
            if (p.kind in ("if", "for", "while", "do") and B in (p.then, p.els, p.body)) or \
                    (p.kind == "block" and p.parent is not None and p.parent.kind == "switch"):
                out.append(B)
        return out

    def _scalar_decl(self, m):
        """A declaration statement whose every declarator is a scalar or a pointer, not static or extern, no array,
        reference or constructor call."""
        fn = self.fn
        t = fn.t
        if any(t[i].text in ("static", "extern") for i in range(m.decl.a, m.decl.b)):
            return False
        base = norm(fn.tx(m.decl.a, m.decl.b))
        return all(not d[3] and not d[4] and "&" not in d[1] and ("*" in d[1] or self._ptr_like(base)) for d in m.decl.decls)

    def bodydecls(self):
        """A body that declares (an if/else arm, a loop body, a case arm's braces) -> every declaration it has moved to
        the top of the function, uninitialised, its initialiser left in place as an assignment: the body then has no
        scope of its own.  One variant per body, one for every body of the function."""
        fn = self.fn
        t = fn.t
        k = "bodydecl"
        sites = self._decl_sites()
        bodies = []
        for B in self._body_blocks():
            ds = [m for m in B.kids if m.decl]
            if not ds:
                continue
            if not all(self._scalar_decl(m) for m in ds):
                self.refuse(k, "a declaration in the body that is no scalar or pointer (a class cannot be split)")
                continue
            if any(fn.region(m) is None for m in ds):
                self.refuse(k, "a declaration not on a line of its own")
                continue
            bodies.append((B, ds))
        self.declare_in_body(k)
        if not bodies:
            return
        place = self._top_place()
        if place is None:
            first = fn.body.kids[0] if fn.body.kids else None
            r = fn.region(first) if first is not None else None
            if r is None:
                self.refuse(k, "no line at the function's top to declare before")
                return
            place = (r[0], fn.indent(first))
        sels = [([b], False, False) for b in bodies] + ([(bodies, False, False)] if len(bodies) > 1 else [])
        # the same with a name two bodies declare (of one type) declared once for both, and with each body's adjacent
        # independent assignments in the other order: GuiFancyList::columnAtPoint (f573dd8d) matched by both at once,
        # `Int32 toLeft, toRight;` at the top for its two loops and the pair's assignments swapped; neither half alone
        # changes the object, so a climb from bodydecl's first step never got there (2026-12-02)
        if len(bodies) > 1:
            sels.append((bodies, True, False))
        sels += [([b], False, True) for b in bodies] + ([(bodies, True, True)] if len(bodies) > 1 else [])
        seen = set()
        for sel, share, swap in sels:
            got = self._bodydecl_edits(sel, sites, place, share, swap)
            if got is None:
                continue
            edits, note = got
            if swap and " (swapped" not in note:
                continue                                         # nothing to swap: the plain variant already has it
            key = tuple(edits)
            if key in seen:
                continue
            seen.add(key)
            if len(sel) == 1:
                B = sel[0][0]
                p = B.parent
                what = "the %s at L%d" % ("else arm" if p.kind == "if" and p.els is B else "if arm" if p.kind == "if"
                                          else "case arm" if p.kind == "block" else p.kind + " body", fn.line(fn.S(p)))
                self.add(k, fn.S(B), "%s: %s declared at the function's top, assigned in place%s"
                         % (what, ", ".join(t[d[0]].text for m in sel[0][1] for d in m.decl.decls), note), edits)
            else:
                self.add(k, fn.S(fn.body), "every body's declarations (%d bodies) at the function's top%s, assigned in "
                         "place%s" % (len(sel), ", one declaration per name and type" if share else "", note), edits)

    def _bodydecl_edits(self, sel, sites, place, share=False, swap=False):
        """bodydecl's edits for the bodies `sel`.  share: a name declared in several of them with one type is declared
        once at the top (the bodies' scopes are disjoint, each assigns it first: its initialiser).  swap: in each body,
        two adjacent declarations each with an initialiser, neither reading the other's name and not both calling,
        have their assignments in the other order."""
        fn = self.fn
        t = fn.t
        moved = {d[0] for _, ds in sel for m in ds for d in m.decl.decls}
        top_names = set()
        types = {}                                       # a name declared at the top -> its declared type (share)
        shared = set()                                   # declarators whose name an earlier body's declaration covers
        taken = self._taken()
        ren = {}
        for B, ds in sel:
            for m in ds:
                head = self._head(m, m.decl.decls[0][0]).rstrip()
                for d in m.decl.decls:
                    x = t[d[0]].text
                    ty = norm(head + " " + d[1])
                    other = any(name == x and di not in moved for name, di, _ in sites)
                    outside = any(not (B.t0 <= i < B.t1) and self._bound(i, sites) not in moved for i in fn.mentions(x))
                    if share and x in top_names and types.get(x) == ty and x not in fn.params and not other and \
                            d[2] is not None and not outside:
                        shared.add(d[0])
                        continue
                    if x in fn.params or x in top_names or other or outside:
                        new = self._scope_name(x, taken)
                        if new is None:
                            self.refuse("bodydecl", "no fresh name")
                            return None
                        taken.add(new)
                        ren[d[0]] = new
                        top_names.add(new)
                    else:
                        top_names.add(x)
                        types[x] = ty
        retok = {}
        for di, new in ren.items():
            for i in fn.mentions(t[di].text):
                if self._bound(i, sites) == di:
                    retok[i] = new
        name = lambda d: ren.get(d[0], t[d[0]].text)
        lines, edits, skip = [], [], set()
        swapped = []
        for B, ds in sel:
            texts = []                                   # per declaration statement: its region, its assignments
            for m in ds:
                head = self._head(m, m.decl.decls[0][0]).rstrip()
                base = head.rstrip("*& ").rstrip() if head.endswith(("*", "&")) else head
                own = [d for d in m.decl.decls if d[0] not in shared]
                if own:
                    lines.append("%s%s %s;\n" % (place[1], base, ", ".join(
                        "%s%s" % (d[1].replace(" ", "").replace("const", "const "), name(d)) for d in own)))
                reg = fn.region(m)
                asg = []
                for d in m.decl.decls:
                    if d[2] is not None:
                        rr = {t[i].text: retok[i] for i in retok if d[2][0] <= i < d[2][1]}
                        asg.append("%s = %s;" % (name(d), self._tx_names(d[2][0], d[2][1], rr) if rr else fn.tx(*d[2])))
                skip |= set(range(m.t0, m.t1))
                texts.append([m, reg, asg])
            if swap:
                kids = B.kids
                for j in range(len(texts) - 1):
                    (m1, _, a1), (m2, _, a2) = texts[j], texts[j + 1]
                    if not a1 or not a2 or len(m1.decl.decls) != 1 or len(m2.decl.decls) != 1:
                        continue
                    if kids.index(m2) != kids.index(m1) + 1 or m1 in swapped or m2 in swapped:
                        continue
                    d1, d2 = m1.decl.decls[0], m2.decl.decls[0]
                    if fn.mentions(t[d1[0]].text, d2[2][0], d2[2][1]) or fn.mentions(t[d2[0]].text, d1[2][0], d1[2][1]):
                        continue
                    if self._has_call(d1[2][0], d1[2][1]) and self._has_call(d2[2][0], d2[2][1]):
                        continue
                    texts[j][2], texts[j + 1][2] = a2, a1
                    swapped += [m1, m2]
            for m, reg, asg in texts:
                if asg:
                    edits.append((reg[0], reg[1], fn.indent(m) + (" ".join(asg) if len(asg) == 1 else
                                                                 ("\n" + fn.indent(m)).join(asg))))
                else:
                    edits.append((reg[0], reg[1] + 1, ""))
        edits.append((place[0], place[0], "".join(lines)))
        edits += [(t[i].s, t[i].e, new) for i, new in retok.items() if i not in skip]
        note = ""
        if swapped:
            note = " (swapped: %s)" % ", ".join("%s/%s" % (t[swapped[j].decl.decls[0][0]].text,
                                                           t[swapped[j + 1].decl.decls[0][0]].text)
                                                for j in range(0, len(swapped), 2))
        if ren:
            note += " (renamed %s: the tool's names, pick a reader's)" % ", ".join(
                "%s at L%d -> %s" % (t[di].text, fn.line(t[di].s), new) for di, new in sorted(ren.items()))
        return sorted(edits), note

    def declare_in_body(self, k):
        """The reverse of bodydecl: `T x;` (a scalar or pointer, uninitialised) whose every later mention lies in one
        braced body below it, the first of them `x = e;` at that body's top level -> the declaration gone, `T x = e;`
        there (the body then declares: a scope with labels).  movetouse and bodydecl both write it."""
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        bodies = self._body_blocks()
        every = []
        for D in fn.nodes:
            if not D.decl or D.parent is None or D.parent.kind != "block" or len(D.decl.decls) != 1:
                continue
            d = D.decl.decls[0]
            if d[2] is not None or not self._scalar_decl(D):
                continue
            x = t[d[0]].text
            if declared[x] != 1:
                continue
            ms = [i for i in fn.mentions(x) if i > d[0]]
            if not ms:
                continue
            Bd = None
            for B in bodies:
                if D.parent.t0 < B.t0 and B.t0 < ms[0] and ms[-1] < B.t1 and (Bd is None or B.t0 > Bd.t0):
                    Bd = B
            where = "the body at L%d first assigns it (the body declares: a scope)" % fn.line(fn.S(Bd)) if Bd else None
            if Bd is None:
                # in its own block: the first later mention `x = e;` at the block's top level, nothing between it and
                # the declaration a label or a jump into it (Damage::repair's `armor`, `agap`)
                Bd = D.parent
                if any(m.kind == "label" for m in Bd.kids) or self._jump_into(D.t1, ms[0]):
                    continue
                where = "it is first assigned, in its own block"
            s = self._kid_of(Bd, ms[0])
            if s is None or s.kind != "simple" or s.decl or s.t0 != ms[0] or t[s.t0 + 1].text != "=" or \
                    fn.mentions(x, s.t0 + 1, s.t1):
                if where.startswith("the body"):
                    self.refuse(k, "the reverse: the first use in the body is not `x = e;` at its top level")
                continue
            if Bd is D.parent and Bd.kids.index(s) == Bd.kids.index(D) + 1:
                continue                                    # already there: declswap/zeroinit's business
            rd = fn.region(D)
            if rd is None:
                continue
            head = fn.tx(D.decl.a, D.decl.b)
            edits = [(rd[0], rd[1] + 1, ""), (fn.S(s), fn.S(s), "%s %s" % (head, d[1].replace(" ", "")))]
            every.append(edits)
            self.add(k, fn.S(D), "T %s; -> declared where %s" % (x, where), edits)
        # every such local at once (Damage::repair: six locals declared in place together set the frame's order; one
        # alone moves nothing the climb sees)
        if len(every) >= 2 and not any(overlap(a, b) for a, b in itertools.combinations(every, 2)):
            self.add(k, min(e[0][0] for e in every), "every T x; at the top -> declared where it is first assigned "
                     "(%d locals)" % len(every), [e for es in every for e in es])

    # ---- forwhile: a for loop against the while it stands for -------------------------------------------
    def _for_parts(self, n):
        """for( init; cond; step ) -> the three token ranges, or None."""
        t = self.fn.t
        a, b = n.cond
        semis = [i for i in range(a, b) if t[i].text == ";" and not any(
            t[j].text in ("(", "[") and match_close(t, j) > i for j in range(a, i))]
        if len(semis) != 2:
            return None
        return (a, semis[0]), (semis[0] + 1, semis[1]), (semis[1] + 1, b)

    def _asgn_of(self, a, b):
        """t[a:b] is `x = e` with x a plain name -> (x, e's range)."""
        t = self.fn.t
        if b - a >= 3 and t[a].kind == "id" and t[a + 1].text == "=" and t[a].text not in _NOT_TYPE:
            if not any(o[2] <= 2 for o in top_ops(t, a + 2, b)):
                return t[a].text, (a + 2, b)
        return None

    def forwhiles(self):
        fn = self.fn
        t = fn.t
        k = "forwhile"
        declared = fn.declared()
        for n in fn.nodes:
            reg = fn.region(n) if n.kind in ("for", "while") else None
            if n.kind == "for":
                parts = self._for_parts(n)
                if parts is None or reg is None:
                    continue
                (ia, ib), (ca, cb), (sa, sb) = parts
                ind = fn.indent(n)
                # for( x = e; x; x = e )  <->  while( ( x = e ) != 0 )
                ai, as_ = self._asgn_of(ia, ib), self._asgn_of(sa, sb)
                if ai and as_ and ai[0] == as_[0] and fn.tx(*ai[1]) == fn.tx(*as_[1]):
                    x = ai[0]
                    c = fn.tx(ca, cb)
                    if c in (x, "%s != 0" % x, "%s != NULL" % x, "%s!=0" % x):
                        body = self._stmt_body(n.body, ind)
                        if body is not None:
                            self.add(k, fn.S(n), "for( x = e; x; x = e ) -> while( ( x = e ) != 0 )",
                                     [(reg[0], reg[1], "%s%s\n%s" % (ind, fn.kw("while", "%s != 0" % fn.P(fn.tx(ia, ib))),
                                                                     self._block(ind, body)))])
                        continue
            elif n.kind == "while" and reg is not None:
                a, b = n.cond
                ind = fn.indent(n)
                # while( ( x = e ) != 0 )  ->  for( x = e; x; x = e )
                ops = top_ops(t, a, b)
                c = None
                if not ops and t[a].text == "(" and match_close(t, a, b) == b - 1:
                    c = (a + 1, b - 1)
                elif len(ops) == 1 and ops[0][1] == "!=" and fn.tx(ops[0][0] + 1, b) in ("0", "NULL") and \
                        t[a].text == "(" and match_close(t, a, b) == ops[0][0] - 1:
                    c = (a + 1, ops[0][0] - 1)
                ag = self._asgn_of(*c) if c else None
                if ag:
                    body = self._stmt_body(n.body, ind)
                    if body is not None:
                        e = fn.tx(*c)
                        self.add(k, fn.S(n), "while( ( x = e ) != 0 ) -> for( x = e; x; x = e )",
                                 [(reg[0], reg[1], "%s%s\n%s" % (ind, fn.kw("for", "%s; %s; %s" % (e, ag[0], e)),
                                                                 self._block(ind, body)))])
                    continue
        # every loop in each of its forms
        made = []
        for n in list(fn.nodes):
            if n.kind in ("for", "while", "do"):
                self._loop_forms(n, declared, made)
        # every loop of one form in another at once (a single loop's change can score below the base where both
        # together match: buildScoreboardColumns' two do loops); and, when each of them declares its own counter of
        # one name and type before it in a block of its own, that counter declared once after the function's leading
        # declarations (with mergevar, what matched there: one `int n;`, both `for( n = 1; ; )`)
        groups = {}
        for v in made:
            groups.setdefault((v["src"], v["form"]), []).append(v)
        top = self._top_place()
        for (src, form), vs in groups.items():
            if len(vs) < 2 or any(overlap([(a["reg"][0], a["reg"][1], "")], [(b["reg"][0], b["reg"][1], "")])
                                  for a, b in itertools.combinations(vs, 2)):
                continue
            kind = "forwhileunsafe" if any(v["kind"] == "forwhileunsafe" for v in vs) else k
            what = vs[0]["label"].split(" [assumes")[0]
            note = " [assumes the loops run at least once]" if kind == "forwhileunsafe" else ""
            self.add(kind, vs[0]["pos"], "every loop: %s (%d loops)%s" % (what, len(vs), note),
                     [(v["reg"][0], v["reg"][1], v["text"]) for v in vs])
            if all(v["shared"] is not None for v in vs) and len({(v["x"], norm(v["head"])) for v in vs}) == 1 and \
                    declared[vs[0]["x"]] == len(vs) and len({id(v["parent"]) for v in vs}) == len(vs) and \
                    top is not None and top[0] <= min(v["reg"][0] for v in vs) and \
                    all(v["parent"] is not fn.body for v in vs):
                head = re.sub(r"\bconst\s+", "", vs[0]["head"].lstrip())
                self.add(kind, vs[0]["pos"], "every loop: %s (%d loops), their %s declared once at the function's top%s"
                         % (what, len(vs), vs[0]["x"], note),
                         [(top[0], top[0], "%s%s%s;\n" % (top[1], head, vs[0]["x"]))] +
                         [(v["reg"][0], v["reg"][1], v["shared"]) for v in vs])

    # the forms of one loop: (name, label, whether the test comes first, what a `continue` in B does)
    _LOOP_FORMS = (("F", "for( init; c; step ) { B }"), ("W", "init; while( c ) { B step; }"),
                   ("D", "init; do { B step; } while( c );"), ("T", "for( init; ; ) { B step; if( !c ) break; }"),
                   ("Tf", "init; for( ;; ) { B step; if( !c ) break; }"),
                   ("Tw", "init; while( true ) { B step; if( !c ) break; }"),
                   ("H", "for( init; ; step ) { if( !c ) break; B }"), ("Hf", "init; for( ;; ) { if( !c ) break; B step; }"),
                   ("Hw", "init; while( true ) { if( !c ) break; B step; }"))

    @staticmethod
    def _first_tested(form):
        return form in ("F", "W", "H", "Hf", "Hw")

    @staticmethod
    def _continue_sig(form, step):
        """What a `continue` in B does in this form: the step then the test ("s+t"), the test only ("t"), the test
        without the step that the form has in B ("skip"), or straight back to B ("body")."""
        if form in ("F", "H"):
            return "s+t" if step else "t"
        if form in ("W", "D", "Hf", "Hw"):
            return "skip" if step else "t"
        return "body"

    def _defines(self):
        """The file's integer constants: `#define NAME K` and `const T NAME = K;` -> {name: value}."""
        if getattr(self, "_defs", None) is None:
            self._defs = {}
            for m in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+\(?\s*(-?(?:0[xX][0-9a-fA-F]+|\d+))[uUlL]*\s*\)?[ \t]*(?://.*)?$",
                                 self.fn.text, re.M):
                self._defs[m.group(1)] = int(m.group(2), 0) if not re.match(r"-?0\d", m.group(2)) else int(m.group(2))
            for m in re.finditer(r"\bconst\s+(?:unsigned\s+|signed\s+)?(?:int|Int32|UInt32|Int16|UInt16|Int8|UInt8|long|short)"
                                 r"\s+(\w+)\s*=\s*(-?(?:0[xX][0-9a-fA-F]+|\d+))[uUlL]*\s*;", self.fn.text):
                self._defs.setdefault(m.group(1), int(m.group(2), 0) if not re.match(r"-?0\d", m.group(2)) else int(m.group(2)))
        return self._defs

    def _const_value(self, a, b):
        """t[a:b] as an integer constant: a literal, a name the file defines, negated or in parentheses; else None."""
        t = self.fn.t
        while b - a >= 3 and t[a].text == "(" and match_close(t, a, b) == b - 1:
            a, b = a + 1, b - 1
        v = self._intlit(a, b)
        if v is not None:
            return v
        neg = b - a == 2 and t[a].text == "-"
        if b - a == 1 + neg and t[b - 1].kind == "id" and t[b - 1].text in self._defines():
            v = self._defines()[t[b - 1].text]
            return -v if neg else v
        return None

    def _first_true(self, x, iv, cond):
        """The value of the test `x OP K` (or `K OP x`) at its first evaluation, x starting at the constant iv:
        True, False, or None when it is not known."""
        if x is None or iv is None or cond is None:
            return None
        t = self.fn.t
        a, b = cond
        ops = top_ops(t, a, b)
        if len(ops) != 1 or ops[0][1] not in ("<", "<=", ">", ">=", "==", "!="):
            return None
        i, op = ops[0][0], ops[0][1]
        if b - a >= 3 and i == a + 1 and t[a].text == x:
            k = self._const_value(i + 1, b)
            lhs, rhs = iv, k
        elif i == b - 2 and t[b - 1].text == x:
            k = self._const_value(a, i)
            lhs, rhs = k, iv
        else:
            return None
        if k is None:
            return None
        return {"<": lhs < rhs, "<=": lhs <= rhs, ">": lhs > rhs, ">=": lhs >= rhs, "==": lhs == rhs, "!=": lhs != rhs}[op]

    def _is_step(self, m, names):
        """Statement m is a step of the loop: an expression statement that increments, decrements or assigns one of
        names (the variables the test reads)."""
        t = self.fn.t
        if m is None or m.kind != "simple" or m.decl:
            return False
        a, b = m.t0, m.t1 - 1
        if b <= a or any(t[i].text in ("(",) and i > a and t[i - 1].kind == "id" and t[i - 1].text not in _NOT_TYPE
                         for i in range(a, b)):
            return False                                    # no calls in a step
        if t[a].text in ("++", "--") and b - a == 2 and t[a + 1].text in names:
            return True
        if b - a == 2 and t[a].text in names and t[a + 1].text in ("++", "--"):
            return True
        if t[a].text in names and b - a >= 3 and t[a + 1].text in _ASSIGN:
            return True
        return False

    def _break_if(self, m):
        """`if( c ) break;` (no else) -> c's token range, else None."""
        if m is not None and m.kind == "if" and m.els is None and self.jump(m.then) == "break;":
            return m.cond
        return None

    def _loop_canon(self, n):
        """One loop as its parts, or None: form, init (text, the variable, its constant value, the declaration head
        when it declares, the statement before the loop it came from), the test (the continue-test's token range, or
        the break-test's when only that is written), the step (text, the body statement it came from), B (nodes)."""
        fn = self.fn
        t = fn.t
        k = "forwhile"
        c = dict(form=None, init=None, ivar=None, ival=None, ihead=None, inode=None, cond=None, bcond=None,
                 step=None, snode=None, body=None, hstep=None)
        kids = n.body.kids if n.body.kind == "block" else ([n.body] if n.body.kind != "empty" else [])
        if n.kind == "for":
            parts = self._for_parts(n)
            if parts is None:
                return None
            (ia, ib), (ca, cb), (sa, sb) = parts
            if any(o[1] == "," for o in top_ops(t, ia, ib)) or any(o[1] == "," for o in top_ops(t, sa, sb)):
                return None
            if ia < ib:
                c["init"] = (ia, ib)
            if sa < sb:
                c["hstep"] = (sa, sb)
            if ca < cb:
                c["form"], c["cond"], c["body"] = "F", (ca, cb), kids
                c["step"] = fn.tx(sa, sb) if sa < sb else None
            elif kids and self._break_if(kids[0]) is not None:
                c["form"], c["bcond"], c["body"] = ("H" if ia < ib or sa < sb else "Hf"), self._break_if(kids[0]), kids[1:]
                c["step"] = fn.tx(sa, sb) if sa < sb else None
            elif kids and self._break_if(kids[-1]) is not None and sa == sb:
                c["form"], c["bcond"], c["body"] = ("T" if ia < ib else "Tf"), self._break_if(kids[-1]), kids[:-1]
            else:
                return None
        elif n.kind == "while":
            ca, cb = n.cond
            if fn.tx(ca, cb) in ("true", "1"):
                if kids and self._break_if(kids[0]) is not None:
                    c["form"], c["bcond"], c["body"] = "Hw", self._break_if(kids[0]), kids[1:]
                elif kids and self._break_if(kids[-1]) is not None:
                    c["form"], c["bcond"], c["body"] = "Tw", self._break_if(kids[-1]), kids[:-1]
                else:
                    return None
            else:
                c["form"], c["cond"], c["body"] = "W", (ca, cb), kids
        else:
            c["form"], c["cond"], c["body"] = "D", n.cond, kids
        test = c["cond"] or c["bcond"]
        names = {t[i].text for i in range(*test) if t[i].kind == "id" and t[i].text not in _NOT_TYPE and
                 not (i > 0 and t[i - 1].text in (".", "->", "::"))}
        # the init: the header's, else the statement before the loop that sets a variable the test, the step or B uses
        blk = n.parent
        prev = None
        if blk is not None and blk.kind == "block":
            j = blk.kids.index(n)
            prev = blk.kids[j - 1] if j > 0 else None
        if c["init"] is not None:
            ia, ib = c["init"]
            fi = fn.for_init(n)
            if fi is not None:
                if len(fi.decls) != 1 or fi.decls[0][2] is None or fi.decls[0][3] or fi.decls[0][4]:
                    return None
                c["ivar"] = t[fi.decls[0][0]].text
                c["ihead"] = fn.text[t[ia].s:t[fi.decls[0][0]].s]
                iv = fi.decls[0][2]
                c["ival"] = self._const_value(*iv)
                c["init"] = fn.tx(fi.decls[0][0], ib)
            else:
                ag = self._asgn_of(ia, ib)
                if ag:
                    c["ivar"], c["ival"] = ag[0], self._const_value(*ag[1])
                c["init"] = fn.tx(ia, ib)
        elif n.kind != "for" or c["form"] in ("Hf", "Tf"):
            if prev is not None and prev.kind == "simple":
                x = e = None
                head = None
                if prev.decl and len(prev.decl.decls) == 1:
                    d = prev.decl.decls[0]
                    if d[2] is not None and not d[3] and not d[4] and "&" not in d[1]:
                        x, e = t[d[0]].text, d[2]
                        head = fn.text[fn.S(prev):t[d[0]].s]
                elif not prev.decl:
                    ag = self._asgn_of(prev.t0, prev.t1 - 1)
                    if ag:
                        x, e = ag
                if x is not None and (x in names or self._written(x, n.t0, n.t1)):
                    c["ivar"], c["ival"], c["ihead"], c["inode"] = x, self._const_value(*e), head, prev
                    c["init"] = fn.tx(prev.decl.decls[0][0], prev.t1 - 1) if head is not None else fn.tx(prev.t0, prev.t1 - 1)
        # the step: the header's, else B's last statement when it steps a variable of the test
        # (`for( init; ; ) { if( !c ) break; B }` keeps a step written last in B: a continue would skip it)
        if c["step"] is None and c["form"] not in ("F", "H"):
            sn = c["body"][-1] if c["body"] else None
            if self._is_step(sn, names | ({c["ivar"]} if c["ivar"] else set())):
                c["step"], c["snode"] = fn.tx(sn.t0, sn.t1 - 1), sn
                c["body"] = c["body"][:-1]
        return c

    def _loop_forms(self, n, declared, out):
        fn = self.fn
        t = fn.t
        k = "forwhile"
        c = self._loop_canon(n)
        if c is None:
            return
        src = c["form"]
        body = c["body"]
        if not body:
            return
        if any(m.kind == "label" for m in body):
            self.refuse(k, "a case label in the loop body")
            return
        reg = fn.region(c["inode"] or n, n)
        if reg is None or fn.region(n) is None:
            self.refuse(k, "the loop is not on lines of its own")
            return
        if c["inode"] is not None and fn.indent(c["inode"]) != fn.indent(n):
            self.refuse(k, "the loop is not on lines of its own")
            return
        # a loop that is a brace-less body (`for( .. ) for( .. ) s;`, `if( c ) while( .. ) ..`): braced when the
        # result is more than one statement, so that what is put before it stays inside its parent
        par = n.parent
        bare = par is not None and par.kind in ("for", "while", "do", "if")
        ind = fn.indent(n)
        if bare:
            pind = fn.indent(par)
            ind = self._inner(pind)
        inner = self._inner(ind)
        blines = self._lines_of(body, inner)
        if blines is None:
            self.refuse(k, "the loop body is not on lines of its own")
            return
        test = c["cond"] or c["bcond"]
        # the test's text and the break test's
        if c["cond"] is not None:
            ctext = fn.tx(*c["cond"])
            btext = negations(fn, *c["cond"])[0][1]
        else:
            btext = fn.tx(*c["bcond"])
            ctext = negations(fn, *c["bcond"])[0][1]
        # what B declares at its top level: the test and the step must not move into its scope
        bnames = set()
        for m in body:
            if m.decl:
                bnames |= {t[d[0]].text for d in m.decl.decls}
        tnames = {t[i].text for i in range(*test) if t[i].kind == "id"}
        snames = set(re.findall(r"[A-Za-z_]\w*", c["step"] or ""))
        cont = self._binds(body, "continue")
        step = c["step"]
        x = c["ivar"]
        if c["cond"] is not None:
            first = self._first_true(x, c["ival"], c["cond"]) is True
        else:
            # a break test: the loop's test is its negation, true at first when the break test is false
            first = self._first_true(x, c["ival"], c["bcond"]) is False
        # the init as a statement before the loop, and as a for header's first part
        init = c["init"]
        if init is not None and c["inode"] is not None:
            init_stmt = fn.text[fn.lstart(fn.S(c["inode"])):fn.lend(fn.E(c["inode"]))]
            init_stmt = ind + init_stmt.lstrip(" \t")
            if c["ihead"] is not None:
                # `T x = e;` before the loop: stays a declaration; in a header `for( T x = e; ..)` when nothing after
                # the loop reads x, else `T x;` before and `x = e` in the header
                after = [i for i in fn.mentions(x) if i >= n.t1]
                if after or declared[x] > 1:
                    decl_line = "%s%s%s;" % (ind, c["ihead"], x)
                    hinit = init
                else:
                    decl_line = None
                    hinit = c["ihead"] + init
            else:
                decl_line, hinit = None, init
        elif init is not None:
            hinit = (c["ihead"] or "") + init
            decl_line = None
            if c["ihead"] is not None:
                if declared[x] > 1 and not bare:
                    init_stmt = None                        # moved out of the header it would clash
                else:
                    init_stmt = "%s%s%s;" % (ind, c["ihead"], init)
            else:
                init_stmt = "%s%s;" % (ind, init)
        else:
            init_stmt = decl_line = hinit = None
        for form, what in self._LOOP_FORMS:
            if form == src:
                continue
            if form in ("Tf", "Tw", "Hf", "Hw", "W", "D") and init is not None and init_stmt is None:
                self.refuse(k, "the loop variable is declared again in the function (its scope would change)")
                continue
            if cont and self._continue_sig(form, step) != self._continue_sig(src, step):
                self.refuse(k, "a continue in the body (%s runs the step or the test otherwise)" % form)
                continue
            if form in ("T", "Tf", "Tw", "D") and (tnames | snames) & bnames:
                self.refuse(k, "the test or the step reads a name the body declares")
                continue
            if form in ("F", "H") and snames & bnames:
                self.refuse(k, "the step reads a name the body declares")
                continue
            kind = k
            note = ""
            if self._first_tested(form) != self._first_tested(src) and not first:
                kind = "forwhileunsafe"
                note = " [assumes the loop runs at least once]"
            lines = []
            if form in ("F", "H", "T"):
                if decl_line:
                    lines.append(decl_line)
                hi = hinit or ""
                if form == "F":
                    head = "%s; %s; %s" % (hi, ctext, step or "")
                elif form == "H":
                    head = "%s; ; %s" % (hi, step or "")
                else:
                    head = "%s; ;" % hi
                head = head.strip()
                lines.append(ind + fn.kw("for", ";;" if head == "; ;" else head))
            else:
                if init_stmt:
                    lines.append(init_stmt)
                if form == "W":
                    lines.append(ind + fn.kw("while", ctext))
                elif form == "D":
                    lines.append(ind + "do")
                elif form in ("Tf", "Hf"):
                    lines.append(ind + fn.kw("for", ";;"))
                else:
                    lines.append(ind + fn.kw("while", "true"))
            stepline = ("%s%s;" % (inner, step)) if step and form not in ("F", "H") else None
            brk = self.if_jump(inner, btext, "break;")
            parts = []
            if form in ("H", "Hf", "Hw"):
                parts.append(brk)
            parts.append(blines)
            if stepline:
                parts.append(stepline)
            if form in ("T", "Tf", "Tw"):
                parts.append(brk)
            blk = self._block(ind, "\n".join(parts))
            if form == "D":
                blk += " " + fn.kw("while", ctext) + ";"
            text = "\n".join(lines + [blk])
            if bare and len(lines) > 1:
                text = self._block(pind, text)
            label = "%s -> %s%s" % (dict(self._LOOP_FORMS)[src], what, note)
            self.add(kind, fn.S(n), label, [(reg[0], reg[1], text)])
            # the same without the loop's own declaration (`int n;` before the loop, `n = 1;` for a declaring init
            # statement), for the variant that declares the counter of several loops once (forwhiles)
            shared = None
            if c["ihead"] is not None and c["inode"] is not None and not bare:
                if decl_line and lines and lines[0] == decl_line:
                    shared = "\n".join(lines[1:] + [blk])
                elif init_stmt and lines and lines[0] == init_stmt:
                    shared = "\n".join(["%s%s;" % (ind, init)] + lines[1:] + [blk])
            out.append(dict(form=form, src=src, kind=kind, label=label, reg=reg, text=text, shared=shared, x=x,
                            head=c["ihead"], pos=fn.S(n), parent=c["inode"].parent if c["inode"] is not None else None))

    # ---- namedstring: a string literal against a local naming it -----------------------------------------
    _CONST_ARG = {"printf", "sprintf", "strcmp", "stricmp", "strcmpi", "strncmp", "strnicmp", "strcpy", "strcat", "strstr",
                  "strlen", "atoi", "atof", "sscanf", "fopen", "strchr", "strrchr", "evaluate", "evaluatef", "executef",
                  "findObject", "getString", "addVariable", "setVariable", "getVariable", "dSprintf", "dStrcmp", "dStricmp"}

    def _str_name(self, lit, declared):
        body = lit[1:-1]
        if "%" in body:
            stem = "format"
        else:
            w = re.findall(r"[A-Za-z][A-Za-z0-9]*", body)
            stem = w[0] if w and len(w[0]) <= 16 else "text"
            stem = stem[0].lower() + stem[1:]
        for j in range(6):
            name = stem if j == 0 else "%s%d" % (stem, j)
            if not declared[name] and not self.fn.mentions(name) and name not in _NOT_TYPE and name not in SCALARS \
                    and name not in _BUILTIN_WORDS and name not in _QUAL:
                return name
        return None

    def namedstrings(self):
        fn = self.fn
        t = fn.t
        k = "namedstring"
        declared = fn.declared()
        count = Counter(x.text for x in t[fn.body.t0:fn.body.t1] if x.kind == "str")
        n_sites = 0
        for blk in fn.blocks():
            if blk.parent is not None and blk.parent.kind == "switch":
                continue                                 # a case label may not bypass the new initialisation
            for st in blk.kids:
                if st.kind == "label" or n_sites >= 12:
                    continue
                if st.kind in ("simple", "return"):
                    span = range(st.t0, st.t1)
                elif st.kind in ("if", "while", "switch", "for"):
                    span = range(*st.cond)             # the body's literals are its own statements' business
                else:
                    continue
                reg = fn.region(st)
                for i in span:
                    x = t[i]
                    if x.kind != "str" or count[x.text] != 1 or t[i - 1].kind == "str" or t[i + 1].kind == "str":
                        continue
                    if st.decl and any(y.text == "static" for y in t[st.t0:st.t1]):
                        self.refuse(k, "a literal in a static's initialiser")
                        continue
                    if any(t[j].text == "sizeof" for j in range(max(st.t0, i - 3), i)):
                        continue
                    if st.decl and any(d[4] and d[2] and d[2][0] <= i < d[2][1] for d in st.decl.decls):
                        continue                     # `char buf[] = "..";` already names it
                    if reg is None:
                        self.refuse(k, "the statement holding the literal is not on lines of its own")
                        continue
                    name = self._str_name(x.text, declared)
                    if name is None:
                        continue
                    n_sites += 1
                    ind = fn.indent(st)
                    forms = ["char %s[] = %s;" % (name, x.text)]
                    # `const char *` where the use takes one: a C string function's argument, or a local of that type
                    callee = self._callee_of(i)
                    if callee in self._CONST_ARG or (st.decl and "const" in fn.tx(st.decl.a, st.decl.b) and
                                                     st.decl.decls[0][1] == "*"):
                        forms.insert(0, "const char *%s = %s;" % (name, x.text))
                    for f in forms:
                        self.add(k, x.s, "%s -> %s .. %s" % (x.text[:30], f.split(" =")[0], name),
                                 [(reg[0], reg[0], "%s%s\n" % (ind, f)), (x.s, x.e, name)])
                    break
        # the reverse: a local naming a literal, read once, as the literal at its use
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.kind != "simple":
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or init[1] - init[0] != 1 or t[init[0]].kind != "str":
                continue
            head = fn.tx(n.decl.a, n.decl.b)
            if any(y.text == "static" for y in t[n.t0:n.t1]) or norm(head) != "char" or not (arr or ptr == "*"):
                continue
            name = t[name_i].text
            uses = [i for i in fn.mentions(name) if i >= n.t1]
            if len(uses) != 1 or declared[name] != 1:
                continue
            u = uses[0]
            if t[u - 1].text in ("&", "sizeof", "++", "--") or t[u + 1].text in _ASSIGN or t[u + 1].text in ("[", "++", "--") \
                    or (u >= 2 and t[u - 2].text == "sizeof"):
                self.refuse(k, "the local is written, indexed, measured or has its address taken")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "the declaration is not on lines of its own")
                continue
            self.add(k, fn.S(n), "%s %s = \"..\"; .. %s -> the literal at its use" % ("char[]" if arr else "char *", name, name),
                     [(reg[0], reg[1] + 1, ""), (t[u].s, t[u].e, t[init[0]].text)])

    # ---- boollocal: an int local read only for its truth value <-> bool (Vehicle::colCollisionImpulse) ----------
    _BOOLINT = {"int", "Int32", "long", "signed", "signed int", "long int", "signed long"}
    _LOWER = {"(", "[", "{", ",", "?", ":", "&&", "||", "return", ";"} | _ASSIGN      # binds looser than && and ||
    _CLOSE = {")", "]", "}", ";", ",", "?", ":", "&&", "||"}

    def _truth_use(self, i):
        """The mention t[i] is read for its truth value only: `!x`, `if( x )`, `while( x )`, a for's or do's
        condition, an operand of && or ||, the condition of ?: (grouping parentheses looked through)."""
        fn = self.fn
        t = fn.t
        if t[i + 1].text in (".", "->", "[", "(", "++", "--") or t[i - 1].text in ("++", "--", ".", "->", "::"):
            return False
        a, b = i, i + 1
        while True:
            if t[a - 1].text == "!":
                return True
            if t[a - 1].text == "(" and t[b].text == ")" and not self._is_call(a - 1):
                if t[a - 2].text in ("if", "while"):
                    return True                          # if( x ), while( x ), do .. while( x )
                if t[a - 2].kind == "id" or t[a - 2].text in (")", "]"):
                    return False                         # switch( x ), sizeof( x ), a cast's operand
                a, b = a - 1, b + 1
                continue
            break
        L, R = t[a - 1].text, t[b].text
        if L == ";" and R == ";":
            n = self._node_at(a)
            return n is not None and n.kind == "for" and n.cond[0] <= a < n.cond[1]
        if L in ("&&", "||") and R in self._CLOSE:
            return True
        return R in ("&&", "||", "?") and L in self._LOWER

    def _test_expr(self, a, b):
        """t[a:b] has a truth value as its value: a comparison, && or ||, a `!`, true / false / 0 / 1."""
        t = self.fn.t
        a, b = self._unparen(a, b)
        if b - a == 1 and t[a].text in ("true", "false", "0", "1"):
            return True
        ops = top_ops(t, a, b)
        if not ops:
            return t[a].text == "!"
        lv = min(o[2] for o in ops)
        return all(o[1] in _CMP or o[1] in ("&&", "||") for o in ops if o[2] == lv)

    def boollocals(self):
        fn = self.fn
        t = fn.t
        k = "boollocal"
        for n in fn.nodes:
            if not n.decl or n.parent is None:
                continue
            d = n.decl
            words = [x.text for x in t[d.a:d.b]]
            i0 = next((i for i in range(d.a, d.b) if t[i].text not in _QUAL), None)
            if i0 is None:
                continue
            key = " ".join(x.text for x in t[i0:d.b] if x.text != "const")
            if key not in self._BOOLINT and key != "bool":
                continue
            if any(x[1].strip() or x[4] or x[3] for x in d.decls):
                continue                                         # a pointer, reference, array or constructed one
            if "static" in words or "extern" in words:
                self.refuse(k, "a static local")
                continue
            if len(d.decls) != 1:
                self.refuse(k, "more than one declarator")
                continue
            if any(t[j].text == "const" for j in range(i0, d.b)):
                self.refuse(k, "a const between the type words")
                continue
            name_i, _, init, _, _ = d.decls[0]
            x = t[name_i].text
            if self._redeclared(x, name_i + 1, n.parent.t1):
                self.refuse(k, "the name is declared again inside its scope")
                continue
            to_bool = key != "bool"
            if not to_bool and init is not None and not self._test_expr(*init):
                self.refuse(k, "bool -> int: the initialiser is not a test (its value may be other than 0 or 1)")
                continue
            why = None
            values = [init] if init is not None else []          # the literals among them follow the type
            for i in fn.mentions(x, name_i + 1, n.parent.t1):
                if t[i + 1].text == "=":
                    s = self._node_at(i)
                    pa = self._plain_asgn(s) if s is not None and s.t0 == i else None
                    if pa is None or not self._test_expr(*pa[2]):
                        why = "assigned a value that is not a test"
                        break
                    values.append(pa[2])
                elif not self._truth_use(i):
                    why = "a use that is not a truth value (passed, returned, compared, arithmetic, address)"
                    break
            if why:
                self.refuse(k, why)
                continue
            alt = "bool" if to_bool else "int"
            lit = {"0": "false", "1": "true"} if to_bool else {"false": "0", "true": "1"}
            edits = [(t[i0].s, t[d.b - 1].e, alt)]
            for a, b in values:
                if b - a == 1 and t[a].text in lit:
                    edits.append((t[a].s, t[a].e, lit[t[a].text]))
            self.add(k, t[i0].s, "%s %s -> %s %s (every use a truth value)" % (key, x, alt, x), edits)

    # ---- shadowdecl: `x = e;` in a loop, x declared outside -> `T x = e;` (Vehicle::buildDamageRegionNodeTables)
    def shadowdecls(self):
        fn = self.fn
        t = fn.t
        k = "shadowdecl"
        for S in fn.nodes:
            if S.kind != "simple" or S.decl or S.parent is None or S.parent.kind != "block":
                continue
            pa = self._plain_asgn(S)
            if pa is None or pa[1] != "=" or pa[3] is not None:
                continue
            x, _, (ea, eb), _ = pa
            L = S.parent
            while L is not None and L.kind not in ("for", "while", "do"):
                L = L.parent
            if L is None:
                continue
            vis = self._decl_at(x, S.t0)
            if vis is None:
                if x in fn.params:
                    self.refuse(k, "a parameter")
                continue                                         # a member or a global
            D, dd = vis
            if D.kind == "for":
                self.refuse(k, "a for's own variable")
                continue
            if D.t0 >= L.t0:
                continue                                         # declared inside the loop
            B, scope = S.parent, D.parent
            if self._redeclared(x, dd[0] + 1, scope.t1):
                self.refuse(k, "the name is declared again inside its scope")
                continue
            if B.parent is not None and B.parent.kind == "switch":
                self.refuse(k, "the assignment is in a switch's body")
                continue
            words = [w.text for w in t[D.decl.a:D.decl.b]]
            if "static" in words or "const" in words or "&" in dd[1] or dd[4]:
                self.refuse(k, "a static, const, reference or array variable")
                continue
            if fn.mentions(x, ea, eb):
                self.refuse(k, "the value assigned reads x")
                continue
            ms = fn.mentions(x, dd[0] + 1, scope.t1)
            inner = [i for i in ms if S.t0 <= i < B.t1]
            if any(L.t0 <= i < L.t1 for i in ms if i not in inner):
                self.refuse(k, "x is read in the loop before the assignment, in its condition or step, or after the "
                               "assignment's block")
                continue
            if any(L.t1 <= i < scope.t1 for i in ms):
                self.refuse(k, "x is read after the loop")
                continue
            # a loop between the declaration and this one: its next iteration must assign x before reading it
            bad = False
            M = L.parent
            while M is not None and M is not scope:
                if M.kind in ("for", "while", "do"):
                    mm = [i for i in ms if M.t0 <= i < M.t1 and not (L.t0 <= i < L.t1)]
                    if mm:
                        q = self._kid_of(M.body, mm[0]) if M.body.kind == "block" else None
                        qa = self._plain_asgn(q) if q is not None and q.t0 == mm[0] else None
                        if qa is None or qa[1] != "=" or fn.mentions(x, *qa[2]) or \
                                any(M.cond[0] <= i < M.cond[1] for i in mm):
                            bad = True
                            break
                M = M.parent
            if bad:
                self.refuse(k, "an enclosing loop reads x before assigning it again")
                continue
            outer = [i for i in ms if i not in inner]
            ty = norm(fn.tx(D.decl.a, D.decl.b) + " " + dd[1])
            head = "%s %s" % (fn.tx(D.decl.a, D.decl.b), dd[1].replace(" ", ""))
            edits = [(fn.S(S), fn.S(S), head)]
            note = "the outer %s kept for its other uses" % x
            if not outer:
                if dd[2] is None and B is L.body:
                    continue                                     # loophoist's reverse writes this one
                rd = fn.region(D)
                if len(D.decl.decls) == 1 and rd is not None and (dd[2] is None or pure(t, *dd[2])):
                    edits.append((rd[0], rd[1] + 1, ""))
                    note = "the outer declaration removed"
                else:
                    note = "the outer declaration kept (several declarators, an initialiser with a call, or not on lines of its own)"
            self.add(k, fn.S(S), "%s = ..; in the loop -> %s %s = ..; (a fresh variable in the loop body's scope; %s)"
                     % (x, ty, x, note), edits)

    def _decls_of(self, x):
        """[(node, declarator, scope)] of every declaration of x: a statement's scope is its block, a for-init's
        the for."""
        fn = self.fn
        out = []
        for n in fn.nodes:
            dd = n.decl or (fn.for_init(n) if n.kind == "for" else None)
            if dd:
                out += [(n, d, n if n.kind == "for" else n.parent) for d in dd.decls if fn.t[d[0]].text == x]
        return out

    def _decl_at(self, x, pos):
        """(node, declarator) of the declaration of x visible at token pos (the innermost), or None."""
        best = None
        for n, d, sc in self._decls_of(x):
            if sc is not None and d[0] < pos and sc.t0 <= pos < sc.t1 and (best is None or d[0] > best[1][0]):
                best = (n, d)
        return best

    def _redeclared(self, x, a, b):
        return any(a <= d[0] < b for _, d, _ in self._decls_of(x))

    # ---- guardpullunsafe: statements after `if( c ) x = k;` pulled into its arm (SimPlanet::load) ---------------
    def guardpulls(self):
        fn = self.fn
        t = fn.t
        k = "guardpullunsafe"
        for blk in fn.blocks():
            kids = blk.kids
            for j, n in enumerate(kids):
                if n.kind != "if" or n.els is not None or j + 1 >= len(kids):
                    continue
                arm = self._arm(n.then)
                if len(arm) != 1 or arm[0].kind != "simple" or arm[0].decl:
                    continue
                a0 = arm[0]
                asg = next((o for o in top_ops(t, a0.t0, a0.t1 - 1) if o[1] in _ASSIGN), None)
                if asg is None:
                    continue
                touched = roots(t, a0.t0, asg[0]) - {"this"}
                if t[a0.t0].text == "this":
                    touched |= {t[a0.t0 + 2].text}
                if not touched:
                    continue
                if fn.region(n) is None:
                    self.refuse(k, "the if is not on lines of its own")
                    continue
                pulled, why = [], None
                for s in kids[j + 1:j + 6]:
                    if s.kind != "simple" or self._loose([s]):
                        why = "the next statement is not an expression statement or declaration"
                        break
                    if not ((roots(t, s.t0, s.t1) | idents(t, s.t0, s.t1) if t[a0.t0].text == "this" else
                             roots(t, s.t0, s.t1)) & touched):
                        why = "the next statement does not use what the arm assigned"
                        break
                    pulled.append(s)
                    if s.decl:
                        touched |= {t[d[0]].text for d in s.decl.decls}
                    else:
                        o = next((o for o in top_ops(t, s.t0, s.t1 - 1) if o[1] in _ASSIGN), None)
                        if o is not None:
                            touched |= roots(t, s.t0, o[0]) - {"this"}
                if why:
                    self.refuse(k, why)                          # where the run of pulled statements stops
                if not pulled:
                    continue
                ind = fn.indent(n)
                cond = fn.tx(*n.cond)
                arm_txt = fn.ntx(a0)
                for m in range(1, len(pulled) + 1):
                    P = pulled[:m]
                    names = {t[d[0]].text for s in P if s.decl for d in s.decl.decls}
                    if any(fn.mentions(x, P[-1].t1, blk.t1) for x in names):
                        self.refuse(k, "a declaration pulled in is used after the pulled statements")
                        continue                                 # more statements may take its uses along
                    r = fn.region(P[0], P[-1])
                    if r is None:
                        self.refuse(k, "the statements are not on lines of their own")
                        break
                    if n.then.kind == "block":
                        close = t[n.then.t1 - 1]
                        if fn.text[fn.lstart(close.s):close.s].strip():
                            self.refuse(k, "the arm's closing brace is not on its own line")
                            break
                        lines = fn.text[fn.lend(fn.E(n)) + 1:r[1]].split("\n")
                        inner = fn.indent(a0) if fn.region(a0) else self._inner(ind)
                        moved = fn.place((lines, len(fn.indent(P[0]))), inner)
                        edits = [(fn.lstart(close.s), fn.lstart(close.s), moved + "\n"), (fn.lend(fn.E(n)), r[1], "")]
                    else:
                        body = self._stmt_body(n.then, ind)
                        if body is None:
                            self.refuse(k, "the arm is not on lines of its own")
                            break
                        lines = fn.text[fn.lend(fn.E(n)) + 1:r[1]].split("\n")
                        moved = fn.place((lines, len(fn.indent(P[0]))), self._inner(ind))
                        c = t[n.cond[1]].e                       # a comment after the condition stays on its line
                        if fn.line(fn.S(n.then)) > fn.line(c) and fn._tail_ok(c):
                            c = fn.lend(c)
                        edits = [(c, r[1], "\n" + self._block(ind, body + "\n" + moved))]
                    what = " / ".join(fn.ntx(s)[:48] for s in P)
                    self.add(k, fn.S(n), "UNSAFE: the %d statement%s after `if( %s ) %s` moved into its arm, so they run "
                             "only when the condition holds: %s" % (m, "s" if m > 1 else "", cond[:40], arm_txt[:40], what),
                             edits)

    # ---- shared by callargs and namedtemp ------------------------------------------------------------------
    def _arg_open(self, i):
        """The `(` of the call whose argument list holds token i directly, or None."""
        t = self.fn.t
        d = 0
        for j in range(i - 1, self.fn.body.t0, -1):
            x = t[j].text
            if x in (")", "]"):
                d += 1
            elif x in ("(", "["):
                if d == 0:
                    return j if x == "(" and self._is_call(j) else None
                d -= 1
            elif x in (";", "{", "}") and d == 0:
                return None
        return None

    def _calls_in(self, a, b, skip=()):
        """Whether t[a:b] calls anything (or allocates) apart from the calls whose `(` is in skip."""
        t = self.fn.t
        for i in range(a, b):
            if t[i].text == "(" and i not in skip and self._is_call(i):
                return True
            if t[i].kind == "id" and t[i].text in ("new", "delete", "throw"):
                return True
        return False

    def _scalar_local(self, k, n, ptr):
        """Whether a declaration's type may move into an argument unchanged (as onceuse asks); refuses why not."""
        t = self.fn.t
        if "&" in ptr:
            self.refuse(k, "a reference local")
            return False
        if "*" not in ptr:
            base = [x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL]
            if not base or not all(w in SCALARS for w in base):
                self.refuse(k, "a class type (a temporary in place changes construction)")
                return False
            if set(base) & _NARROW:
                self.refuse(k, "a narrow or bool local (its conversion would move to the use)")
                return False
        return True

    # ---- callargs: locals used once each, all as arguments of one call, inlined together ----------------------
    # (HudMtrSelectPopUp::onRender: `GFXFont *font = ..; const char *title = getString( .. ); surface->drawText_p( font,
    # &titlePosition, title );` -> both in the argument list; onceuse does one at a time, and each alone scores worse)
    def callargses(self):
        fn = self.fn
        t = fn.t
        k = "callargs"
        declared = fn.declared()
        self._locals()
        for blk in fn.blocks():
            kids = blk.kids
            for j, S in enumerate(kids):
                if S.kind not in ("simple", "return") or S.decl or j == 0:
                    continue
                run, call = [], None
                for i in range(j - 1, -1, -1):
                    n = kids[i]
                    if not n.decl or len(n.decl.decls) != 1:
                        break
                    name_i, ptr, init, ctor, arr = n.decl.decls[0]
                    if init is None or arr or t[init[0]].text == "{":
                        break
                    name = t[name_i].text
                    uses = fn.mentions(name, n.t1)
                    if len(uses) != 1 or declared[name] != 1 or not S.t0 <= uses[0] < S.t1:
                        break
                    u = uses[0]
                    if not self._call_arg(u):
                        break
                    o = self._arg_open(u)
                    if o is None or (call is not None and o != call):
                        break
                    call = o
                    words = [x.text for x in t[n.decl.a:n.decl.b]]
                    if "static" in words or "extern" in words:
                        self.refuse(k, "a static local")
                        break
                    if not self._scalar_local(k, n, ptr):
                        break
                    run.insert(0, (n, name, init, u))
                if len(run) < 2:
                    continue
                ES = self._eff(S.t0, S.t1)
                others = self._calls_in(S.t0, S.t1, skip={call})
                for m in range(len(run), 1, -1):
                    R = run[-m:]                                 # the m declarations right before the call
                    impure = sum(1 for _, _, init, _ in R if not pure(t, *init))
                    if impure + others > 1:
                        self.refuse(k, "two initialisers or arguments with calls: their order as arguments could differ "
                                       "from the declarations'")
                        continue
                    reads = set()
                    for _, _, init, _ in R:
                        reads |= self._eff(*init).r
                    if (ES.w - {x[1] for x in R}) & reads:
                        self.refuse(k, "the call statement writes what an initialiser reads")
                        continue
                    regs = [fn.region(n) for n, _, _, _ in R]
                    if any(r is None for r in regs):
                        self.refuse(k, "a declaration is not on lines of its own")
                        continue
                    edits = [(r[0], r[1] + 1, "") for r in regs] + [self._put(u, *init) for _, _, init, u in R]
                    self.add(k, fn.S(R[0][0]), "%s: %d locals used once as arguments of one call -> inlined there together"
                             % (", ".join(x[1] for x in R), m), edits)

    # ---- condternary: a flag set by if/else (or a ?: initialiser) and read once in the next if's condition --------
    # (ChatScheduler::scheduleChatEvent: `bool same; if( c ) same = A; else same = B; if( same && D )` ->
    # `if( ( c ? A : B ) && D )`)
    def condternaries(self):
        fn = self.fn
        t = fn.t
        k = "condternary"
        declared = fn.declared()
        for blk in fn.blocks():
            kids = blk.kids
            for j, n in enumerate(kids):
                if not n.decl or len(n.decl.decls) != 1:
                    continue
                name_i, ptr, init, ctor, arr = n.decl.decls[0]
                if ptr.strip() or arr or ctor is not None:
                    continue
                s = t[name_i].text
                words = [x.text for x in t[n.decl.a:n.decl.b]]
                if declared[s] != 1 or "static" in words or "extern" in words:
                    continue
                key = " ".join(w for w in words if w not in _QUAL)
                if init is not None:
                    tern = self._ternary(*self._unparen(*init))
                    if tern is None:
                        continue
                    (c, A, B), defs, after = tern, [n], j + 1
                else:
                    if j + 1 >= len(kids):
                        continue
                    f = kids[j + 1]
                    if f.kind != "if" or f.els is None:
                        continue
                    ta, ea = self._arm(f.then), self._arm(f.els)
                    if len(ta) != 1 or len(ea) != 1:
                        continue
                    pa, pb = self._plain_asgn(ta[0]), self._plain_asgn(ea[0])
                    if pa is None or pb is None or pa[0] != s or pb[0] != s or pa[3] is not None or pb[3] is not None:
                        continue
                    c, A, B = f.cond, pa[2], pb[2]
                    defs, after = [n, f], j + 2
                ms = [i for i in fn.mentions(s, name_i + 1) if not any(d.t0 <= i < d.t1 for d in defs)]
                if after >= len(kids):
                    continue
                U = kids[after]
                if len(ms) != 1 or not U.t0 <= ms[0] < U.t1:
                    self.refuse(k, "the flag is used more than once, or not in the next statement")
                    continue
                u = ms[0]
                if U.kind != "if" or not U.cond[0] <= u < U.cond[1]:
                    self.refuse(k, "the one use is not in the next if's condition")
                    continue
                if not self._truth_use(u):
                    self.refuse(k, "the flag is not read for its truth value")
                    continue
                if key != "bool" and not (self._test_expr(*A) and self._test_expr(*B)):
                    self.refuse(k, "not a bool, and its values are not tests (the conversion would change)")
                    continue
                if all(pure(t, *x) for x in (c, A, B)):
                    R = self._eff(c[0], c[1])
                    for x in (A, B):
                        e = self._eff(*x)
                        R.r |= e.r
                        R.rmem = R.rmem or e.rmem
                    why = self._changed(defs[-1].t1, u, R)
                    if why:
                        self.refuse(k, why)
                        continue
                elif self._before(U.cond[0], u):
                    self.refuse(k, "a call in the flag's value, and the condition evaluates something before the flag")
                    continue
                r = fn.region(defs[0], defs[-1])
                if r is None:
                    self.refuse(k, "the definition is not on lines of its own")
                    continue
                part = lambda x, lo: fn.tx(*x) if level(t, *x) > lo else fn.P(fn.tx(*x))
                tern = "%s ? %s : %s" % (part(c, 3), part(A, 2), part(B, 2))
                self.add(k, fn.S(n), "%s %s set by %s, read once in the next if -> ( c ? A : B ) in its condition"
                         % (key, s, "if/else" if len(defs) > 1 else "?:"),
                         [(r[0], r[1] + 1, ""), (t[u].s, t[u].e, fn.P(tern))])

    # ---- namedtemp: a constructor temporary as a call argument <-> a named local just before the statement ------------
    # (GuiPilotSummaryCtrl::load: `wrap->resize( Point2I( wrap->position.x, y ), newExtent );` ->
    # `Point2I position( wrap->position.x, y ); wrap->resize( position, newExtent );`)
    def _value_class(self, name):
        """A class whose temporary can be a named local with nothing else changing: a value class of the
        engine, or a class the headers define with no destructor."""
        if VALUE_CLASS.match(name):
            return True
        types = self.fn.types
        hit = types._class(name) if types is not None and name[:1].isupper() else None
        if hit is None:
            return False
        text, brace = hit[0], hit[1]
        return "~" not in text[brace:_brace_end(text, brace)]

    def _param_name(self, o, pos):
        """The name the callee's declaration gives its argument number pos (the call's `(` at o), or None."""
        fn = self.fn
        t = fn.t
        name = t[o - 1].text
        texts = []
        if t[o - 2].text in (".", "->") and fn.types is not None:
            a = o - 3                                    # the object chain: `wrap`, `a->b.c`
            while a - 2 > fn.body.t0 and t[a - 1].text in (".", "->") and t[a - 2].kind == "id":
                a -= 2
            ty = fn.type_of(a, o - 2)
            ty = _deref(ty) if ty and t[o - 2].text == "->" else ty
            seen = set()
            while ty and ty not in seen and len(seen) < 8:
                seen.add(ty)
                hit = fn.types._class(re.sub(r"<.*", "", ty).split("::")[-1])
                if hit is None:
                    break
                texts.append(hit[0][hit[1]:_brace_end(hit[0], hit[1])])
                ty = norm(hit[3][0]) if hit[3] else None
        elif t[o - 2].text not in ("::", ".", "->"):
            texts.append(fn.text[:fn.lo])
        for txt in texts:
            for m in re.finditer(r"\b%s\s*\(([^()]*)\)" % re.escape(name), _strip_comments(txt)):
                ps = [p.split("=")[0].strip() for p in m.group(1).split(",")]
                if pos < len(ps):
                    ids = re.findall(r"[A-Za-z_]\w*", ps[pos])
                    if len(ids) >= 2 and ids[-1] not in _BUILTIN_WORDS and ids[-1] not in _QUAL:
                        return ids[-1]
        return None

    def _fresh_name(self, want):
        used = {x.text for x in self.fn.t if x.kind == "id"} | set(self.fn.params)
        if want not in used and want not in _NOT_TYPE:
            return want
        for n in range(2, 10):
            if "%s%d" % (want, n) not in used:
                return "%s%d" % (want, n)
        return None

    def _temp_sites(self, k, amp, calls_ok=False):
        """The constructor temporaries `T( args )` of a value class standing as a whole call argument (amp: as
        `&T( args )`), in statements a local may be declared before: (S, the `&` or T token, T, `(`, `)`, the
        call's `(`).  Refuses the statements where naming the temporary moves an evaluation (calls_ok: leaves the
        other calls of the statement to the caller)."""
        fn = self.fn
        t = fn.t
        self._locals()
        for blk in fn.blocks():
            for S in blk.kids:
                if S.kind not in ("simple", "return") or S.decl:
                    continue
                if blk.parent is not None and blk.parent.kind == "switch":
                    continue                                     # a declaration among case labels
                for p in range(S.t0 + 1, S.t1 - 1):
                    if not (t[p].text == "(" and t[p - 1].kind == "id"):
                        continue
                    a = p - 2 if amp else p - 1                  # the argument's first token
                    if a - 1 < S.t0 or (amp and t[a].text != "&") or t[a - 1].text not in ("(", ","):
                        continue
                    ty = t[p - 1].text
                    if not self._value_class(ty):
                        continue
                    c = match_close(t, p)
                    o = self._arg_open(a)
                    if o is None or t[c + 1].text not in (")", ","):
                        continue
                    if fn.region(S) is None:
                        self.refuse(k, "the statement is not on lines of its own")
                        continue
                    rest = [i for i in range(S.t0, S.t1) if not a <= i <= c]
                    if not self._plain_rest(k, S, rest):
                        continue
                    if not calls_ok and any(self._calls_in(i, i + 1, skip={o}) for i in rest):
                        self.refuse(k, "another call in the statement: named, the temporary's arguments are evaluated "
                                       "before it")
                        continue
                    yield S, a, ty, p, c, o

    def _plain_rest(self, k, S, rest):
        """No increment and no assignment but the statement's own among the tokens rest of S; refuses why not."""
        t = self.fn.t
        top = {x[0] for x in top_ops(t, S.t0, S.t1 - 1) if x[1] in _ASSIGN}
        if any(t[i].text in ("++", "--") or (t[i].text in _ASSIGN and i not in top) for i in rest):
            self.refuse(k, "an increment or nested assignment in the statement")
            return False
        return True

    def _temp_name(self, o, a, ty):
        """A local's name for the temporary that is argument token a of the call at o: the callee's parameter's,
        else the type's, unique in the function."""
        t = self.fn.t
        pos = sum(1 for i in range(o + 1, a) if t[i].text == "," and self._arg_open(i + 1) == o)
        return self._fresh_name(self._param_name(o, pos) or ty.lower())

    def _once_locals(self, k, amp):
        """The locals `T name( args );` (amp: also `T name = T( args );`) of a value class whose one later mention
        (`&name` if amp) is a whole argument of a call in the next statement: (decl node, T, name, the args'
        token range, the use's first and last token, the call's `(`).  Refuses where in place the arguments would
        be evaluated otherwise."""
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        self._locals()
        for blk in fn.blocks():
            kids = blk.kids
            for j, n in enumerate(kids[:-1]):
                if not n.decl or len(n.decl.decls) != 1:
                    continue
                name_i, ptr, init, ctor, arr = n.decl.decls[0]
                if ptr.strip() or arr:
                    continue
                words = [x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL]
                if len(words) != 1 or not self._value_class(words[0]):
                    continue
                if ctor is None and amp and init is not None and t[init[0]].text == words[0] and \
                        init[0] + 1 < init[1] and t[init[0] + 1].text == "(" and match_close(t, init[0] + 1) == init[1] - 1:
                    ctor = (init[0] + 2, init[1] - 1)            # `T name = T( args );`
                    if ctor[1] <= ctor[0]:
                        ctor = None
                if ctor is None or ctor[1] <= ctor[0]:
                    continue
                if any(x.text in ("static", "extern") for x in t[n.decl.a:n.decl.b]):
                    continue
                name = t[name_i].text
                S = kids[j + 1]
                uses = fn.mentions(name, n.t1)
                if declared[name] != 1 or len(uses) != 1 or not S.t0 <= uses[0] < S.t1 or S.kind not in ("simple", "return"):
                    continue
                u = uses[0]
                a = u - 1 if amp else u
                if amp:
                    if t[a].text != "&":
                        continue                                 # namedtemp's, or no argument at all
                    if not (t[a - 1].text in ("(", ",") and t[u + 1].text in (")", ",") and self._arg_open(a) is not None):
                        self.refuse(k, "`&%s` is not a whole call argument" % name)
                        continue
                elif not self._call_arg(u):
                    self.refuse(k, "the local's one use is not a whole call argument")
                    continue
                o = self._arg_open(a)
                rest = [i for i in range(S.t0, S.t1) if not a <= i <= u]
                if not self._plain_rest(k, S, rest):
                    continue
                if not pure(t, *ctor):
                    if any(self._calls_in(i, i + 1, skip={o}) for i in rest):
                        self.refuse(k, "a call in the constructor's arguments and another in the statement")
                        continue
                elif any(self._calls_in(i, i + 1, skip={o}) for i in rest):
                    self.refuse(k, "a call in the statement could change what the constructor's arguments read "
                                   "(in place, they are evaluated with the other arguments)")
                    continue
                if fn.region(n) is None:
                    self.refuse(k, "the declaration is not on lines of its own")
                    continue
                yield n, words[0], name, ctor, a, u, o

    def namedtemps(self):
        fn = self.fn
        t = fn.t
        k = "namedtemp"
        for S, a, ty, p, c, o in self._temp_sites(k, False):
            name = self._temp_name(o, a, ty)
            if name is None:
                continue
            ind = fn.indent(S)
            decl = "%s%s %s%s;\n" % (ind, ty, name, fn.P(fn.tx(p + 1, c)) if c > p + 1 else "")
            if c == p + 1:
                decl = "%s%s %s;\n" % (ind, ty, name)
            ls = fn.lstart(fn.S(S))
            self.add(k, fn.S(S), "%s( .. ) as an argument of %s -> %s %s( .. ); declared before the statement"
                     % (ty, t[o - 1].text, ty, name), [(ls, ls, decl), (t[p - 1].s, t[c].e, name)])
        # every constructor temporary of one call named together (one site at a time above)
        by_call = OrderedDict()
        for S, a, ty, p, c, o in self._temp_sites(k, False, calls_ok=True):
            by_call.setdefault((S.t0, o), []).append((S, a, ty, p, c, o))
        for sites in by_call.values():
            if len(sites) < 2:
                continue
            S, o = sites[0][0], sites[0][5]
            inside = {i for _, a, _, _, c, _ in sites for i in range(a, c + 1)}
            if any(self._calls_in(i, i + 1, skip={o}) for i in range(S.t0, S.t1) if i not in inside) or \
                    any(not pure(t, p + 1, c) for _, a, _, p, c, _ in sites):
                # named, the temporaries' arguments are evaluated in declaration order before the call: only
                # arguments that call nothing keep their meaning whatever the order
                self.refuse(k, "naming every temporary of the call would move a call's evaluation")
                continue
            ind, ls, decls, edits, names = fn.indent(S), fn.lstart(fn.S(S)), "", [], []
            for _, a, ty, p, c, _ in sites:
                name = self._temp_name(o, a, ty)
                if name is None or name in names:
                    break
                names.append(name)
                decls += "%s%s %s%s;\n" % (ind, ty, name, fn.P(fn.tx(p + 1, c)) if c > p + 1 else "")
                edits.append((t[p - 1].s, t[c].e, name))
            else:
                self.add(k, fn.S(S), "all %d constructor temporaries of %s( .. ) named, declared before the statement (%s)"
                         % (len(sites), t[o - 1].text, ", ".join(names)), [(ls, ls, decls)] + edits)
        # the reverse: a local constructed from arguments, used once right after as a whole call argument
        for n, ty, name, ctor, a, u, o in self._once_locals(k, False):
            r = fn.region(n)
            tmp = "%s%s" % (ty, fn.P(fn.tx(*ctor)))
            self.add(k, fn.S(n), "%s %s( .. ); used once as an argument -> the temporary %s( .. ) in its place"
                     % (ty, name, ty), [(r[0], r[1] + 1, ""), (t[u].s, t[u].e, tmp)])
        self._namedtemp_group(k)

    def _namedtemp_feeder(self, n, S, declared):
        """A statement just before S that only builds one by-value argument of a call in S: `T name( args );` (a
        local used once, there) or `name = T( args );` (a local of type T whose next mention after S is a whole
        assignment to it, `name = ..` or `name.set( .. )`) -> (n, T, name, the args' token range, the use, the
        call's `(`) or None."""
        fn = self.fn
        t = fn.t
        if n.decl:
            if len(n.decl.decls) != 1:
                return None
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            words = [x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL]
            if ptr.strip() or arr or ctor is None or ctor[1] <= ctor[0] or len(words) != 1 or \
                    not self._value_class(words[0]) or any(x.text in ("static", "extern") for x in t[n.decl.a:n.decl.b]):
                return None
            ty, name = words[0], t[name_i].text
            if declared[name] != 1:
                return None
            uses = fn.mentions(name, n.t1)
            if len(uses) != 1 or not S.t0 <= uses[0] < S.t1:
                return None
        elif n.kind == "simple" and n.t1 - n.t0 >= 6 and t[n.t0].kind == "id" and t[n.t0 + 1].text == "=" and \
                t[n.t0 + 2].kind == "id" and t[n.t0 + 3].text == "(" and match_close(t, n.t0 + 3) == n.t1 - 2 and \
                t[n.t1 - 1].text == ";":
            name, ty = t[n.t0].text, t[n.t0 + 2].text
            ctor = (n.t0 + 4, n.t1 - 2)
            if ctor[1] <= ctor[0] or not self._value_class(ty) or name not in self._locals() or declared[name] != 1:
                return None
            vt = (fn.type_of_name(name, n.t0) or "").replace("const", "").strip()
            if vt != ty:
                return None
            uses = fn.mentions(name, n.t1, S.t1)
            if len(uses) != 1 or not S.t0 <= uses[0]:
                return None
            later = fn.mentions(name, S.t1)
            if later and not (t[later[0] + 1].text == "=" or
                              (t[later[0] + 1].text == "." and t[later[0] + 2].text == "set" and t[later[0] + 3].text == "(")):
                return None                              # the value is read again later: it must stay in the variable
            if later and t[later[0] + 1].text == "=" and fn.mentions(name, later[0] + 2, later[0] + 3):
                return None
        else:
            return None
        u = uses[0]
        if not self._call_arg(u) or fn.region(n) is None:
            return None
        if any(t[i].text in ("++", "--") or t[i].text in _ASSIGN for i in range(*ctor)):
            return None
        return n, ty, name, ctor, u, self._arg_open(u)

    def _namedtemp_group(self, k):
        """Two or more statements right before a call that each build one by-value argument of it (namedtemp's reverse
        for one; GuiPilotSummaryCtrl::load on 0ebea6c^: `newExtent = Point2I( .. ); Point2I newPosition( .. );
        wrap->resize( newPosition, newExtent );` -> `wrap->resize( Point2I( .. ), Point2I( .. ) );`, +57 exact) ->
        every one built in the call together.  In place, bcc32 evaluates the arguments right to left; the variant is
        made only when that order is the statements' order or the arguments read nothing a call could change (at
        most one of them calls anything, and the call's statement calls nothing else)."""
        fn = self.fn
        t = fn.t
        declared = fn.declared()
        self._locals()
        for blk in fn.blocks():
            kids = blk.kids
            for j, S in enumerate(kids):
                if S.kind not in ("simple", "return") or S.decl:
                    continue
                group, i = [], j - 1
                while i >= 0:
                    g = self._namedtemp_feeder(kids[i], S, declared)
                    if g is None:
                        break
                    group.insert(0, g)
                    i -= 1
                if len(group) < 2 or len({g[5] for g in group}) != 1 or len({g[4] for g in group}) != len(group):
                    continue
                o = group[0][5]
                uses = {g[4] for g in group}
                rest = [x for x in range(S.t0, S.t1) if x not in uses]
                if not self._plain_rest(k, S, rest):
                    continue
                if any(self._calls_in(x, x + 1, skip={o}) for x in rest):
                    self.refuse(k, "another call in the statement: built in place, the arguments are evaluated with it")
                    continue
                calling = [g for g in group if not pure(t, *g[3])]
                in_place = sorted(group, key=lambda g: -g[4])        # right to left
                if len(calling) > 1 or (calling and [g[0] for g in in_place] != [g[0] for g in group]):
                    self.refuse(k, "built in place, the arguments would be evaluated in another order around a call")
                    continue
                edits = []
                for n, ty, name, ctor, u, _ in group:
                    r = fn.region(n)
                    edits += [(r[0], r[1] + 1, ""), (t[u].s, t[u].e, "%s%s" % (ty, fn.P(fn.tx(*ctor))))]
                self.add(k, fn.S(group[0][0]), "%s: every by-value argument built by the statements before it (%s) as "
                         "a temporary in the call" % (t[o - 1].text, ", ".join(g[2] for g in group)), edits)

    # ---- addrtemp: a local whose one use is `&name` as a call argument <-> `&T( args )` in that argument ---------------
    # (HudMtrCommand::onRender: `Point2I textPosition( x, y ); surface->drawText_p( font, &textPosition, name );` ->
    # `surface->drawText_p( font, &Point2I( x, y ), name );`.  bcc32 5.02 takes a temporary's address with a warning;
    # the temporary is no named variable, so it is no register candidate of its own and the frame lays it out apart)
    def addrtemps(self):
        fn = self.fn
        t = fn.t
        k = "addrtemp"
        for n, ty, name, ctor, a, u, o in self._once_locals(k, True):
            r = fn.region(n)
            tmp = "&%s%s" % (ty, fn.P(fn.tx(*ctor)))
            self.add(k, fn.S(n), "%s %s( .. ); used once as &%s, an argument of %s -> &%s( .. ) in its place"
                     % (ty, name, name, t[o - 1].text, ty), [(r[0], r[1] + 1, ""), (t[a].s, t[u].e, tmp)])
        # the reverse: `&T( args )` as a whole call argument -> a local declared before the statement
        for S, a, ty, p, c, o in self._temp_sites(k, True):
            name = self._temp_name(o, a, ty)
            if name is None:
                continue
            ind = fn.indent(S)
            decl = "%s%s %s%s;\n" % (ind, ty, name, fn.P(fn.tx(p + 1, c)) if c > p + 1 else "")
            if c == p + 1:
                decl = "%s%s %s;\n" % (ind, ty, name)
            ls = fn.lstart(fn.S(S))
            self.add(k, fn.S(S), "&%s( .. ) as an argument of %s -> %s %s( .. ); declared before the statement, &%s"
                     % (ty, t[o - 1].text, ty, name, name), [(ls, ls, decl), (t[a].s, t[c].e, "&" + name)])

    # ---- retlocal: a same-file inline's `return T( args );` <-> `T r( args ); return r;` (ssChooseUnoccupiedDropPoint) --
    # The measured function is the caller: bcc32 5.02 has no named-return-value optimisation, so the named local is one
    # more object in every caller that expands the inline.  The edit is in the inline's body, above the function.
    _RETLOCAL_A = re.compile(r"\{\s*(return\s+(\w+)\s*\(([^;{}]*)\)\s*;)\s*\}")
    _RETLOCAL_B = re.compile(r"\{\s*((\w+)\s+(\w+)\s*\(([^;{}]*)\)\s*;\s*return\s+(\w+)\s*;)\s*\}")
    _INLINE_HEAD = re.compile(r"(?:^|[;}\s])((?:static\s+)?inline\s+(?:const\s+)?(\w+)\s+(\w+)\s*\(([^()]*)\)\s*(?:const\s*)?)\{", re.M)

    def retlocals(self):
        fn = self.fn
        t = fn.t
        k = "retlocal"
        called = {t[i].text for i in range(fn.body.t0, fn.body.t1 - 1)
                  if t[i].kind == "id" and t[i + 1].text == "(" and t[i - 1].text not in (".", "->", "::")}
        if not called:
            return
        text = fn.text
        pre = _strip_comments(text[:fn.lo])
        for m in self._INLINE_HEAD.finditer(pre):
            rty, name = m.group(2), m.group(3)
            if name not in called or name == fn.name:
                continue
            brace = m.end() - 1
            try:
                end = _brace_end(pre, brace)
            except (IndexError, ValueError):
                continue
            body = pre[brace:end]
            params = set(re.findall(r"[A-Za-z_]\w*", m.group(4)))
            a = self._RETLOCAL_A.fullmatch(body)
            b = self._RETLOCAL_B.fullmatch(body)
            if a and a.group(2) == rty:
                if not self._value_class(rty):
                    self.refuse(k, "the returned type is not a value class")
                    continue
                args = a.group(3).strip()
                var = next((v for v in ("r", "result", "value") if v not in params and
                            not re.search(r"\b%s\b" % v, args)), None)
                if var is None:
                    continue
                s, e = brace + a.start(1), brace + a.end(1)
                gap = text[brace + 1:s]
                sep = ("\n" + text[fn.lstart(s):s]) if "\n" in gap and not text[fn.lstart(s):s].strip() else " "
                new = "%s %s%s;%sreturn %s;" % (rty, var, fn.P(args) if args else "", sep, var)
                self.add(k, s, "inline %s: return %s( .. ); -> %s %s( .. ); return %s; (one more object in the caller)"
                         % (name, rty, rty, var, var), [(s, e, new)])
            elif b and b.group(2) == rty and b.group(3) == b.group(5):
                if not self._value_class(rty):
                    self.refuse(k, "the returned type is not a value class")
                    continue
                args = b.group(4).strip()
                s, e = brace + b.start(1), brace + b.end(1)
                new = "return %s%s;" % (rty, fn.P(args) if args else "()")
                self.add(k, s, "inline %s: %s %s( .. ); return %s; -> return %s( .. ); (one object fewer in the caller)"
                         % (name, rty, b.group(3), b.group(3), rty), [(s, e, new)])

    # ---- casesink: the work after a switch in a loop moved into the one arm that reaches it, and back -------------------
    # (OptionsDelegate::populateDisplayModeLists: `switch( id ) { case A: if( x ) continue; case B: case C: break; default:
    # continue; } WORK` -> `.. case B: case C: WORK break; }`: the work is then in a case arm, which bcc32 counts otherwise)
    def _names_in(self, a, b):
        """Names declared by statements and for-inits whose tokens lie in a..b."""
        fn = self.fn
        out = set()
        for n in fn.nodes:
            if a <= n.t0 < b:
                if n.decl:
                    out |= {fn.t[d[0]].text for d in n.decl.decls}
                if n.kind == "for":
                    fi = fn.for_init(n)
                    if fi:
                        out |= {fn.t[d[0]].text for d in fi.decls}
        return out

    def _switch_breaks(self, sw):
        """The `break`s that bind to switch sw (not inside a loop or switch of its own)."""
        out = []
        stack = [(k, False) for k in sw.body.kids]
        while stack:
            n, inner = stack.pop()
            if n.kind == "break" and not inner:
                out.append(n)
            deeper = inner or n.kind in ("for", "while", "do", "switch")
            for k in n.kids + [x for x in (n.then, n.els, n.body) if x is not None]:
                stack.append((k, deeper))
        return out

    def _leave_word(self, blk):
        """The jump that leaving the loop body or void function `blk` ends by: `continue`, `return`, or None."""
        ft = self.fn.falls_to(blk)
        if ft == "continue":
            return "continue"
        if ft == "end" and self.fn.void:
            return "return"
        return None

    def casesinks(self):
        fn = self.fn
        t = fn.t
        k = "casesink"
        for blk in fn.blocks():
            kids = blk.kids
            for j, sw in enumerate(kids):
                if sw.kind != "switch" or sw.body is None or sw.body.kind != "block":
                    continue
                word = self._leave_word(blk)
                if word is None:
                    continue
                arms = self._arms(sw)
                if not arms:
                    continue
                brks = self._switch_breaks(sw)
                if any(n.kind == "goto" for n in fn.nodes if sw.t0 <= n.t0 < sw.t1):
                    self.refuse(k, "a goto in the switch")
                    continue
                if j + 1 < len(kids):
                    self._case_sink(blk, j, sw, arms, brks, word)
                else:
                    self._case_lift(blk, sw, arms, brks, word)

    def _one_break(self, sw, brks):
        """The single break of the switch, a statement of its own block that ends its arm, else (None, why)."""
        kids = sw.body.kids
        if len(brks) != 1:
            return None, "not exactly one break leaves the switch (the work would be duplicated)"
        b = brks[0]
        if b.parent is not sw.body:
            return None, "the switch's break is inside a statement of its arm"
        i = kids.index(b)
        if i + 1 < len(kids) and kids[i + 1].kind != "label":
            return None, "statements follow the switch's break in its arm"
        last = kids[-1]
        if last is not b and last.kind not in ("continue", "return", "break"):
            return None, "the switch's last arm falls off its end"
        return b, None

    def _case_sink(self, blk, j, sw, arms, brks, word):
        fn = self.fn
        t = fn.t
        k = "casesink"
        work = blk.kids[j + 1:]
        if not any(lab.t0 < len(t) and t[lab.t0].text == "default" for labs, _ in arms for lab in labs):
            self.refuse(k, "no default: a value no label names reaches the work after the switch")
            return
        b, why = self._one_break(sw, brks)
        if b is None:
            self.refuse(k, why)
            return
        if any(n.kind == "label" for n in work):
            self.refuse(k, "a label in the work after the switch")
            return
        if self._binds(work, "break"):
            self.refuse(k, "the work has a break of its own, which would bind to the switch")
            return
        inner = self._names_in(sw.body.t0, sw.body.t1)
        used = {t[i].text for n in work for i in range(n.t0, n.t1) if t[i].kind == "id"}
        if inner & used:
            self.refuse(k, "a name the switch's arms declare is used in the work (%s)" % ", ".join(sorted(inner & used)))
            return
        kids = sw.body.kids
        after = [n for n in kids[kids.index(b) + 1:] if n.kind == "label"]
        top_decl = any(n.decl for n in work)
        wr = fn.region(work[0], work[-1])
        br = fn.region(b)
        if wr is None or br is None or fn.region(sw) is None:
            self.refuse(k, "the work, the switch or its break does not stand on lines of its own")
            return
        body = (fn.text[fn.lstart(fn.S(work[0])):wr[1]].split("\n"), len(fn.indent(work[0])))
        moved = fn.place(body, fn.indent(b)) + "\n"
        cut = (fn.lend(fn.E(sw)), wr[1], "")
        # the arms that leave: `default: continue;` (or a void function's `default: return;`) can go once the
        # switch is the last statement, where falling out of it does the same
        drops = []
        for labs, stmts in arms:
            if len(labs) == 1 and t[labs[0].t0].text == "default" and len(stmts) == 1 and \
                    fn.ntx(stmts[0]).replace(" ", "") == word + ";":
                pk = kids.index(labs[0])
                if pk == 0 or kids[pk - 1].kind in ("continue", "return", "break"):
                    r = fn.region(labs[0], stmts[0])
                    if r is not None:
                        drops.append((labs[0], (r[0], r[1] + 1, "")))
        forms = [([], after)]
        if drops:
            lab, edit = drops[0]
            forms.append(([edit], [n for n in after if n is not lab]))
        for extra, later in forms:
            if top_decl and later:
                self.refuse(k, "the work declares a local and a case label follows its arm (a jump past its initialisation)")
                continue
            self.add(k, fn.S(sw), "the work after the switch into the arm that breaks%s"
                     % (" (default: %s; dropped)" % word if extra else ""),
                     [(fn.lstart(fn.S(b)), fn.lstart(fn.S(b)), moved), cut] + extra)

    def _case_lift(self, blk, sw, arms, brks, word):
        fn = self.fn
        t = fn.t
        k = "casesink"
        b, why = self._one_break(sw, brks)
        if b is None:
            return
        kids = sw.body.kids
        i = kids.index(b)
        p = i
        while p > 0 and kids[p - 1].kind != "label":
            p -= 1
        work = kids[p:i]
        if not work:
            return
        if any(n.kind == "label" for n in work):
            return
        inner = self._names_in(sw.body.t0, work[0].t0)
        used = {t[x].text for n in work for x in range(n.t0, n.t1) if t[x].kind == "id"}
        if inner & used:
            self.refuse(k, "the arm's work uses a name declared earlier in the switch (%s)" % ", ".join(sorted(inner & used)))
            return
        declared = fn.declared()
        mine = self._names_in(work[0].t0, work[-1].t1)
        if any(declared[x] > 1 for x in mine):
            self.refuse(k, "a name the arm's work declares is declared elsewhere in the function too")
            return
        wr = fn.region(work[0], work[-1])
        sr = fn.region(sw)
        if wr is None or sr is None or fn.region(b) is None:
            self.refuse(k, "the arm's work, the switch or its break does not stand on lines of its own")
            return
        has_default = any(t[lab.t0].text == "default" for labs, _ in arms for lab in labs)
        body = (fn.text[wr[0]:wr[1]].split("\n"), len(fn.indent(work[0])))
        out = fn.place(body, fn.indent(sw))
        edits = [(wr[0], wr[1] + 1, ""), (sr[1], sr[1], "\n" + out)]
        if not has_default:
            # the values no label names skip the work: as they did when it was in the arm
            last = kids[-1]
            lr = fn.region(last)
            if lr is None:
                return
            lab_ind = fn.indent(next(n for n in kids if n.kind == "label"))
            st_ind = fn.indent(last) if last.kind != "label" else lab_ind + " " * fn.unit
            edits.append((lr[1], lr[1], "\n%sdefault:\n%s%s;" % (lab_ind, st_ind, word)))
        self.add(k, fn.S(sw), "the arm's work out of the switch, after it%s"
                 % ("" if has_default else " (default: %s; added)" % word), edits)

    # ---- getterlocal: a getter called in a ?:'s condition and again in its arm -> a pointer local ---------------------
    # (populateDisplayModeLists: `Int32 windowedId = canvas->getWindowedDevice() ? canvas->getWindowedDevice()->getDeviceId()
    # : 0;` -> `GFXDevice *windowedDevice = canvas->getWindowedDevice(); Int32 windowedId = windowedDevice ? ..`, and two
    # such statements as both locals first, then both ids: Tribes' initScreenTypeComboBoxes)
    def _getter(self, cname, m, seen=None):
        """The member function m() of class cname (or a base) declared with no parameters and a pointer result,
        -> (its result type, whether it is an inline whose body is `return member;`), or None when not in view."""
        types = self.fn.types
        if types is None or not cname:
            return None
        cname = norm(cname).rstrip("&*")
        seen = seen or set()
        if cname in seen:
            return None
        seen.add(cname)
        base = cname.split("<")[0].split("::")[-1]
        hit = types._class(base)
        if hit is None:
            td = types.local[1].get(base) or types.typedefs.get(base)
            return self._getter(norm(td), m, seen) if td and td != base else None
        text, brace, tparam, bases = hit[:4]
        body = _strip_comments(text[brace:_brace_end(text, brace)])
        g = re.search(r"(?:^|[;{}:\s])((?:const\s+)?[\w:]+(?:\s*<[^;{}()]*>)?\s*\*+)\s*%s\s*\(\s*(?:void\s*)?\)\s*(const\s*)?([;{])"
                      % re.escape(m), body)
        if g:
            ty = norm(g.group(1))
            plain = False
            if g.group(3) == "{":
                plain = bool(re.match(r"\{\s*return\s+(?:this\s*->\s*)?\w+\s*;\s*\}", body[g.end(3) - 1:]))
            return ty, plain
        for b in bases:
            r = self._getter(norm(b), m, seen)
            if r:
                return r
        return None

    def _getter_call(self, a, b):
        """t[a:b] is `x->m()` or `x.m()` (x a local or parameter): -> (x, m, the getter as _getter gives it), else None."""
        fn = self.fn
        t = fn.t
        if b - a != 5 or t[a].kind != "id" or t[a + 1].text not in ("->", ".") or t[a + 2].kind != "id" or \
                t[a + 3].text != "(" or t[a + 4].text != ")":
            return None
        ty = fn.type_of_name(t[a].text, a)
        if ty is None or (t[a + 1].text == "->") != ty.endswith("*"):
            return None
        g = self._getter(ty, t[a + 2].text)
        return (t[a].text, t[a + 2].text, g) if g else None

    def getteruses(self):
        """`T *p = x->getM();` and, opening the statement right after it, p's first use `p->f( .. )` -> that use
        written through the getter again, `x->getM()->f( .. )`, the local kept for the later ones: bcc32 shares the
        one load, into a scratch register, and copies it to the local's (`mov edx,[eax+0x158]; mov edi,edx`:
        LightMapHACKDL, 1.004).  Only a plain inline getter (`return member;`), and only where nothing lies between
        the two reads: the next statement's first token, or the first of an if's condition."""
        fn = self.fn
        t = fn.t
        k = "getteruse"
        declared = fn.declared()
        for n in fn.nodes:
            if not n.decl or n.parent is None or n.parent.kind != "block" or n.kind != "simple" or len(n.decl.decls) != 1:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            name = t[name_i].text
            if arr or ctor or init is None or declared[name] != 1 or name in fn.params:
                continue
            g = self._getter_call(init[0], init[1])
            if g is None:
                continue
            later = [i for i in fn.mentions(name) if i >= n.t1]
            if len(later) < 2:
                continue                                    # one use: onceuse's
            if not g[2][1]:
                self.refuse(k, "the getter is not a plain inline member read")
                continue
            kids = n.parent.kids
            j = kids.index(n)
            st = kids[j + 1] if j + 1 < len(kids) else None
            first = None
            if st is not None and st.kind == "simple" and not st.decl:
                first = st.t0
            elif st is not None and st.kind == "if" and st.cond:
                first = st.cond[0]
            u = later[0]
            if first is None or u != first or t[u + 1].text != "->":
                self.refuse(k, "the local's first use does not open the next statement")
                continue
            et = fn.tx(*init)
            self.add(k, t[u].s, "%s = %s; %s->.. -> %s->.. in the next statement, the local kept for the later uses"
                     % (name, et[:40], name, et[:40]), [(t[u].s, t[u].e, et)])

    def _boolness(self, a, b):
        """t[a:b] read as a truth value of a declared type -> "bool", "Bool" (the engine's int: zero or anything) or
        None: a local, a parameter or a member chain of that type, or a call of a member function declared to
        return it."""
        fn = self.fn
        t = fn.t
        if b <= a:
            return None
        if t[b - 1].text == ")":
            m, cls = self._pred_call(a, b, inline=False)
            r = self._method(cls, m) if m is not None else None
            return norm(r[0]) if r else None
        if t[a].kind != "id" or top_ops(t, a, b):
            return None
        ty = fn.type_of(a, b) if fn.types is not None else (fn.type_of_name(t[a].text, a) if b == a + 1 else None)
        ty = norm(ty).rstrip("&") if ty else None
        return ty if ty in ("bool", "Bool") else None

    def boolcmps(self):
        """One operand of an if's or while's condition (of its && / ||) as a comparison with the literal, and back:
        `!e` <-> `e == false`, and for a `bool` `e` <-> `e == true`.  e is a bool local, parameter or member, or a
        call of a member function declared to return bool.  The value is the same; the code is not: `flag == true`
        compares with 1 where `flag` tests (`cmp bl,1` against `test bl,bl`: HazeTriCache::emitFan, 1.004), and a
        call's result compared with false changes what the scratch registers hold after it
        (TerrainRender::renderFullMip: `if(pTxCache->setTexture(..) == false)`)."""
        fn = self.fn
        t = fn.t
        k = "boolcmp"
        for st in fn.nodes:
            if st.kind not in ("if", "while") or not st.cond or st.cond[1] <= st.cond[0]:
                continue
            a, b = st.cond
            ops = top_ops(t, a, b)
            if any(o[2] < 3 for o in ops):
                continue                                   # an assignment, a ?: or a comma at the top
            cuts = [o[0] for o in ops if o[2] in (3, 4)]
            for x0, x1 in zip([a] + [c + 1 for c in cuts], cuts + [b]):
                inner = [o for o in ops if x0 <= o[0] < x1]
                if not inner:
                    if t[x0].text == "!":
                        if self._boolness(x0 + 1, x1):
                            e = fn.tx(x0 + 1, x1)
                            self.add(k, t[x0].s, "!%s -> %s == false" % (e[:40], e[:40]),
                                     [(t[x0].s, t[x0 + 1].s, ""), (t[x1 - 1].e, t[x1 - 1].e, " == false")])
                    elif self._boolness(x0, x1) == "bool":
                        e = fn.tx(x0, x1)
                        self.add(k, t[x0].s, "%s -> %s == true" % (e[:40], e[:40]), [(t[x1 - 1].e, t[x1 - 1].e, " == true")])
                    continue
                if len(inner) != 1 or inner[0][1] != "==" or inner[0][0] != x1 - 2 or t[x1 - 1].text not in ("false", "true"):
                    continue
                kind = self._boolness(x0, x1 - 2)
                if kind is None:
                    self.refuse(k, "the compared operand is not a bool in view")
                    continue
                e = fn.tx(x0, x1 - 2)
                if t[x1 - 1].text == "false":
                    self.add(k, t[x0].s, "%s == false -> !%s" % (e[:40], e[:40]),
                             [(t[x0].s, t[x0].s, "!"), (t[x1 - 3].e, t[x1 - 1].e, "")])
                elif kind == "bool":
                    self.add(k, t[x0].s, "%s == true -> %s" % (e[:40], e[:40]), [(t[x1 - 3].e, t[x1 - 1].e, "")])
                else:
                    self.refuse(k, "`== true` on a Bool is a comparison with 1")

    def deaddefs(self):
        """A scalar or pointer parameter the function's own block reads for the last time in a statement that is not
        its last -> `T unused = x;` before each of the three statements that follow: a definition nothing reads
        emits no code and still counts as a use (a PHANTOM entry of `alloc --table`), so x is alive past the local
        it was copied to, cannot share that local's register and stays in its stack home (`mov [ebp-4],edx` ..
        `mov ebx,[ebp-4]`: ITRLightMapManager::repack, 1.004, `Int32 count = last - first + 1;` after the loop
        that copies `first` to its counter).  The name and the expression are the tool's: a hit says where the
        original has a local it never reads (a count kept for a check), the twin says what it computed."""
        fn = self.fn
        t = fn.t
        k = "deaddef"
        kids = fn.body.kids
        taken = None
        for name, ty in fn.params.items():
            if not ty or not (ty.endswith("*") or ty in SCALARS):
                continue
            uses = [i for i in fn.mentions(name) if fn.body.t0 <= i < fn.body.t1]
            if not uses:
                continue
            st = self._kid_of(fn.body, uses[-1])
            if st is None:
                continue
            j = kids.index(st)
            if j + 1 >= len(kids):
                self.refuse(k, "the parameter's last read is in the function's last statement")
                continue
            if taken is None:
                taken = self._names_taken(self._member_names())
            new = next(x for x in ("unused", "unused2", "unused3", "unusedParam") if x not in taken)
            for nx in kids[j + 1:j + 4]:
                if nx.kind in ("return", "break", "continue", "goto") and nx is not kids[j + 1]:
                    break
                at = fn.lstart(fn.S(nx))
                if fn.text[at:fn.S(nx)].strip():
                    continue                                # the statement does not open its line
                text = "%s%s = %s;" % (re.sub(r"\s*(\*+)$", r" \1", ty) if ty.endswith("*") else ty + " ", new, name)
                self.add(k, fn.S(nx), "%s before line %d: %s read once more, by a definition nothing reads (the "
                         "name and the expression are the tool's)" % (text, fn.line(fn.S(nx)), name),
                         [(at, at, fn.indent(nx) + text + "\n")])

    def _getter_sites(self, blk):
        """[(statement, whole-?: range, getter text, occurrences [(s, e)], (x, m, (type, plain)))] for the statements
        of blk that initialise a local or assign a name from `G ? .. G-> .. : ..` (G a getter call)."""
        fn = self.fn
        t = fn.t
        out = []
        for n in blk.kids:
            rng = None
            if n.decl and len(n.decl.decls) == 1 and n.decl.decls[0][2] is not None:
                rng = n.decl.decls[0][2]
            elif n.kind == "simple" and not n.decl and n.t1 - n.t0 > 3 and t[n.t0].kind == "id" and t[n.t0 + 1].text == "=":
                rng = (n.t0 + 2, n.t1 - 1)
            if rng is None:
                continue
            tern = self._ternary(*self._unparen(*rng))
            if tern is None:
                continue
            c, A, B = tern
            c = self._unparen(*c)
            got = self._getter_call(*c)
            if got is None:
                continue
            key = [x.text for x in t[c[0]:c[1]]]
            occ = [c]
            for lo, hi in (A, B):
                for i in range(lo, hi - 4):
                    if [x.text for x in t[i:i + 5]] == key and (i == lo or t[i - 1].text not in (".", "->", "::")):
                        occ.append((i, i + 5))
            if len(occ) < 2 or not any(o[1] < len(t) and t[o[1]].text in ("->", ".") for o in occ[1:]):
                continue
            out.append((n, tern, fn.tx(*c), occ, got))
        return out

    def _getter_name(self, m, taken):
        stem = m[3:] if m.startswith("get") and len(m) > 3 and m[3].isupper() else m
        name = stem[0].lower() + stem[1:]
        return None if name in taken or name in _NOT_TYPE else name

    def _plain_calls(self, a, b, local_types):
        """Whether every call in t[a:b] is a plain-read inline getter (`x->m()`, x a local of known type)."""
        fn = self.fn
        t = fn.t
        for i in range(a, b):
            if t[i].text != "(" or i == 0 or t[i - 1].kind != "id":
                continue
            if i >= 3 and t[i - 2].text in ("->", ".") and t[i - 3].kind == "id" and i + 1 < b and t[i + 1].text == ")":
                x = t[i - 3].text
                ty = local_types.get(x) or fn.type_of_name(x, i)
                g = self._getter(ty, t[i - 1].text) if ty else None
                if g and g[1]:
                    continue
            return False
        return True

    def getterlocals(self):
        fn = self.fn
        t = fn.t
        taken = set(fn.declared()) | {x.text for i, x in enumerate(t) if x.kind == "id" and
                                      not (i and t[i - 1].text in (".", "->", "::"))}
        if fn.cls and fn.types is not None:
            r = fn.types.members(fn.cls)
            if r:
                taken |= set(r[0])
        for blk in fn.blocks():
            if blk.parent is not None and blk.parent.kind == "switch":
                continue                     # a declaration among case labels: a later label would bypass it
            sites = self._getter_sites(blk)
            made = []
            for n, tern, gtext, occ, (x, m, (ty, plain)) in sites:
                kind = "getterlocal" if plain else "getterlocalunsafe"
                name = self._getter_name(m, taken | {y[0] for y in made})
                reg = fn.region(n)
                if name is None:
                    self.refuse(kind, "a local named after the getter would clash")
                    continue
                if reg is None:
                    self.refuse(kind, "the statement is not on lines of its own")
                    continue
                decl = "%s%s %s%s = %s;\n" % (fn.indent(n), ty.rstrip("*"), "*" * (len(ty) - len(ty.rstrip("*"))), name, gtext)
                uses = [(t[s].s, t[e - 1].e, name) for s, e in occ]
                self.add(kind, fn.S(n), "%s called %d times in a ?: -> %s %s = %s; once%s"
                         % (gtext, len(occ), ty, name, gtext, "" if plain else " (the getter is not a plain inline member read: check it)"),
                         [(reg[0], reg[0], decl)] + uses)
                made.append((name, n, decl, uses, plain, ty))
            # two such statements in a row: both locals first, then both uses (Tribes' winDev / fsDev)
            for (n1, s1, d1, u1, p1, ty1), (n2, s2, d2, u2, p2, ty2) in zip(made, made[1:]):
                kids = blk.kids
                if kids.index(s2) != kids.index(s1) + 1:
                    continue
                # the second getter's read moves before the first statement: safe when every call there is a plain read
                safe = p1 and p2 and self._plain_calls(s1.t0, s1.t1, {n1: ty1})
                kind = "getterlocal" if safe else "getterlocalunsafe"
                reg = fn.region(s1)
                d2b = fn.indent(s1) + d2.lstrip()
                self.add(kind, fn.S(s1), "two getters in ?:s -> %s and %s declared first, then both uses%s"
                         % (n1, n2, "" if safe else " (the second read moves past calls: check them)"),
                         [(reg[0], reg[0], d1 + d2b)] + u1 + u2)

    # ---- readlocal: a member or element read named as a local just before its statement ----------------------------
    # (the scratch-register round, reference/BCC32-ALLOCATOR.md: a value read straight into a statement is a temporary
    # that takes the round's next register; a local is a candidate the colouring gives EAX.  HudMtrChatRecieve::
    # processEvent `Int32 message; message = static_cast<..>( event )->message;`, the turret's `UInt8 mask = teamMask;`,
    # HudMtrSelectPopUp::onAdd `Int32 size = m_preferenceRowExtent[ 0 ].y; ..extent.set( size, size );`.  The reverse,
    # a local read once put back in place, is onceuse's.)
    READLOCAL_CAP = 24

    def _cast_chain(self, i, hi):
        """t[i:] is `static_cast< T >( e )` followed by `->m` / `.m` / `[ k ]` steps: -> (end, type of the whole), or
        None.  The type is the cast's, walked through the members as Fn.type_of walks them."""
        fn = self.fn
        t = fn.t
        if t[i].text not in _CASTS or i + 1 >= hi or t[i + 1].text != "<":
            return None
        c = template_close(t, i + 1, hi)
        if c is None or c + 1 >= hi or t[c + 1].text != "(":
            return None
        d = match_close(t, c + 1, hi)
        ty = norm(fn.tx(i + 2, c))
        j = d + 1
        steps = 0
        while j < hi and ty is not None:
            if t[j].text in (".", "->") and j + 1 < hi and t[j + 1].kind == "id":
                if j + 2 < hi and t[j + 2].text == "(":
                    return None
                ty = _deref(ty) if t[j].text == "->" else (None if ty.endswith("*") else ty)
                r = fn.types.members(ty) if ty and fn.types is not None else None
                ty = r[0].get(t[j + 1].text) if r else None
                j += 2
                steps += 1
            elif t[j].text == "[":
                e = match_close(t, j, hi)
                ty = _deref(ty)
                j = e + 1
                steps += 1
            else:
                break
        return (j, ty.rstrip("&") if ty else None) if steps else None

    def _member_names(self):
        fn = self.fn
        if fn.cls and fn.types is not None:
            r = fn.types.members(fn.cls)
            if r:
                return set(r[0])
        return set()

    def _read_chain(self, i, hi, members):
        """A read of memory starting at token i: a member or element chain (`a->b`, `x.y[ k ].z`), a cast's member
        (`static_cast<T *>( e )->m`) or a bare member of the class -> (end, type or None), else None."""
        fn = self.fn
        t = fn.t
        if t[i].kind != "id" or (i and t[i - 1].text in (".", "->", "::")):
            return None
        if t[i].text in _CASTS:
            return self._cast_chain(i, hi)
        if t[i].text in _NOT_TYPE and t[i].text != "this":
            return None
        e = fn.chain_end(i, hi)
        if e is None or e > hi:
            return None
        if e == i + 1:
            # a bare name: a member of the class, not a local or parameter
            x = t[i].text
            if x not in members or fn.declared()[x] or x in fn.params:
                return None
        if any(t[j].text == "(" for j in range(i, e)) or (e < len(t) and t[e].text in ("(", "::")):
            return None
        return e, fn.type_of(i, e)

    def _names_taken(self, members):
        """Names a new local must not take: the function's declarations and parameters and every name the body uses
        as a variable (a class member the body uses bare among them; one it does not use may be shadowed, as
        processEvent's `message` is; a member after `->` or `.` is no clash)."""
        fn = self.fn
        t = fn.t
        return set(fn.declared()) | set(fn.params) | {
            x.text for i, x in enumerate(t[fn.body.t0:fn.body.t1], fn.body.t0)
            if x.kind == "id" and not (t[i - 1].text in (".", "->", "::"))}

    def _read_name(self, last, taken):
        """A local's name for a read of member `last`: the member's own (without `m_`), else its last word
        (`teamMask` -> `mask`); None when both are taken."""
        stem = re.sub(r"^m_", "", last)
        words = [stem[0].lower() + stem[1:] if stem else stem]
        parts = re.findall(r"[A-Z][a-z0-9]*", stem)
        if parts:
            words.append(parts[-1].lower())
        for w in words:
            if w and w not in taken and w not in _NOT_TYPE and w not in SCALARS and w not in _BUILTIN_WORDS:
                return w
        return None

    def _other_effects(self, a, b, i, e, chain=None):
        """Something in t[a:b] outside t[i:e] (and outside the calls whose argument list holds it) that could run
        before the read or change what it reads: another call, an increment, an assignment, &&, || or ?.  `chain`:
        the end of the postfix chain t[i:e] begins; a call of that chain after e whose arguments call nothing runs
        after it (its object is t[i:e]'s value)."""
        t = self.fn.t
        for k in range(a, b):
            if i <= k < e:
                continue
            x = t[k].text
            if x in ("++", "--", "&&", "||", "?") or (x in _ASSIGN and x != "=") or x in ("new", "delete"):
                return "an increment, a compound store or a decision in the statement"
            if x == "(" and self._is_call(k):
                c = match_close(t, k)
                if k < i and e <= c:
                    continue
                if chain and e <= k < chain and not any(t[j].text == "(" and self._is_call(j) for j in range(k + 1, c)):
                    continue
                return "another call in the statement (bcc32 evaluates arguments right to left)"
        return None

    def _readlocal_sites(self, members):
        """[(statement, [(i, e)] the read's occurrences, type, what)] in source order."""
        fn = self.fn
        t = fn.t
        out = []
        for st in fn.nodes:
            if st.parent is None or st.parent.kind != "block" or st.kind not in ("simple", "return", "if"):
                continue
            if st.kind == "simple" and not st.decl:
                eq = next((k for k, op, lv in top_ops(t, st.t0, st.t1 - 1) if op == "="), None)
                if eq is not None:
                    lhs = t[st.t0:eq]
                    through = any(x.text in ("->", ".", "[") for x in lhs) or \
                        (eq == st.t0 + 1 and t[st.t0].text in members and not fn.declared()[t[st.t0].text])
                    r = self._read_chain(eq + 1, st.t1 - 1, members)
                    if through and r and r[0] == st.t1 - 1:
                        out.append((st, [(eq + 1, r[0])], r[1], "a store's right side"))
            if st.kind == "if":
                a, b = st.cond
                ops = [(k, op) for k, op, lv in top_ops(t, a, b) if op in _CMP]
                if len(ops) == 1:
                    k = ops[0][0]
                    for lo, hi in ((a, k), (k + 1, b)):
                        r = self._read_chain(lo, hi, members)
                        if r and r[0] == hi:
                            out.append((st, [(lo, hi)], r[1], "a compared operand"))
            # call arguments: whole arguments that are reads; the same read twice in one call is one site
            a, b = (st.cond if st.kind == "if" else (st.t0, st.t1))
            calls = {}
            for i in range(a, b):
                if t[i - 1].text not in ("(", ","):
                    continue
                r = self._read_chain(i, b, members)
                if not r or r[0] >= b or t[r[0]].text not in (")", ","):
                    continue
                if not self._call_arg_range(i, r[0]):
                    continue
                open_ = self._arg_open_of(i)
                calls.setdefault((open_, fn.tx(i, r[0])), []).append((i, r[0], r[1]))
            for (open_, txt), occ in sorted(calls.items(), key=lambda x: x[1][0][0]):
                if len(occ) == 2:
                    out.append((st, [(i, e) for i, e, _ in occ], occ[0][2], "both arguments of a call"))
                    continue
                for i, e, ty in occ:
                    out.append((st, [(i, e)], ty, "a call's argument"))
        out.sort(key=lambda s: (s[1][0][0], len(s[1])))
        return out

    def _arg_open_of(self, i):
        t = self.fn.t
        d = 0
        for k in range(i - 1, self.fn.body.t0, -1):
            if t[k].text in (")", "]"):
                d += 1
            elif t[k].text in ("(", "["):
                if d == 0:
                    return k
                d -= 1
        return None

    def readlocals(self):
        fn = self.fn
        t = fn.t
        k = "readlocal"
        members = self._member_names()
        taken = self._names_taken(members)
        sites = self._readlocal_sites(members)
        if len(sites) > self.READLOCAL_CAP:
            self.refuse(k, "past the first %d sites of the function (source order)" % self.READLOCAL_CAP)
        for st, occ, ty, what in sites[:self.READLOCAL_CAP]:
            i, e = occ[0]
            if st.kind == "if" and st.parent is not None and st.parent.kind == "if":
                self.refuse(k, "an else-if: the local cannot stand before it")
                continue
            lo, hi = (st.cond if st.kind == "if" else (st.t0, st.t1))
            why = self._other_effects(lo, hi, i, max(x[1] for x in occ))
            if why is None and self._before(lo, i):
                why = "something before it in the statement is evaluated first or decides"
            if why:
                self.refuse(k, why)
                continue
            if ty is None:
                self.refuse(k, "the member's type is not in view")
                continue
            if not (ty.endswith("*") or ty in SCALARS):
                self.refuse(k, "not a scalar or a pointer")
                continue
            last = t[e - 1].text if t[e - 1].kind == "id" else None
            if last is None:
                # an element `a[ k ]`: named after the array
                j = e - 1
                while j > i and t[j].text != "[":
                    j -= 1
                last = t[j - 1].text if t[j - 1].kind == "id" else None
            reg = fn.region(st)
            if reg is None:
                self.refuse(k, "the statement is not on lines of its own")
                continue
            cst = "const " if ty.endswith("*") and t[i].text not in _CASTS and self._const_member(i, e) else ""
            if not cst and ty.endswith("*") and t[e - 1].text == "]" and t[i].kind == "id" and i + 1 < e and \
                    t[i + 1].text == "[" and fn.const_decl(t[i].text):
                cst = "const "              # an element of `static const char *names[ 4 ]` (buildMapObjectList)
            base = ty.rstrip("*")
            stars = "*" * (len(ty) - len(base))
            ind = fn.indent(st)
            rtxt = fn.tx(i, e)
            # a local of the member's name and type declared earlier and not mentioned from here on: assigned again
            # (onAdd's second `size = m_preferenceRowExtent[ 1 ].y;`)
            again = self._read_name(last, set()) if last else None
            if again and fn.declared()[again] == 1 and norm(fn.type_of_name(again, st.t0) or "") == norm(cst + ty) and \
                    not any(m >= st.t0 for m in fn.mentions(again)):
                self.add(k, t[i].s, "%s -> %s = .. just before, the earlier local of that name assigned again (%s)"
                         % (rtxt[:40], again, what),
                         [(reg[0], reg[0], "%s%s = %s;\n" % (ind, again, rtxt))] + [(t[a].s, t[b - 1].e, again) for a, b in occ])
                continue
            name = self._read_name(last, taken) if last else None
            if name is None:
                self.refuse(k, "a local named after the member would clash")
                continue
            in_switch = st.parent.parent is not None and st.parent.parent.kind == "switch"
            if in_switch:
                # directly among case labels: declared, then assigned (a later label may not jump past an initialiser)
                decl = "%s%s%s %s%s;\n%s%s = %s;\n" % (ind, cst, base, stars, name, ind, name, rtxt)
            else:
                decl = "%s%s%s %s%s = %s;\n" % (ind, cst, base, stars, name, rtxt)
            self.add(k, t[i].s, "%s -> %s%s %s%s%s just before (%s)" % (
                rtxt[:40], cst, base, stars, name, "; %s = .." % name if in_switch else " = ..", what),
                [(reg[0], reg[0], decl)] + [(t[a].s, t[b - 1].e, name) for a, b in occ])
        self._readlocal_callobjects(k, members, taken)

    # ---- chainsplit: a call chain split at an intermediate result, and joined back -------------------------------------
    # (OptionsDelegate::applySelectedResolution: `GuiTextList *list = (..)->getContentTextList(); const char *selected =
    # list->getSelectedText();`; the turret's `NodeInstance *head = shape->getNode( .. ); componentTransform =
    # head->fpTransform;`.  The intermediate is a local of the callee's declared result type: a call more or less
    # between two scratch requests moves the round.)
    def _method(self, cname, m, seen=None):
        """The declared result of member function m of class cname (or a base) -> (type as the file can write it,
        whether it is a reference), or None when it is not in view or overloaded with other results."""
        types = self.fn.types
        if types is None or not cname:
            return None
        cname = norm(cname).rstrip("&*")
        seen = seen or set()
        if cname in seen:
            return None
        seen.add(cname)
        base = cname.split("<")[0].split("::")[-1]
        hit = types._class(base)
        if hit is None:
            td = types.local[1].get(base) or types.typedefs.get(base)
            return self._method(norm(td), m, seen) if td and td != base else None
        text, brace, tparam, bases = hit[:4]
        ns = hit[4] if len(hit) > 4 else ""
        body = _strip_comments(text[brace:_brace_end(text, brace)])
        found = set()
        for g in re.finditer(r"(?:^|[;{}:\s])((?:const\s+)?[\w:]+(?:\s*<[^;{}()]*>)?\s*[*&]*)\s*\b%s\s*\(" % re.escape(m), body):
            ty = norm(g.group(1))
            if ty in ("return", "else", "new", "delete") or ty.endswith(("::", ".")):
                continue
            found.add(ty)
            # norm drops const: calllocal declares the local from this, `const char *` for getString
            self._result_const = g.group(1).lstrip().startswith("const") and ty.endswith("*")
        if len(found) > 1:
            return None
        if found:
            ty = found.pop()
            word = re.sub(r"[*&\s]", "", ty).split("<")[0]
            if "::" not in word and re.search(r"\b(?:class|struct|union|enum)\s+%s\b|\btypedef\b[^;]*\b%s\s*;"
                                              % (re.escape(word), re.escape(word)), body):
                # a type declared inside the class: written with the class's (and its namespace's) name
                ty = "%s%s::%s" % (ns + "::" if ns and "::" not in cname else "", cname, ty)
            return ty, ty.endswith("&")
        for b in bases:
            r = self._method(norm(b), m, seen)
            if r:
                return r
        return None

    def _postfix(self, p, hi):
        """The postfix expression starting at token p (a name, `this`, a parenthesised expression or a C++ cast,
        then calls, member accesses and subscripts) -> (end, [(the `)` of each call followed by `->`/`.`, the
        callee's name token)]), or None."""
        t = self.fn.t
        x = t[p].text
        if x == "(":
            j = match_close(t, p, hi) + 1
        elif x in _CASTS and p + 1 < hi and t[p + 1].text == "<":
            c = template_close(t, p + 1, hi)
            if c is None or c + 1 >= hi or t[c + 1].text != "(":
                return None
            j = match_close(t, c + 1, hi) + 1
        elif t[p].kind == "id" and x not in _NOT_TYPE or x == "this":
            j = p + 1
            while j + 1 < hi and t[j].text == "::" and t[j + 1].kind == "id":
                j += 2
        else:
            return None
        splits = []
        while j < hi:
            y = t[j].text
            if y == "(":
                c = match_close(t, j, hi)
                callee = j - 1 if t[j - 1].kind == "id" else None
                if c + 1 < hi and t[c + 1].text in ("->", ".") and callee is not None:
                    splits.append((c, callee))
                j = c + 1
            elif y in ("->", ".") and j + 1 < hi and t[j + 1].kind == "id":
                j += 2
            elif y == "[":
                j = match_close(t, j, hi) + 1
            else:
                break
        return j, splits

    def _etype(self, a, b):
        """The type of the expression t[a:b]: a member chain, `this`, a parenthesised C cast, a C++ cast, a call
        of a member function whose declaration is in view; None otherwise."""
        fn = self.fn
        t = fn.t
        if a >= b:
            return None
        if t[a].text == "(" and match_close(t, a, b) == b - 1:
            if t[a + 1].text == "(":
                c = match_close(t, a + 1, b)
                if is_cast(t, a + 1, c):
                    return norm(fn.tx(a + 2, c))
            return self._etype(a + 1, b - 1)
        if t[a].text in _CASTS and t[a + 1].text == "<":
            c = template_close(t, a + 1, b)
            if c is not None and c + 1 < b and t[c + 1].text == "(" and match_close(t, c + 1, b) == b - 1:
                return norm(fn.tx(a + 2, c))
            return None
        if t[b - 1].text == ")":
            # a call: find its `(`
            d, o = 0, None
            for j in range(b - 1, a - 1, -1):
                if t[j].text == ")":
                    d += 1
                elif t[j].text == "(":
                    d -= 1
                    if d == 0:
                        o = j
                        break
            if o is None or not self._is_call(o) or t[o - 1].kind != "id":
                return None
            r = self._call_result(a, o)
            return r[0] if r and not r[1] else None
        if fn.chain_end(a, b) == b:
            return fn.type_of(a, b)
        return None

    def _call_result(self, a, o):
        """The declared result of the call whose `(` is t[o], its callee t[a:o] (`x->m`, `x.m` or a bare member
        function m): -> (type, reference) or None."""
        fn = self.fn
        t = fn.t
        m = t[o - 1].text
        if o - 1 == a:
            return self._method(fn.cls, m) if fn.cls else None
        sep = t[o - 2].text
        if sep == "::" and o - 3 >= a and t[o - 3].kind == "id" and all(
                t[j].kind == "id" or t[j].text == "::" for j in range(a, o - 1)):
            return self._method(fn.tx(a, o - 2), m)       # a static member: `SimGame::get()`
        if sep not in ("->", "."):
            return None
        ot = self._etype(a, o - 2)
        if ot is None:
            return None
        ot = ot.rstrip("&")
        if (sep == "->") != ot.endswith("*"):
            return None
        return self._method(ot.rstrip("*") if sep == "->" else ot, m)

    def _call_name(self, m, ty, taken):
        """The intermediate's name: the callee's without `get` (`getContentTextList` -> `contentTextList`), else
        the type's (`NodeInstance` -> `nodeInstance`), else None."""
        stem = m[3:] if m.startswith("get") and len(m) > 3 and m[3].isupper() else m
        word = re.findall(r"\w+", ty.split("<")[0])
        for w in [stem] + ([word[-1]] if word else []):
            name = w[0].lower() + w[1:] if w else w
            if name and name not in taken and name not in _NOT_TYPE and name not in SCALARS and name not in _BUILTIN_WORDS:
                return name
        return None

    def chainsplits(self):
        fn = self.fn
        t = fn.t
        k = "chainsplit"
        taken = self._names_taken(self._member_names())
        n_sites = 0
        for st in fn.nodes:
            if st.parent is None or st.parent.kind != "block" or st.kind not in ("simple", "return", "if"):
                continue
            if st.kind == "if" and st.parent.kind == "if":
                continue
            lo, hi = (st.cond if st.kind == "if" else (st.t0, st.t1))
            p = lo
            while p < hi:
                if not (t[p].kind == "id" or t[p].text == "(") or (p and t[p - 1].text in (".", "->", "::")) \
                        or (t[p].text == "(" and p and self._is_call(p)):
                    p += 1
                    continue
                got = self._postfix(p, hi)
                if got is None or got[0] <= p + 1:
                    p += 1
                    continue
                end, splits = got
                for c, callee in splits:
                    n_sites += 1
                    if n_sites > self.READLOCAL_CAP:
                        self.refuse(k, "past the first %d sites of the function (source order)" % self.READLOCAL_CAP)
                        return
                    self._split_at(st, lo, hi, p, c, callee, taken, end)
                p += 1
        self._chain_joins()

    def _split_at(self, st, lo, hi, p, c, callee, taken, end):
        fn = self.fn
        t = fn.t
        k = "chainsplit"
        why = self._other_effects(lo, hi, p, c + 1, end)
        if why is None and self._before(lo, p):
            why = "something before it in the statement is evaluated first or decides"
        if why:
            self.refuse(k, why)
            return
        r = self._call_result(p, callee + 1)
        if r is None:
            self.refuse(k, "the callee's declaration is not in view")
            return
        ty, ref = r
        if ref or not ty.endswith("*"):
            self.refuse(k, "the intermediate is not a pointer (a reference or an object)")
            return
        if (t[c + 1].text == "->") != ty.endswith("*"):
            return
        name = self._call_name(t[callee].text, ty, taken)
        if name is None:
            self.refuse(k, "a local named after the callee would clash")
            return
        if st.parent.parent is not None and st.parent.parent.kind == "switch":
            self.refuse(k, "a declaration directly among case labels")
            return
        reg = fn.region(st)
        if reg is None:
            self.refuse(k, "the statement is not on lines of its own")
            return
        base = ty.rstrip("*")
        decl = "%s%s %s%s = %s;\n" % (fn.indent(st), base, "*" * (len(ty) - len(base)), name, fn.tx(p, c + 1))
        self.add(k, t[p].s, "%s->.. -> %s *%s = ..; then %s->.. (split at %s())" % (
            fn.tx(p, c + 1)[:40], base, name, name, t[callee].text),
            [(reg[0], reg[0], decl), (t[p].s, t[c].e, name)])

    def _chain_joins(self):
        """The reverse: `T *x = <call chain>;` and x's one use, in the next statement, followed by `->` or `.`:
        the chain in its place."""
        fn = self.fn
        t = fn.t
        k = "chainsplit"
        declared = fn.declared()
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block":
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or arr or "*" not in ptr or "&" in ptr:
                continue
            a, b = init
            got = self._postfix(a, b)
            if got is None or got[0] != b or t[b - 1].text != ")":
                continue
            # the chain ends in a call
            d, o = 0, None
            for j in range(b - 1, a - 1, -1):
                if t[j].text == ")":
                    d += 1
                elif t[j].text == "(":
                    d -= 1
                    if d == 0:
                        o = j
                        break
            if o is None or not self._is_call(o):
                continue
            name = t[name_i].text
            uses = [i for i in fn.mentions(name) if i >= n.t1]
            if len(uses) != 1 or declared[name] != 1:
                continue
            u = uses[0]
            if t[u + 1].text not in ("->", "."):
                continue
            kids = n.parent.kids
            st = self._kid_of(n.parent, u)
            if st is None or kids.index(st) != kids.index(n) + 1 or st.kind not in ("simple", "return", "if"):
                self.refuse(k, "join: the one use is not in the next statement")
                continue
            lo, hi = st.cond if st.kind == "if" else (st.t0, st.t1)
            if st.kind == "if" and not (st.cond[0] <= u < st.cond[1]):
                self.refuse(k, "join: the use is inside the if's branch")
                continue
            chain = self._postfix(u, hi)
            if self._before(lo, u) or self._other_effects(lo, hi, u, u + 1, chain[0] if chain else None):
                self.refuse(k, "join: something in the statement is evaluated before the use")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "join: the declaration is not on its own lines")
                continue
            self.add(k, fn.S(n), "T *%s = <call chain>; %s->.. -> the chain in place (joined)" % (name, name),
                     [(reg[0], reg[1] + 1, ""), (t[u].s, t[u].e, fn.tx(a, b))])
            # the split moved one call back: `T *x = ( (C *) e )->f( .. ); x->g()` -> `C *c = (C *) e; c->f( .. )->g()`
            # (the object of the last call a cast, so its type is written there: ProfileDelegate::onMessage's combo)
            if t[o - 1].kind == "id" and o >= a + 3 and t[o - 2].text == "->":
                obj = (a, o - 2)
                cty = self._cast_type(*obj)
                if cty and cty.endswith("*"):
                    taken = self._names_taken(self._member_names())
                    nm2 = self._call_name("", cty, taken | {name})
                    if nm2 is None:
                        self.refuse(k, "move the split: a local named after the cast's type would clash")
                        continue
                    base = cty.rstrip("*").rstrip()
                    self.add(k, fn.S(n), "T *%s = (C *) e->%s( .. ); %s->.. -> C *%s = (C *) e; %s->%s( .. )->.. "
                             "(the split moved back to the cast)" % (name, t[o - 1].text, name, nm2, nm2, t[o - 1].text),
                             [(reg[0], reg[1] + 1, "%s%s *%s = %s;\n" % (fn.indent(n), base, nm2, self._strip_parens(*obj))),
                              (t[u].s, t[u].e, "%s->%s" % (nm2, fn.tx(o - 1, b)))])

    def _strip_parens(self, a, b):
        """The text of tokens a..b without one pair of parentheses around the whole."""
        t = self.fn.t
        if t[a].text == "(" and match_close(t, a) == b - 1:
            return self.fn.tx(a + 1, b - 1)
        return self.fn.tx(a, b)

    def _cast_type(self, a, b):
        """`static_cast<T *>( e )`, `dynamic_cast<..>`, `reinterpret_cast<..>`, `( (T *) e )` or `(T *) e` over tokens
        a..b -> the type text ("T *"), else None."""
        t = self.fn.t
        if t[a].text == "(" and match_close(t, a) == b - 1:
            a, b = a + 1, b - 1
        if t[a].text in ("static_cast", "dynamic_cast", "reinterpret_cast", "const_cast") and t[a + 1].text == "<":
            d, j = 0, a + 1
            while j < b:
                d += t[j].text == "<"
                d -= t[j].text == ">"
                if d == 0:
                    break
                j += 1
            if j + 1 < b and t[j + 1].text == "(" and match_close(t, j + 1) == b - 1:
                return " ".join(x.text for x in t[a + 2:j]).replace(" *", " *").strip()
            return None
        if t[a].text == "(":
            c = match_close(t, a)
            inner = [x.text for x in t[a + 1:c]]
            if inner and inner[-1] == "*" and all(re.match(r"\w+$|\*$|::$", x) for x in inner) and c + 1 < b:
                return " ".join(inner)
        return None

    # ---- ctorargs, declswap, accessortemp (2026-12-02, the week's matches) ---------------------------------------
    def _single_decls(self, blk):
        """blk's kids that declare one variable: [(node, name, (name token, ptr, init, ctor, arr))]."""
        t = self.fn.t
        out = []
        for n in blk.kids:
            if n.decl and len(n.decl.decls) == 1:
                out.append((n, t[n.decl.decls[0][0]].text, n.decl.decls[0]))
        return out

    def _args(self, a, b):
        """Top-level comma-separated argument ranges of tokens a..b."""
        t = self.fn.t
        out, s, d = [], a, 0
        for i in range(a, b):
            x = t[i].text
            if x in "([{":
                d += 1
            elif x in ")]}":
                d -= 1
            elif x == "," and d == 0:
                out.append((s, i))
                s = i + 1
        if s < b:
            out.append((s, b))
        return out

    def ctorargses(self):
        """`float x = f(); float y = g(); Point2F p( x, y );` (x and y declared just before, used only there) ->
        `Point2F p( f(), g() );`.  bcc32 evaluates arguments right to left, so the initialisers' order is kept only
        when they are declared last argument first, or when none calls anything."""
        fn = self.fn
        t = fn.t
        k = "ctorargs"
        declared = fn.declared()
        for blk in fn.blocks():
            kids = blk.kids
            for j, n in enumerate(kids):
                if not n.decl or len(n.decl.decls) != 1 or n.decl.decls[0][3] is None:
                    continue
                args = self._args(*n.decl.decls[0][3])
                pos = {t[a].text: p for p, (a, b) in enumerate(args) if b == a + 1 and t[a].kind == "id"}
                run = []
                for m in reversed(kids[:j]):
                    if not m.decl or len(m.decl.decls) != 1:
                        break
                    d = m.decl.decls[0]
                    nm = t[d[0]].text
                    if nm not in pos or d[2] is None or d[4] or "&" in d[1] or "*" in d[1]:
                        break
                    run.insert(0, (m, nm, d))
                if len(run) < 2:
                    continue
                bad = None
                for m, nm, d in run:
                    base = [x.text for x in t[m.decl.a:m.decl.b] if x.text not in _QUAL]
                    if not base or not all(w in SCALARS for w in base) or set(base) & _NARROW:
                        bad = "a local of a class, narrow or bool type (its conversion would move)"
                    if declared[nm] != 1 or [i for i in fn.mentions(nm) if i >= m.t1] != [args[pos[nm]][0]]:
                        bad = bad or "a local is used elsewhere too"
                    if idents(t, *d[2]) & {x[1] for x in run}:
                        bad = bad or "an initialiser reads another of the locals"
                ps = [pos[nm] for _, nm, _ in run]
                if not bad and ps != sorted(ps, reverse=True) and not all(pure(t, *d[2]) for _, _, d in run):
                    bad = "the initialisers call something and the arguments are evaluated in the other order"
                regs = [fn.region(m) for m, _, _ in run]
                if not bad and any(r is None for r in regs):
                    bad = "a declaration is not on its own lines"
                if bad:
                    self.refuse(k, bad)
                    continue
                edits = [(r[0], r[1] + 1, "") for r in regs]
                for m, nm, d in run:
                    a = args[pos[nm]][0]
                    edits.append((t[a].s, t[a].e, fn.tx(*d[2])))
                self.add(k, fn.S(run[0][0]), "T x = f(); T y = g(); C p( x, y ); -> C p( f(), g() ); (%s)"
                         % ", ".join(nm for _, nm, _ in run), edits)

    def declswaps(self):
        """Two adjacent declarations in any block swapped, when neither initialiser reads the other's variable and
        at most one of them calls anything or reads memory (one with no initialiser: `Int32 n = atoi( .. );
        PlayerRep *rep;` <-> `PlayerRep *rep; Int32 n = atoi( .. );`).  `decl` swaps the top run only, both pure."""
        fn = self.fn
        t = fn.t
        k = "declswap"
        for blk in fn.blocks():
            if blk is fn.body:
                top = 0
                while top < len(blk.kids) and blk.kids[top].decl:
                    top += 1
            else:
                top = 0
            kids = blk.kids
            for i in range(len(kids) - 1):
                x, y = kids[i], kids[i + 1]
                if not x.decl or not y.decl:
                    continue
                if blk is fn.body and i + 1 < top and all(pure(t, *(d[2] or d[3])) for m in (x, y) for d in m.decl.decls
                                                          if (d[2] or d[3])):
                    continue                                        # decl's own swap
                nx = {t[d[0]].text for d in x.decl.decls}
                ny = {t[d[0]].text for d in y.decl.decls}
                rngs = [(m, d[2] or d[3]) for m in (x, y) for d in m.decl.decls if (d[2] or d[3])]
                if any(idents(t, *r) & (ny if m is x else nx) for m, r in rngs):
                    self.refuse(k, "an initialiser reads the other declaration's variable")
                    continue
                impure = [m for m, r in rngs if not pure(t, *r)]
                if len({id(m) for m in impure}) > 1 or (impure and len({id(m) for m, _ in rngs}) > 1
                                                        and not all(pure(t, *r) or m is impure[0] for m, r in rngs)):
                    self.refuse(k, "both initialisers call something or read memory (their order would change)")
                    continue
                if any(t[d[0] + 1].text == "(" or (d[3] is not None) for m in (x, y) for d in m.decl.decls
                       if not self._scalar_or_ptr(m, d)):
                    self.refuse(k, "an object with a constructor (its construction order would change)")
                    continue
                rx, ry = fn.region(x), fn.region(y)
                if rx is None or ry is None:
                    self.refuse(k, "a declaration is not on its own lines")
                    continue
                self.add(k, fn.S(x), "swap declarations %s, %s" % (",".join(sorted(nx)), ",".join(sorted(ny))),
                         [(rx[0], rx[1], fn.text[ry[0]:ry[1]]), (ry[0], ry[1], fn.text[rx[0]:rx[1]])])

    # ---- declmove (2026-12-02: loadPlaceholderSlotBitmaps matched from its declarations' order) ------------------
    def _declmove_runs(self):
        """Runs of consecutive local declaration statements at one block level, each statement on lines of its own
        and nothing but blank lines between them: [(block, [statements])].  The function's top block first (a run
        of two declarators or more), then every other block's runs of three or more.  static/extern/typedef end a
        run."""
        fn = self.fn
        t = fn.t
        out = []
        blocks = [fn.body] + [b for b in fn.blocks() if b is not fn.body]
        for blk in blocks:
            run = []
            runs = []
            prev_end = None
            for n in blk.kids:
                ok = bool(n.decl) and not any(t[i].text in ("static", "extern", "typedef") for i in range(n.t0, n.decl.b))
                r = fn.region(n) if ok else None
                if r is None or (run and fn.text[prev_end:r[0]].strip()):
                    if run:
                        runs.append(run)
                    run = []
                if r is None:
                    prev_end = None
                    continue
                run.append(n)
                prev_end = r[1]
            if run:
                runs.append(run)
            need = 2 if blk is fn.body else 3
            for run in runs:
                if sum(len(n.decl.decls) for n in run) >= need:
                    out.append((blk, run))
        return out

    def _declarators(self, n):
        """n's declarators as [(statement, index, first token, last token + 1, name)]: the tokens from the
        pointer marks before the name to the end of the initialiser, constructor or array."""
        t = self.fn.t
        out = []
        ds = n.decl.decls
        for k, d in enumerate(ds):
            a = self._decl_start(n, k)
            b = (self._decl_start(n, k + 1) - 1) if k + 1 < len(ds) else n.t1 - 1
            out.append((n, k, a, b, t[d[0]].text))
        return out

    def _decl_start(self, n, k):
        t = self.fn.t
        d = n.decl.decls[k]
        a = d[0]
        while t[a - 1].text in ("*", "&", "const"):
            a -= 1
        return a

    def _declmove_pieces(self, pieces):
        """The lines of declarators in this order: consecutive pieces of one statement are written as that statement
        wrote them (all of it in order: its own lines, comments kept), others one per line `T x = e;`."""
        fn = self.fn
        t = fn.t
        lines = []
        g = 0
        while g < len(pieces):
            h = g + 1
            while h < len(pieces) and pieces[h][0] is pieces[g][0] and pieces[h][1] > pieces[h - 1][1]:
                h += 1
            grp = pieces[g:h]
            n = grp[0][0]
            r = fn.region(n)
            if len(grp) == len(n.decl.decls):
                lines.append(fn.text[r[0]:r[1]])
            else:
                head = fn.text[fn.S(n):t[self._decl_start(n, 0)].s]
                body = ", ".join(fn.text[t[a].s:t[b - 1].e] for _, _, a, b, _ in grp)
                tail = ""
                if any(k == len(n.decl.decls) - 1 for _, k, _, _, _ in grp):
                    tail = fn.text[fn.E(n):r[1]]          # the statement's trailing comment goes with its last declarator
                lines.append(fn.indent(n) + head + body + ";" + tail)
            g = h
        return "\n".join(lines)

    def declmoves(self):
        """One declaration of a run moved to each other place of the run (initialisers kept): the frame's slot order
        and the scratch-register round follow declaration order (GuiCompList::loadPlaceholderSlotBitmaps).  A list
        `T a, b, c;` is split into its declarators; those of one statement that stay together are written as before.
        Bounded for a run of more than 8: moves by up to 4 places, to the run's two ends, and to beside a
        declaration of the same type.  Refused across a declaration whose initialiser reads the moved one or that
        the moved one's reads, when both call something, and for an object with a constructor (declswap's rule)."""
        fn = self.fn
        t = fn.t
        k = "declmove"
        for blk, run in self._declmove_runs():
            if blk.parent is not None and blk.parent.kind == "switch":
                self.refuse(k, "a declaration directly in a switch")
                continue
            pcs = [p for n in run for p in self._declarators(n)]
            n_ = len(pcs)
            info = []
            for n, j, a, b, name in pcs:
                d = n.decl.decls[j]
                rng = d[2] or d[3]
                reads = idents(t, a, b) - {name}
                ctor = not self._scalar_or_ptr(n, d) and (t[d[0] + 1].text == "(" or d[3] is not None)
                info.append((name, reads, bool(rng) and not pure(t, *rng), ctor,
                             norm(fn.tx(n.decl.a, n.decl.b) + d[1])))
            r0, r1 = fn.region(run[0]), fn.region(run[-1])
            for i in range(n_):
                targets = range(n_)
                if n_ > 8:
                    # beside q (before or after it): q's index once i is taken out, and one more
                    beside = {q - (q > i) + dq for q in range(n_) if q != i and info[q][4] == info[i][4]
                              for dq in (0, 1)}
                    targets = sorted({q for q in range(n_) if abs(q - i) <= 4} | {0, n_ - 1} |
                                     {q for q in beside if 0 <= q < n_})
                for j in targets:
                    if j == i:
                        continue
                    crossed = range(i + 1, j + 1) if j > i else range(j, i)
                    nm, rd, imp, ctor, _ = info[i]
                    bad = None
                    for q in crossed:
                        qn, qrd, qimp, qctor, _ = info[q]
                        if nm in qrd or qn in rd:
                            bad = "an initialiser reads the other declaration's variable"
                        elif imp and qimp:
                            bad = "both initialisers call something or read memory (their order would change)"
                        elif ctor or qctor:
                            bad = "an object with a constructor (its construction order would change)"
                        if bad:
                            break
                    if bad:
                        self.refuse(k, bad)
                        continue
                    order = list(range(n_))
                    order.pop(i)
                    order.insert(j, i)
                    new = self._declmove_pieces([pcs[q] for q in order])
                    if new == fn.text[r0[0]:r1[1]]:
                        continue
                    where = ("to the run's start" if j == 0 else "to the run's end" if j == n_ - 1 else
                             "after %s" % info[order[j - 1]][0])
                    self.add(k, fn.S(pcs[i][0]), "move declaration %s %s (%+d)" % (nm, where, j - i),
                             [(r0[0], r1[1], new)])

    def _scalar_or_ptr(self, m, d):
        t = self.fn.t
        if "*" in d[1] and "&" not in d[1]:
            return True
        base = [x.text for x in t[m.decl.a:m.decl.b] if x.text not in _QUAL]
        return bool(base) and all(w in SCALARS for w in base)

    def _accessor_of(self, cname, member, seen=None):
        """An inline member function of class cname (or a base) with no parameters whose body is `return member;` ->
        its name, or None."""
        types = self.fn.types
        if types is None or not cname:
            return None
        cname = norm(cname).rstrip("&* ")
        seen = seen or set()
        if cname in seen:
            return None
        seen.add(cname)
        base = cname.split("<")[0].split("::")[-1]
        hit = types._class(base)
        if hit is None:
            return None
        text, brace, tparam, bases = hit[:4]
        body = _strip_comments(text[brace:_brace_end(text, brace)])
        g = re.search(r"(\w+)\s*\(\s*(?:void\s*)?\)\s*(?:const\s*)?\{\s*return\s+(?:this\s*->\s*)?%s\s*;\s*\}"
                      % re.escape(member), body)
        if g and g.group(1) not in ("if", "while", "for", "switch", "return"):
            return g.group(1)
        for b in bases:
            r = self._accessor_of(norm(b), member, seen)
            if r:
                return r
        return None

    def accessortemps(self):
        """`T *c = (T *) f(); .. c->member ..` (c used once, in the next statement, nothing evaluated before it there)
        -> `( (T *) f() )->getMember()` when T has an inline accessor returning that member: the reverse of naming."""
        fn = self.fn
        t = fn.t
        k = "accessortemp"
        declared = fn.declared()
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block":
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or arr or "*" not in ptr or "&" in ptr:
                continue
            name = t[name_i].text
            uses = [i for i in fn.mentions(name) if i >= n.t1]
            if len(uses) != 1 or declared[name] != 1:
                continue
            u = uses[0]
            if t[u + 1].text != "->" or t[u + 2].kind != "id" or t[u + 3].text == "(" or t[u + 3].text in _ASSIGN \
                    or t[u + 3].text in ("++", "--") or t[u - 1].text in ("&", "++", "--"):
                continue
            cname = " ".join(x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL)
            acc = self._accessor_of(cname, t[u + 2].text)
            if acc is None:
                self.refuse(k, "no inline accessor returning the member in view")
                continue
            kids = n.parent.kids
            st = self._kid_of(n.parent, u)
            if st is None or kids.index(st) != kids.index(n) + 1 or st.kind not in ("simple", "return", "if"):
                self.refuse(k, "the one use is not in the next statement")
                continue
            lo = st.cond[0] if st.kind == "if" else st.t0
            if st.kind == "if" and not (st.cond[0] <= u < st.cond[1]):
                self.refuse(k, "the use is inside the if's branch")
                continue
            if not pure(t, *init) and self._before(lo, u):
                self.refuse(k, "something in the statement is evaluated before the use")
                continue
            reg = fn.region(n)
            if reg is None:
                self.refuse(k, "the declaration is not on its own lines")
                continue
            it = fn.tx(*init)
            obj = it if (t[init[0]].text == "(" and match_close(t, init[0]) == init[1] - 1) or \
                (init[1] - init[0] == 1) else "( %s )" % it
            self.add(k, fn.S(n), "T *%s = e; %s->%s -> ( e )->%s()" % (name, name, t[u + 2].text, acc),
                     [(reg[0], reg[1] + 1, ""), (t[u].s, t[u + 2].e, "%s->%s()" % (obj, acc))])

    # ---- ctorinit: leading member stores of a constructor <-> its member-initialiser list; the list's order ----------
    # (`X::X() : history( 5 ) { maxHistory = 0; historyPos = -1; ..` <-> `X::X() : maxHistory( 0 ), historyPos( -1 ),
    # history( 5 ) { ..`.  Only scalar and pointer members, a constant or a parameter; the list in the class's
    # declaration order when the class is in view, else appended.)
    def _ctor_list(self):
        """(the parameter list's `)`, the body's `{`, [(member, value start, value end, first token, last token)] of
        the initialiser list) of a constructor, else None."""
        fn = self.fn
        t = fn.t
        if not fn.cls or fn.name != fn.cls:
            return None
        p = next(i for i, x in enumerate(t) if x.text == "(")
        c = match_close(t, p)
        b = fn.body.t0
        items = []
        if c + 1 < b:
            if t[c + 1].text != ":":
                return None
            i = c + 2
            while i < b:
                j = i
                while j < b and t[j].text not in ("(",):
                    j += 1
                if j >= b:
                    return None
                e = match_close(t, j, b)
                items.append((fn.tx(i, j), j + 1, e, i, e))
                i = e + 1
                if i < b and t[i].text == ",":
                    i += 1
        return c, b, items

    def _ctor_value(self, a, b):
        """t[a:b] is a constant (a literal, maybe negated; true, false, NULL) or one parameter."""
        t = self.fn.t
        txt = [x.text for x in t[a:b]]
        if len(txt) == 1 and (t[a].kind in ("num", "chr") or txt[0] in ("true", "false", "NULL") or txt[0] in self.fn.params):
            return True
        return len(txt) == 2 and txt[0] == "-" and t[a + 1].kind == "num"

    def _own_members(self):
        """(own data members in declaration order, {member: type}) of the constructor's class, or None."""
        fn = self.fn
        if fn.types is None:
            return None
        r = fn.types.members(fn.cls)
        hit = fn.types._class(fn.cls)
        if not r or hit is None:
            return None
        inherited = set()
        for b in hit[3]:
            rb = fn.types.members(norm(b))
            if rb:
                inherited |= set(rb[0])
        return [m for m in r[1] if m not in inherited], r[0]

    def ctorinits(self):
        fn = self.fn
        t = fn.t
        k = "ctorinit"
        cl = self._ctor_list()
        if cl is None:
            return
        c, b, items = cl
        own = self._own_members()
        if own is None:
            self.refuse(k, "the class's members are not in view")
            return
        order, types = own
        pos = {m: n for n, m in enumerate(order)}
        listed = {m for m, *_ in items}
        bases = [it for it in items if it[0] not in pos]

        def written(entries):
            """The list as text, in declaration order when every member is known, base initialisers first."""
            mem = [e for e in entries if e[0] in pos]
            mem.sort(key=lambda e: pos[e[0]])
            return ", ".join("%s( %s )" % (m, v) for m, v in [(e[0], e[1]) for e in bases] + [(e[0], e[1]) for e in mem])

        def scalar(m):
            ty = types.get(m)
            return ty is not None and (ty.endswith("*") or ty in SCALARS)

        head_e = t[c].e
        head_b = t[b].s
        sep = fn.text[head_e:head_b]
        brace_nl = "\n" in sep
        # body -> list: the leading run of `member = value;`
        run = []
        for n in fn.body.kids:
            if n.kind != "simple" or n.decl or n.t1 - n.t0 < 4 or t[n.t0 + 1].text != "=" or t[n.t1 - 1].text != ";":
                break
            m = t[n.t0].text
            if m not in pos or m in fn.declared() or m in listed or any(m == r[0] for r in run):
                break
            if not scalar(m):
                self.refuse(k, "a member that is not a scalar or a pointer")
                break
            if not self._ctor_value(n.t0 + 2, n.t1 - 1):
                self.refuse(k, "a store's value is not a constant or a parameter")
                break
            run.append((m, fn.tx(n.t0 + 2, n.t1 - 1), n))
        if run:
            reg = fn.region(run[0][2], run[-1][2])
            if reg is None:
                self.refuse(k, "the stores are not on lines of their own")
            else:
                entries = [(m, fn.tx(v0, v1)) for m, v0, v1, _, _ in items] + [(m, v) for m, v, _ in run]
                edits = [(head_e, t[items[-1][4]].e if items else head_e, " : " + written(entries))]
                edits.append((reg[0] - 1 if fn.text[reg[0] - 1] == "\n" else reg[0], reg[1], ""))
                self.add(k, fn.S(run[0][2]), "%s = %s; .. at the body's top -> the initialiser list" % (run[0][0], run[0][1]),
                         edits)
        # list -> body: the scalar members initialised with a constant or a parameter, as the first statements
        movable = [it for it in items if it[0] in pos and scalar(it[0]) and self._ctor_value(it[1], it[2])]
        if movable and any(t[q].text == it[0] for it in movable for r in items if r not in movable
                           for q in range(r[1], r[2])):
            self.refuse(k, "an initialiser left in the list reads a member moved to the body")
            movable = []
        if movable:
            rest = [it for it in items if it not in movable]
            new = (" : " + ", ".join("%s( %s )" % (m, fn.tx(v0, v1)) for m, v0, v1, _, _ in rest)) if rest else ""
            first = fn.body.kids[0] if fn.body.kids else None
            ind = fn.indent(first) if first is not None and fn.region(first) else " " * fn.unit
            stores = "".join("%s%s = %s;\n" % (ind, m, fn.tx(v0, v1)) for m, v0, v1, _, _ in movable)
            at = fn.lend(t[b].s) + 1
            self.add(k, t[movable[0][3]].s, "%s( %s ) in the initialiser list -> %s = ..; at the body's top"
                     % (movable[0][0], fn.tx(movable[0][1], movable[0][2]), movable[0][0]),
                     [(head_e, t[items[-1][4]].e, new), (at, at, stores)])
        elif items and any(it[0] in pos for it in items):
            self.refuse(k, "no initialiser of a scalar member with a constant or a parameter")
        # the list's order: declaration order, when it is not
        if len(items) > 1 and all(it[0] in pos or it in bases for it in items):
            now = [it[0] for it in items]
            want = written([(m, fn.tx(v0, v1)) for m, v0, v1, _, _ in items])
            if want != ", ".join("%s( %s )" % (m, fn.tx(v0, v1)) for m, v0, v1, _, _ in items):
                self.add(k, t[items[0][3]].s, "the initialiser list in the class's declaration order (%s ..)" % now[0],
                         [(t[items[0][3]].s, t[items[-1][4]].e, want)])

    # ---- deadreturn: an unreachable `return K;` after the function's last return, added and removed --------------
    # (`return (true); return (false);`: bcc32 emits the second.)
    def deadreturns(self):
        fn = self.fn
        t = fn.t
        k = "deadreturn"
        kids = fn.body.kids
        if fn.void or not kids or kids[-1].kind != "return":
            return
        last = kids[-1]
        if len(kids) >= 2 and kids[-2].kind == "return":
            r = fn.region(last)
            if r is not None:
                self.add(k, fn.S(last), "return ..; %s -> the dead second return dropped" % fn.ntx(last),
                         [(r[0] - 1, r[1], "")])
            return
        r = fn.region(last)
        if r is None:
            self.refuse(k, "the return is not on its own lines")
            return
        val = fn.tx(last.t0 + 1, last.t1 - 1)
        bare = val.strip("() ")
        other = {"true": "false", "false": "true"}.get(bare)
        if other is None:
            other = "0"
        if bare == other:
            return
        new = val.replace(bare, other) if bare in ("true", "false") else other
        gap = fn.text[t[last.t0].e:t[last.t0 + 1].s] or " "
        self.add(k, fn.S(last), "%s -> then a dead return %s" % (fn.ntx(last), new),
                 [(r[1], r[1], "\n%sreturn%s%s;" % (fn.indent(last), gap, new))])

    # ---- zeroinit: `T x;` <-> `T x = 0;` for a scalar local assigned before it is read ------------------------------
    _ZERO = {"0", "0.0f", "0.0", "0.0F", "NULL", "false", "0L", "0.f"}

    def _assigned_first(self, n, name):
        """After declaration n, x's first mention is `x = e;` as a statement of the same block (nothing reads it
        before; e does not mention it)."""
        fn = self.fn
        t = fn.t
        blk = n.parent
        later = [m for m in fn.mentions(name) if m >= n.t1]
        if not later:
            return False
        u = later[0]
        st = self._kid_of(blk, u)
        if st is None or st.kind != "simple" or st.decl or st.t0 != u or t[u + 1].text != "=":
            return False
        return not any(st.t0 < m < st.t1 for m in later[1:])

    def zeroinits(self):
        fn = self.fn
        t = fn.t
        k = "zeroinit"
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block":
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if ctor or arr:
                continue
            name = t[name_i].text
            ty = norm(fn.tx(n.decl.a, n.decl.b) + " " + ptr)
            if not (ty.endswith("*") or ty in SCALARS):
                continue
            if fn.declared()[name] != 1:
                continue
            if init is None:
                if not self._assigned_first(n, name):
                    self.refuse(k, "add: not assigned before it is read")
                    continue
                u = [m for m in fn.mentions(name) if m >= n.t1][0]
                st = self._kid_of(n.parent, u)
                z = self._zero(ty, name, [t[q].text for q in range(u + 2, st.t1)])
                dty = (fn.tx(n.decl.a, n.decl.b) + " " + ptr.replace(" ", "")).strip()
                self.add(k, t[name_i].s, "%s%s; -> %s%s = %s; (a dead initialiser)" % (
                    dty + ("" if dty.endswith("*") else " "), name, dty + ("" if dty.endswith("*") else " "), name, z),
                         [(t[name_i].e, t[name_i].e, " = %s" % z)])
            else:
                v = fn.tx(*init)
                if v not in self._ZERO:
                    continue
                if not self._assigned_first(n, name):
                    self.refuse(k, "drop: read before it is assigned")
                    continue
                self.add(k, t[name_i].s, "%s %s = %s; -> %s %s; (the initialiser is dead)" % (ty, name, v, ty, name),
                         [(t[name_i].e, t[init[1] - 1].e, "")])
        self._zerohoists()

    _FLAGOPS = {"==", "!=", "<", ">", "<=", ">=", "!", "&&", "||", "true", "false"}

    def _zero(self, ty, name, value=None):
        """The dead initialiser's spelling for a local of type ty: `NULL` for a pointer when the file writes NULL
        (else 0), `0.0f` / `0.0` for a float / double, `false` for a bool and for a byte whose value is a truth value
        (`value`: the tokens it is assigned from, a comparison or true/false), else 0."""
        fn = self.fn
        bare = ty.replace("const ", "").strip()
        if ty.endswith("*"):
            return "NULL" if re.search(r"\bNULL\b", fn.text) else "0"
        if bare in ("float", "RealF"):
            return "0.0f"
        if bare in ("double", "RealD"):
            return "0.0"
        if bare == "bool":
            return "false"
        if bare in ("UInt8", "unsigned char", "BYTE", "char", "Int8") and value is not None and \
                any(x in self._FLAGOPS for x in value):
            return "false"
        return "0"

    def _declared_once_in(self, name, blk):
        """`name` is declared once in block blk (statements and for-inits inside it) and in no block around it, nor
        as a parameter."""
        fn = self.fn
        if name in fn.params:
            return False
        c = 0
        for x in fn.nodes:
            ds = list(x.decl.decls) if x.decl else []
            if x.kind == "for":
                fi = fn.for_init(x)
                ds += list(fi.decls) if fi else []
            for d in ds:
                if fn.t[d[0]].text != name:
                    continue
                if blk.t0 <= d[0] < blk.t1:
                    c += 1
                else:
                    # a declaration in a block around blk (an ancestor's own statement list) would be shadowed
                    a = x.parent
                    anc = blk.parent
                    while anc is not None:
                        if anc is a:
                            return False
                        anc = anc.parent
        return c == 1

    def _zerohoists(self):
        """`T x = e;` declared in an inner block (a loop's or an if's body) -> `T x = 0;` at the function's top or just
        before an enclosing loop (const dropped), and `x = e;` in place: bodydecl and zeroinit at once.  The dead
        initialiser adds one definition at the outer weight and the body loses its declaration's scope
        (playingAnimationsChanged: `UInt8 playing = false;` before the loop)."""
        fn = self.fn
        t = fn.t
        k = "zeroinit"
        declared = fn.declared()
        top = fn.body.kids[0] if fn.body.kids else None
        for n in fn.nodes:
            if not n.decl or len(n.decl.decls) != 1 or n.parent is None or n.parent.kind != "block" or n.parent is fn.body:
                continue
            name_i, ptr, init, ctor, arr = n.decl.decls[0]
            if init is None or ctor or arr:
                continue
            name = t[name_i].text
            spec = fn.tx(n.decl.a, n.decl.b)
            ty = norm(spec + " " + ptr)
            if not (ty.endswith("*") or ty.replace("const ", "").strip() in SCALARS) or "static" in spec.split():
                continue
            # a name declared elsewhere too may still go to the top of an enclosing loop's body when that body
            # declares it once and no scope around the body does (the three link loops' `next`s)
            only_local = declared[name] != 1
            if fn.region(n) is None or t[n.decl.a].s != t[n.t0].s:
                self.refuse(k, "hoist: the declaration is not on a line of its own")
                continue
            if "&" in ptr:
                continue                                    # a reference is bound once
            # the type without its top-level const: `const UInt8` -> `UInt8`; `T * const` -> `T *`
            words = spec.split()
            if "*" not in ptr:
                words = [w for w in words if w != "const"]
            p = re.sub(r"\s*\bconst\s*$", "", ptr.strip())
            decl_ty = " ".join(words)
            z = self._zero(ty, name, [t[q].text for q in range(*init)])
            text = "%s %s%s = %s;" % (decl_ty, p.replace(" ", "") if p else "", name, z)
            places = []
            m = n.parent
            while m is not None and m is not fn.body:
                if m.kind in ("for", "while", "do") and m.parent is not None and m.parent.kind == "block":
                    if not only_local:
                        places.append(("before the loop", m))
                    # an inner loop's local in the ENCLOSING loop's body: at its top, and after its leading declarations
                    # (buildDamageRegionNodeTables' link loop: `NodeInstance *next = 0;` after `Vector<int> *ids = ..;`,
                    # 6bf1491d)
                    outer = m.parent.parent
                    if only_local and not self._declared_once_in(name, m.parent):
                        outer = None
                    if outer is not None and outer.kind in ("for", "while", "do") and m.parent.kids:
                        kids_ = m.parent.kids
                        if only_local:
                            places.append(("before the loop", m))
                        places.append(("at the top of the enclosing loop's body", kids_[0]))
                        lead = next((x for x in kids_ if not x.decl), None)
                        if lead is not None and lead is not kids_[0] and lead is not m:
                            places.append(("after the enclosing loop body's declarations", lead))
                m = m.parent
            if top is not None and top is not n and not only_local:
                places.append(("at the function's top", top))
            if only_local and not places:
                self.refuse(k, "hoist: the name is declared twice")
                continue
            # the loop case: the body is `if( a ) { .. }` ending a loop body -> also `if( !a ) continue; else { .. }`
            # (the hoisted flag and the else together: playingAnimationsChanged's match; either alone changed nothing)
            cif = n.parent.parent
            gate = None
            if (cif is not None and cif.kind == "if" and cif.then is n.parent and cif.els is None and cif.parent is not None
                    and cif.parent.kind == "block" and cif.parent.kids and cif.parent.kids[-1] is cif
                    and fn.falls_to(cif.parent) == "continue" and fn.region(cif) is not None):
                cind = fn.indent(cif)
                inner = self._stmt_body(cif.then, cind)
                old = fn.text[t[n.t0].s:t[name_i].e]
                if inner is not None and inner.count(old) == 1:
                    gate = (cif, cind, inner.replace(old, name))
            seen = set()
            for where, at in places:
                if fn.region(at) is None or id(at) in seen:
                    continue
                seen.add(id(at))
                ls = fn.lstart(t[at.t0].s)
                self.add(k, t[name_i].s, "%s = ..; in a body -> %s %s, `%s = ..;` in place (a dead initialiser)"
                         % (fn.text[t[n.t0].s:t[name_i].e], text, where, name),
                         [(ls, ls, "%s%s\n" % (fn.indent(at), text)), (t[n.t0].s, t[name_i].s, "")])
                if gate is None:
                    continue
                cif, cind, inner = gate
                reg = fn.region(cif)
                for tag, (neg,) in spell(fn, [cif.cond]):
                    self.add(k, t[name_i].s, "%s = ..; in a body -> %s %s, `%s = ..;` in place, and its if as `if( !a ) "
                             "continue; else { .. }`%s" % (fn.text[t[n.t0].s:t[name_i].e], text, where, name, " [%s]" % tag if tag else ""),
                             [(ls, ls, "%s%s\n" % (fn.indent(at), text)),
                              (reg[0], reg[1], "%s%s\n%scontinue;\n%selse\n%s" % (
                                  cind, fn.kw("if", neg[0]), cind + " " * fn.unit, cind, self._block(cind, inner)))])

    # ---- pointerwalk: a pointer stepped beside a counter <-> the array indexed by the counter --------------------------
    # (indexwalk takes `T *p = a;` stepped in the for's increment and `*p++`; this kind the start `&a[ k ]` / `a + k`
    # and the step `p++;` as the body's last statement: readQuotedField, inspectRead, updateAndReapEntries,
    # ssAddVehicleQuotaAtTier matched from the indexed form on 2026-12-01.)
    def _walk_start(self, a, b):
        """t[a:b] is `&arr[ k ]`, `arr + k` or `arr` (arr a plain name or member chain) -> (arr text, k text), or None."""
        fn = self.fn
        t = fn.t
        plain = lambda x, y: x < y and all(t[q].kind == "id" or t[q].text in (".", "->") for q in range(x, y)) and \
            t[x].text != "this"
        if t[a].text == "&" and b - a >= 5 and t[b - 1].text == "]":
            o = next((q for q in range(a + 1, b) if t[q].text == "["), None)
            if o is not None and match_close(t, o, b) == b - 1 and plain(a + 1, o):
                return fn.tx(a + 1, o), fn.tx(o + 1, b - 1)
            return None
        ops = top_ops(t, a, b)
        if len(ops) == 1 and ops[0][1] == "+" and plain(a, ops[0][0]):
            return fn.tx(a, ops[0][0]), fn.tx(ops[0][0] + 1, b)
        if plain(a, b):
            return fn.tx(a, b), "0"
        return None

    def _idx(self, i, k, extra=None):
        parts = [i] + ([k] if k != "0" else []) + ([extra] if extra and extra != "0" else [])
        return " + ".join(parts)

    def pointerwalks(self):
        fn = self.fn
        t = fn.t
        k = "pointerwalk"
        declared = fn.declared()
        for blk in fn.blocks():
            for q, n in enumerate(blk.kids):
                if n.kind in ("while", "do"):
                    self._walk_while(blk, q, n, declared)
                    continue
                if n.kind != "for":
                    continue
                self._walk_header(n, declared)
                cnt = self._counter(n)
                if cnt is None:
                    continue
                i, inc = cnt
                incs = [fn.tx(x, y).replace(" ", "") for x, y in self._commas(*inc)]
                if not any(x in (i + "++", "++" + i) for x in incs):
                    continue
                prev = blk.kids[q - 1] if q else None
                if prev is not None:
                    self._walk_forward(blk, prev, n, i, inc, incs, declared)
                if len(incs) == 1:
                    self._walk_reverse(n, i, inc, declared)

    def _walk_uses(self, p, lo, hi, arr, off, i, skip):
        """Each use of pointer p in t[lo:hi] (outside the ranges `skip`) as the indexed element -> edits, or why not."""
        fn = self.fn
        t = fn.t
        edits = []
        def unary(q):
            """t[q] (a `*`) is a dereference: not after an operand, or after the `)` of an if/while/for's condition."""
            if not _operand_end(t[q - 1]):
                return True
            if t[q - 1].text == ")":
                o = q - 1
                d = 0
                while o > fn.body.t0:
                    d += t[o].text == ")"
                    d -= t[o].text == "("
                    if d == 0:
                        break
                    o -= 1
                return t[o - 1].text in ("if", "while", "for", "switch")
            return False
        for u in fn.mentions(p, lo, hi):
            if any(a <= u < b for a, b in skip):
                continue
            if t[u - 1].text == "*" and unary(u - 1) and t[u + 1].text not in ("++", "--", "[", "(", "->", "."):
                edits.append((t[u - 1].s, t[u].e, "%s[ %s ]" % (arr, self._idx(i, off))))
            elif t[u + 1].text == "->":
                edits.append((t[u].s, t[u + 1].e, "%s[ %s ]." % (arr, self._idx(i, off))))
            elif t[u + 1].text == "[" and t[u - 1].text not in ("*", "&"):
                c = match_close(t, u + 1)
                edits.append((t[u].s, t[c].e, "%s[ %s ]" % (arr, self._idx(i, off, fn.tx(u + 2, c)))))
            elif t[u + 1].text in (";", ",", ")") and t[u - 1].text in ("=", "(", ",", "return"):
                edits.append((t[u].s, t[u].e, "&%s[ %s ]" % (arr, self._idx(i, off))))       # its value, copied
            else:
                return None, "the pointer is used other than as *p, p->, p[ j ] or its value"
        return edits, None

    def _walk_fixed(self, n, i, names):
        """Why the walk cannot be indexed: the counter, the array or the offset changes in the loop's body."""
        fn = self.fn
        t = fn.t
        body = n.body
        for w in [i] + names:
            for m in fn.mentions(w, body.t0, body.t1):
                if t[m - 1].text in ("++", "--") or t[m + 1].text in _ASSIGN or t[m + 1].text in ("++", "--"):
                    return "the counter changes in the loop's body" if w == i else "the array or the offset changes in the loop"
        return None

    def _walk_decl_edit(self, p, keep):
        """The declaration of pointer p removed when it declares p alone and p is mentioned only in `keep` ranges."""
        fn = self.fn
        t = fn.t
        for d in fn.nodes:
            if d.decl and len(d.decl.decls) == 1 and t[d.decl.decls[0][0]].text == p and d.decl.decls[0][2] is None:
                if all(any(a <= m < b for a, b in keep) for m in fn.mentions(p) if not (d.t0 <= m < d.t1)):
                    r = fn.region(d)
                    if r is not None:
                        return (r[0] - 1 if fn.text[r[0] - 1] == "\n" else r[0], r[1], "")
        return None

    def _walk_header(self, n, declared):
        """for( i = 0, p = &a[ k ], ..; cond; i++, p++, .. ) (inspectRead, ssAddVehicleQuotaAtTier): each pointer
        started in the init and stepped in the increment -> a[ i + k ]; one variant per pointer, and all together."""
        fn = self.fn
        t = fn.t
        k = "pointerwalk"
        a, b = n.cond
        semis = [q for q in range(a, b) if t[q].text == ";" and not any(t[j].text in ("(", "[") and
                                                                         match_close(t, j) > q for j in range(a, q))]
        if len(semis) != 2:
            return
        init = self._commas(a, semis[0])
        incr = self._commas(semis[1] + 1, b)
        if len(init) < 2:
            return
        i = None
        ptrs = []
        for x, y in init:
            if y - x >= 3 and t[x + 1].text == "=" and t[x].kind == "id":
                if fn.tx(x + 2, y) == "0" and i is None:
                    i = t[x].text
                else:
                    st = self._walk_start(x + 2, y)
                    ty = fn.type_of_name(t[x].text, n.t0)
                    if st and ty and ty.endswith("*"):
                        ptrs.append((t[x].text, st, (x, y)))
        if i is None or not ptrs:
            return
        steps = {fn.tx(x, y).replace(" ", ""): (x, y) for x, y in incr}
        if i + "++" not in steps and "++" + i not in steps:
            return
        if self._walk_fixed(n, i, []):
            self.refuse(k, "the counter changes in the loop's body")
            return
        done = []
        for p, (arr, off), rng in ptrs:
            st = steps.get(p + "++") or steps.get("++" + p)
            if st is None:
                continue
            if any((m < n.t0 or m >= n.t1) and not self._own_walk(m, p) for m in fn.mentions(p)
                   if not self._is_decl_of(m, p)):
                self.refuse(k, "the pointer is used outside its loop")
                continue
            why = self._walk_fixed(n, i, [w for w in re.findall(r"[A-Za-z_]\w*", arr + " " + off) if w != i])
            if why:
                self.refuse(k, why)
                continue
            uses, why = self._walk_uses(p, n.body.t0, n.body.t1, arr, off, i, [])
            if uses is None:
                self.refuse(k, why)
                continue
            done.append((p, arr, off, rng, st, uses))
        if not done:
            return

        def variant(sel):
            gone = {x[3] for x in sel} | {x[4] for x in sel}
            ini = ", ".join(fn.tx(x, y) for x, y in init if (x, y) not in gone)
            inc = ", ".join(fn.tx(x, y) for x, y in incr if (x, y) not in gone)
            edits = [(t[a].s, t[semis[0] - 1].e, ini), (t[semis[1] + 1].s, t[b - 1].e, inc)]
            for x in sel:
                edits += x[5]
                d = self._walk_decl_edit(x[0], [(n.t0, n.t1)])
                if d:
                    edits.append(d)
            return edits
        for x in done:
            self.add(k, fn.S(n), "for( .., %s = %s; ..; .., %s++ ) .. *%s -> %s[ %s ]" % (x[0], fn.tx(x[3][0] + 2, x[3][1]),
                     x[0], x[0], x[1], self._idx(i, x[2])), variant([x]))
        if len(done) > 1:
            self.add(k, fn.S(n), "every pointer of the for's header (%s) -> indexed by %s" % (", ".join(x[0] for x in done), i),
                     variant(done))

    def _own_walk(self, m, p):
        """Mention m of p lies in another for loop that starts p afresh in its init (`for( i = 0, p = a; ..`): the
        value does not flow between the loops."""
        fn = self.fn
        t = fn.t
        for f in fn.nodes:
            if f.kind == "for" and f.t0 <= m < f.t1:
                a, b = f.cond
                semi = next((q for q in range(a, b) if t[q].text == ";"), None)
                if semi is not None and any(t[q].text == p and t[q + 1].text == "=" and t[q - 1].text in ("(", ",")
                                            for q in range(a, semi)):
                    return True
        return False

    def _is_decl_of(self, m, p):
        fn = self.fn
        return any(d.decl and d.t0 <= m < d.t1 and any(fn.t[x[0]].text == p for x in d.decl.decls) for d in fn.nodes)

    def _walk_while(self, blk, q, n, declared):
        """`i = 0; p = start; while( i < n ) { ..; i++; p++; }` (readQuotedField), or the same as `do { .. } while(
        i < n );` (updateAndReapEntries) -> `buffer[ i ]`, the pointer gone."""
        fn = self.fn
        t = fn.t
        k = "pointerwalk"
        body = n.body
        if body.kind != "block" or len(body.kids) < 3:
            return
        tail = [fn.ntx(x).replace(" ", "") for x in body.kids[-2:]]
        cand = [x[:-3] for x in tail if x.endswith("++;")]
        if len(cand) != 2:
            return
        # the counter: set to 0 just before (declared or assigned), compared in the condition
        prevs = blk.kids[max(0, q - 3):q]
        zero, start = {}, {}
        for d in prevs:
            if d.decl and len(d.decl.decls) == 1 and d.decl.decls[0][2]:
                nm = t[d.decl.decls[0][0]].text
                x, y = d.decl.decls[0][2]
            elif d.kind == "simple" and not d.decl and d.t1 - d.t0 >= 4 and t[d.t0 + 1].text == "=":
                nm, x, y = t[d.t0].text, d.t0 + 2, d.t1 - 1
            else:
                continue
            if fn.tx(x, y) == "0":
                zero[nm] = d
            else:
                st = self._walk_start(x, y)
                ty = fn.type_of_name(nm, n.t0)
                if st and ty and ty.endswith("*"):
                    start[nm] = (st, d)
        pairs = [(i, p) for i in cand for p in cand if i != p and i in zero and p in start]
        if len(pairs) != 1:
            return
        i, p = pairs[0]
        (arr, off), d = start[p]
        if any(m.kind == "continue" for m in fn.nodes if body.t0 <= m.t0 < body.t1):
            self.refuse(k, "a continue skips the steps")
            return
        inner = body.kids[:-2]
        lo, hi = inner[0].t0, inner[-1].t1
        # the counter's own step is at the end: only the body before it must leave i, a and k alone
        for w in [i] + [w for w in re.findall(r"[A-Za-z_]\w*", arr + " " + off) if w != i]:
            for m in fn.mentions(w, lo, hi):
                if t[m - 1].text in ("++", "--") or t[m + 1].text in _ASSIGN or t[m + 1].text in ("++", "--"):
                    self.refuse(k, "the counter, the array or the offset changes in the loop")
                    return
        if any(m >= n.t1 for m in fn.mentions(p)):
            self.refuse(k, "the pointer is used after the loop")
            return
        uses, why = self._walk_uses(p, lo, hi, arr, off, i, [])
        if uses is None:
            self.refuse(k, why)
            return
        step = next(x for x in body.kids[-2:] if fn.ntx(x).replace(" ", "") == p + "++;")
        r1, r2 = fn.region(d), fn.region(step)
        if r1 is None or r2 is None or not uses:
            return
        self.add(k, fn.S(d), "%s while( .. ) { .. *%s; %s++; %s++; } -> %s[ %s ]" % (
            fn.ntx(d)[:40], p, i, p, arr, self._idx(i, off)),
            uses + [(r1[0] - 1 if fn.text[r1[0] - 1] == "\n" else r1[0], r1[1], ""), (r2[0] - 1, r2[1], "")])

    def _walk_forward(self, blk, prev, n, i, inc, incs, declared):
        fn = self.fn
        t = fn.t
        k = "pointerwalk"
        if prev.decl and len(prev.decl.decls) == 1 and "*" in prev.decl.decls[0][1] and prev.decl.decls[0][2]:
            p = t[prev.decl.decls[0][0]].text
            start = self._walk_start(*prev.decl.decls[0][2])
            if declared[p] != 1:
                return
        elif prev.kind == "simple" and not prev.decl and prev.t1 - prev.t0 >= 4 and t[prev.t0 + 1].text == "=" and \
                t[prev.t0].kind == "id":
            p = t[prev.t0].text
            start = self._walk_start(prev.t0 + 2, prev.t1 - 1)
            ty = fn.type_of_name(p, prev.t0)
            if not ty or not ty.endswith("*") or any(m >= n.t1 for m in fn.mentions(p)):
                return
        else:
            return
        if start is None:
            return
        arr, off = start
        step_in_header = any(x in (p + "++", "++" + p) for x in incs)
        body = n.body
        last = body.kids[-1] if body.kind == "block" and body.kids else None
        step_stmt = last is not None and last.kind == "simple" and fn.ntx(last).replace(" ", "") in (
            p + "++;", "++" + p + ";", p + "+=1;")
        if not step_in_header and not step_stmt:
            return                                           # *p++ alone with a plain start is indexwalk's
        if off == "0" and step_in_header and prev.decl:
            return                                           # indexwalk's own form
        if any(m.kind in ("continue",) for m in fn.nodes if body.t0 <= m.t0 < body.t1) and step_stmt:
            self.refuse(k, "a continue skips the pointer's step")
            return
        if any(t[m - 1].text in ("++", "--") or t[m + 1].text in _ASSIGN or t[m + 1].text in ("++", "--")
               for m in fn.mentions(i, body.t0, body.t1)):
            self.refuse(k, "the counter changes in the loop's body")
            return
        names = re.findall(r"[A-Za-z_]\w*", arr + " " + off)
        if any(t[m + 1].text in _ASSIGN or t[m + 1].text in ("++", "--") or t[m - 1].text in ("++", "--")
               for w in names if w != i for m in fn.mentions(w, n.t0, n.t1)):
            self.refuse(k, "the array or the offset changes in the loop")
            return
        edits = []
        for u in fn.mentions(p):
            if prev.t0 <= u < prev.t1 or (inc[0] <= u < inc[1]):
                continue
            if step_stmt and last.t0 <= u < last.t1:
                continue
            if not (body.t0 <= u < body.t1):
                self.refuse(k, "the pointer is used outside its loop")
                return
            if t[u - 1].text == "*" and not _operand_end(t[u - 2]) and t[u + 1].text not in ("++", "--", "[", "(", "->", "."):
                edits.append((t[u - 1].s, t[u].e, "%s[ %s ]" % (arr, self._idx(i, off))))
            elif t[u + 1].text == "->":
                edits.append((t[u].s, t[u + 1].e, "%s[ %s ]." % (arr, self._idx(i, off))))
            elif t[u + 1].text == "[" and t[u - 1].text not in ("*", "&"):
                c = match_close(t, u + 1)
                edits.append((t[u].s, t[c].e, "%s[ %s ]" % (arr, self._idx(i, off, fn.tx(u + 2, c)))))
            else:
                self.refuse(k, "the pointer is used other than as *p, p-> or p[ j ]")
                return
        if not edits:
            return
        reg = fn.region(prev)
        if reg is None:
            self.refuse(k, "the pointer's start is not on its own lines")
            return
        edits.append((reg[0] - 1 if fn.text[reg[0] - 1] == "\n" else reg[0], reg[1], ""))
        if step_in_header:
            keep = [(x, y) for x, y in self._commas(*inc) if fn.tx(x, y).replace(" ", "") not in (p + "++", "++" + p)]
            edits.append((t[inc[0]].s, t[inc[1] - 1].e, ", ".join(fn.tx(x, y) for x, y in keep)))
        if step_stmt:
            r2 = fn.region(last)
            if r2 is None:
                self.refuse(k, "the pointer's step is not on its own line")
                return
            edits.append((r2[0] - 1, r2[1], ""))
        self.add(k, fn.S(prev), "%s for( .. ) .. *%s; %s++ -> %s[ %s ]" % (fn.ntx(prev)[:40], p, p, arr, self._idx(i, off)),
                 edits)

    def _walk_reverse(self, n, i, inc, declared):
        """a[ i + k ] in the loop's body (k a literal or a name the loop does not change) -> T *p = &a[ k ]; *p and
        p++ (in the increment, and as the body's last statement); a[ i ] with the step as the body's last statement
        (the increment's form is indexwalk's)."""
        fn = self.fn
        t = fn.t
        k = "pointerwalk"
        body = n.body
        seen = {}
        for q in range(body.t0, body.t1 - 3):
            if t[q].kind != "id" or t[q + 1].text != "[" or (q > 0 and t[q - 1].text in (".", "->", "::")):
                continue
            c = match_close(t, q + 1)
            inner = [x.text for x in t[q + 2:c]]
            if inner == [i]:
                off = "0"
            elif len(inner) == 3 and inner[0] == i and inner[1] == "+" and t[q + 4].kind in ("num", "id"):
                off = inner[2]
            else:
                continue
            seen.setdefault((t[q].text, off), []).append((q, c))
        if body.kind != "block" or any(m.kind == "continue" for m in fn.nodes if body.t0 <= m.t0 < body.t1):
            return
        for (arr, off), occ in seen.items():
            ty = fn.type_of_name(arr, n.t0)
            if ty is None and fn.cls and fn.types:
                r = fn.types.members(fn.cls)
                ty = r[0].get(arr) if r else None
            el = _deref(ty) if ty and ty.rstrip("&").endswith(("*", "]")) else None
            if el is not None and fn.const_decl(arr):
                el = "const " + el
            if el is None or el.endswith("]"):
                self.refuse(k, "a[ i + k ]: a is not a plain pointer or one-dimensional array of a known type")
                continue
            if any(t[m - 1].text in ("++", "--") or t[m + 1].text in _ASSIGN or t[m + 1].text in ("++", "--")
                   for w in (arr, off, i) for m in fn.mentions(w, body.t0, body.t1)):
                self.refuse(k, "a[ i + k ]: a, k or the counter changes in the loop")
                continue
            reg = fn.region(n)
            last = body.kids[-1] if body.kids else None
            if reg is None or last is None or fn.region(last) is None:
                self.refuse(k, "the loop does not stand on lines of its own")
                continue
            name = arr[:-1] if arr.endswith("s") and len(arr) > 2 else arr + "Ptr"
            if declared[name] or fn.mentions(name):
                name = arr + "Ptr"
                if declared[name] or fn.mentions(name):
                    continue
            start = arr if off == "0" else "&%s[ %s ]" % (arr, off)
            uses = []
            for q, c in occ:
                if c + 1 < len(t) and t[c + 1].text == "." and t[c + 2].kind == "id":
                    uses.append((t[q].s, t[c + 1].e, "%s->" % name))
                else:
                    uses.append((t[q].s, t[c].e, self._deref_of(name, c + 1)))
            decl = (reg[0], reg[0], "%s%s *%s = %s;\n" % (fn.indent(n), el, name, start))
            r2 = fn.region(last)
            tail = (r2[1], r2[1], "\n%s%s++;" % (fn.indent(last), name))
            self.add(k, fn.S(n), "%s[ %s ] -> %s *%s = %s; .. *%s; %s++; at the body's end"
                     % (arr, self._idx(i, off), el, name, start, name, name), [decl, tail] + uses)
            if off != "0":
                self.add(k, fn.S(n), "%s[ %s ] -> %s *%s = %s; .. *%s, %s++ in the increment"
                         % (arr, self._idx(i, off), el, name, start, name, name),
                         [decl, (t[inc[1] - 1].e, t[inc[1] - 1].e, ", %s++" % name)] + uses)

    # ---- shiftmul: x + x <-> x << 1 <-> x * 2 <-> 2 * x (and << 2 / * 4, << 3 / * 8); constant factors of a product --
    # (integers only, operands without side effects; never a float)
    _POW = {"1": "2", "2": "4", "3": "8"}

    def shiftmuls(self):
        fn = self.fn
        t = fn.t
        k = "shiftmul"
        inv = {v: s for s, v in self._POW.items()}
        done = set()
        for a, b in self._exprs():
            if self._templatey(a, b):
                continue
            nodes = []
            self._binnodes(a, b, nodes)
            for i, L, R, lv in nodes:
                op = t[i].text
                if (L[0], R[1]) in done or op not in ("<<", "*", "+"):
                    continue
                Lt, Rt = fn.tx(*L), fn.tx(*R)
                if op == "<<" and Rt in self._POW:
                    x, n2, sh = L, self._POW[Rt], Rt
                elif op == "*" and Rt in inv and t[R[0]].kind == "num":
                    x, n2, sh = L, Rt, inv[Rt]
                elif op == "*" and Lt in inv and t[L[0]].kind == "num":
                    x, n2, sh = R, Lt, inv[Lt]
                elif op == "+" and Lt == Rt:
                    x, n2, sh = L, "2", "1"
                else:
                    if op == "*":
                        self._factor_order(i, L, R, lv, done)
                    continue
                if not pure(t, *x):
                    self.refuse(k, "an operand with a side effect")
                    continue
                if self._numcls(*x) != "int" or self._numcls(L[0], R[1]) != "int":
                    self.refuse(k, "not an integer expression (or its type is not known)")
                    continue
                done.add((L[0], R[1]))
                xt, xl = fn.tx(*x), level(t, *x)
                forms = ["%s << %s" % (wrap(fn, xt, xl, 11), sh), "%s * %s" % (wrap(fn, xt, xl, 13), n2),
                         "%s * %s" % (n2, wrap(fn, xt, xl, 13))]
                if n2 == "2":
                    forms.append("%s + %s" % (wrap(fn, xt, xl, 12), wrap(fn, xt, xl, 12)))
                cur = fn.tx(L[0], R[1])
                # what shows in the bytes (reference/BCC32-ALLOCATOR.md, "Expression folding"): `x + x` against the
                # others (`lea r,[x+x]`), and a shift against a product of a sum with a constant (`( h + 4 ) * 2`
                # distributes, `<<` does not); `x << 1`, `x * 2` and `2 * x` otherwise compile alike: mulfold's
                summed = any(o[1] in ("+", "-") and o[2] == 11 for o in top_ops(t, *self._unparen(*x))) and \
                    any(tt.kind == "num" for tt in t[x[0]:x[1]])
                for f in forms:
                    if f.replace(" ", "") == cur.replace(" ", ""):
                        continue
                    newlv = 10 if "<<" in f else 11 if " + " in f else 12
                    new = f if newlv >= lv else fn.P(f)
                    shows = op == "+" or (n2 == "2" and f == forms[-1]) or (summed and ("<<" in f) != (op == "<<"))
                    self.add(k if shows else "mulfold", t[L[0]].s, "%s -> %s" % (cur[:40], new[:50]),
                             [(t[L[0]].s, t[R[1] - 1].e, new)])

    def _factor_order(self, i, L, R, lv, done):
        """A product of two or more integer literals and other pure integer factors: the literals folded, before
        and after the rest, and the chain reversed.  bcc32 folds them all to one product (`2 * p * 3` is `p * 6`;
        a loaded p takes one scratch register more): mulfold's, INERT."""
        fn = self.fn
        t = fn.t
        k = "mulfold"
        a, b = L[0], R[1]
        if (a, b) in done:
            return
        ops = [o for o in top_ops(t, a, b) if o[2] == 12]
        if any(o[1] != "*" for o in ops):
            return
        cuts = [o[0] for o in ops]
        parts = list(zip([a] + [c + 1 for c in cuts], cuts + [b]))
        done.update((a, c) for c in cuts[1:])
        lits = [p for p in parts if p[1] - p[0] == 1 and t[p[0]].kind == "num" and re.fullmatch(r"\d+", t[p[0]].text)]
        rest = [p for p in parts if p not in lits]
        if len(lits) < 2 or not rest:
            return
        if not all(pure(t, *p) and self._numcls(*p) == "int" for p in rest):
            self.refuse(k, "a product's factors are not all pure integer expressions")
            return
        done.add((a, b))
        prod = 1
        for p in lits:
            prod *= int(t[p[0]].text)
        rt = [wrap(fn, fn.tx(*p), level(t, *p), 13) for p in rest]
        lt = [t[p[0]].text for p in lits]
        cur = fn.tx(a, b)
        forms = [" * ".join(rt + [str(prod)]), " * ".join([str(prod)] + rt), " * ".join(rt + lt[::-1]),
                 " * ".join(lt + rt), " * ".join(fn.tx(*p) if p in lits else wrap(fn, fn.tx(*p), level(t, *p), 13)
                                                  for p in parts[::-1])]
        seen = set()
        for f in forms:
            if f.replace(" ", "") == cur.replace(" ", "") or f in seen:
                continue
            seen.add(f)
            self.add(k, t[a].s, "%s -> %s (constant factors)" % (cur[:40], f[:50]), [(t[a].s, t[b - 1].e, f)])

    # ---- predlocal: `if( p->pred() ) X` -> `bool v = p->pred(); if( v ) X` for an inline predicate in view ----------
    # (HudDlgPrefPopUp::onMessage: `bool playback = (..)->ssIsPlaybackView(); if( playback )` matched; the reverse is
    # onceuse's.  readlocal names member reads, not calls.)
    def _pred_call(self, a, b, inline=True):
        """t[a:b] is a call `X->m( .. )`, `X.m( .. )` or `m( .. )` of a bool member function defined in its class
        body -> (the method's name, its class) or why not."""
        fn = self.fn
        t = fn.t
        if t[b - 1].text != ")":
            return None, None
        o = b - 1
        d = 0
        while o > a:
            if t[o].text == ")":
                d += 1
            elif t[o].text == "(":
                d -= 1
                if d == 0:
                    break
            o -= 1
        if o <= a - 1 or t[o - 1].kind != "id":
            return None, None
        m = t[o - 1].text
        if o - 1 == a:
            cls = fn.cls
        elif t[o - 2].text in ("->", "."):
            obj = (a, o - 2)
            ty = None
            if t[a].text == "(" and match_close(t, a, b) == o - 3:
                inner = (a + 1, o - 3)
                # `((T *) e)->m()`: the C cast's type
                if t[inner[0]].text == "(":
                    c = match_close(t, inner[0], inner[1])
                    words = [x.text for x in t[inner[0] + 1:c]]
                    if words and words[-1] == "*" and all(w == "*" or t[inner[0] + 1 + q].kind == "id"
                                                          for q, w in enumerate(words)):
                        ty = " ".join(words)
            if ty is None:
                ty = fn.type_of(*obj)
            if ty is None:
                return None, "the object's type is not in view"
            cls = _deref(ty) if t[o - 2].text == "->" else ty
        else:
            return None, None
        r = self._method(cls, m)
        if r is None:
            return None, "the callee is not in view"
        if norm(r[0]) not in ("bool", "Bool"):
            return None, "the callee does not return bool"
        if not inline:
            return m, cls
        hit = self.fn.types._class(norm(cls).rstrip("*&").split("<")[0].split("::")[-1]) if self.fn.types else None
        if hit is None:
            return None, "the callee is not in view"
        body = _strip_comments(hit[0][hit[1]:_brace_end(hit[0], hit[1])])
        if not re.search(r"\b%s\s*\([^()]*\)\s*(?:const\s*)?\{" % re.escape(m), body):
            return None, "the callee is not an inline defined in its class"
        return m, cls

    def predlocals(self):
        fn = self.fn
        t = fn.t
        k = "predlocal"
        if fn.types is None:
            return
        members = self._member_names()
        taken = self._names_taken(members)
        for st in fn.nodes:
            if st.kind != "if" or st.parent is None or st.parent.kind not in ("block",):
                continue
            a, b = st.cond
            neg = t[a].text == "!"
            lo = a + 1 if neg else a
            ops = top_ops(t, a, b)
            hi = b
            if ops:
                first = min(o[0] for o in ops)
                if any(o[1] not in ("&&", "||") for o in ops) or neg:
                    continue
                hi = first                                   # the first operand of && / ||: always evaluated
            m, why = self._pred_call(lo, hi)
            if m is None:
                if why:
                    self.refuse(k, why)
                continue
            reg = fn.region(st)
            if reg is None:
                self.refuse(k, "the if is not on lines of its own")
                continue
            stem = re.sub(r"^(ss)?([Ii]s|[Hh]as|[Cc]an|[Gg]et)?", "", m) or m
            name = stem[0].lower() + stem[1:]
            if not name or name in taken or name in _NOT_TYPE or name in SCALARS:
                name = "result"
                if name in taken:
                    self.refuse(k, "a local's name would clash")
                    continue
            ind = fn.indent(st)
            in_switch = st.parent.parent is not None and st.parent.parent.kind == "switch"
            call = fn.tx(lo, hi)
            decl = ("%sbool %s;\n%s%s = %s;\n" % (ind, name, ind, name, call)) if in_switch else \
                "%sbool %s = %s;\n" % (ind, name, call)
            self.add(k, t[lo].s, "if( %s ) -> bool %s = ..; if( %s%s )" % (call[:40], name, "!" if neg else "", name),
                     [(reg[0], reg[0], decl), (t[lo].s, t[hi - 1].e, name)])

    def _callee_of(self, i):
        """The name of the call whose argument list holds token i directly, or None."""
        t = self.fn.t
        d = 0
        for j in range(i - 1, self.fn.body.t0, -1):
            x = t[j].text
            if x in (")", "]"):
                d += 1
            elif x in ("(", "["):
                if d == 0:
                    return t[j - 1].text if x == "(" and t[j - 1].kind == "id" else None
                d -= 1
            elif x in (";", "{", "}") and d == 0:
                return None
        return None

    # ---- shared by readlocal's call objects, resultlocal and fieldlocal: a statement of its own, in a block or an
    # unbraced arm, with one local declared before it (the arm braced) -----------------------------------------------
    def _arm_ok(self, st):
        """st can take a declaration before it: a statement of a block, or the unbraced body of an if, else or loop
        (then braced) -> 'block' | 'arm' | None."""
        p = st.parent
        if p is None:
            return None
        if p.kind == "block":
            return "block"
        if p.kind in ("if", "for", "while", "do") and st is not p.cond and (st is p.then or st is p.els or st is p.body):
            return "arm"
        return None

    def _declare_before(self, st, where, decl_core, new_stmt):
        """The edits that put `decl_core` (`T *x = e;`, no indentation) before st and st's text as `new_stmt` (from
        st's first token; what follows st on its line kept): in a block, a line before it (`T x; x = e;` among case
        labels); for an unbraced arm, braces around the two.  -> edits or None (not on lines of its own)."""
        fn = self.fn
        t = fn.t
        reg = fn.region(st)
        if reg is None:
            return None
        tail = fn.text[t[st.t1 - 1].e:reg[1]]
        if where == "block":
            ind = fn.indent(st)
            in_switch = st.parent.parent is not None and st.parent.parent.kind == "switch"
            if in_switch and "=" in decl_core:
                head, init = decl_core.split("=", 1)
                name = head.split()[-1].lstrip("*")
                decl = "%s%s;\n%s%s =%s\n" % (ind, head.rstrip(), ind, name, init)
            else:
                decl = "%s%s\n" % (ind, decl_core)
            return [(reg[0], reg[0], decl), (t[st.t0].s, t[st.t1 - 1].e, new_stmt)]
        pind = fn.indent(st.parent)
        bi, si = pind + " " * fn.brace, pind + " " * fn.bodyoff
        return [(reg[0], reg[1], "%s{\n%s%s\n%s%s%s\n%s}" % (bi, si, decl_core, si, new_stmt, tail, bi))]

    def _object_type(self, a, e, members):
        """The type of the object t[a:e]: a member chain the class's types walk (`p->a.b`, a bare member), or a
        parenthesised C cast followed by member steps (`( (Vehicle *) o2 )->clientRenderImage`) -> type or None."""
        fn = self.fn
        t = fn.t
        if t[a].text == "(":
            c = match_close(t, a, e)
            if c is None or c >= e or t[a + 1].text != "(":
                return None
            c2 = match_close(t, a + 1, c)
            if not is_cast(t, a + 1, c2) or fn.types is None:
                return None
            ty = norm(fn.tx(a + 2, c2))
            j = c + 1
            steps = 0
            while j < e and ty is not None:
                if t[j].text in ("->", ".") and j + 1 < e and t[j + 1].kind == "id":
                    ty = _deref(ty) if t[j].text == "->" else (None if ty.endswith("*") else ty)
                    r = fn.types.members(ty) if ty else None
                    ty = r[0].get(t[j + 1].text) if r else None
                    j += 2
                    steps += 1
                else:
                    return None
            return ty.rstrip("&") if ty and steps else None
        r = self._read_chain(a, e, members)
        return r[1] if r and r[0] == e else None

    def _call_open(self, a, close):
        """The `(` matching t[close] (a `)`), not before a -> index or None."""
        t = self.fn.t
        d = 0
        for o in range(close, a - 1, -1):
            if t[o].text == ")":
                d += 1
            elif t[o].text == "(":
                d -= 1
                if d == 0:
                    return o
        return None

    def _has_call(self, a, b):
        t = self.fn.t
        return any(t[j].text == "(" and self._is_call(j) for j in range(a, b))

    def _readlocal_callobjects(self, k, members, taken):
        """readlocal's call objects: `X->member->f( .. );` (X a member chain or a parenthesised C cast, the statement
        a call of its own, in a block or an unbraced arm) -> `T *member = X->member; member->f( .. );`, braced when it
        was an unbraced arm (WeaponArray::applyWeaponLoadout: `VehicleRenderImage *image = ( (Vehicle *) o2 )->
        clientRenderImage; image->clearMaterialOverrideActive();`: a candidate takes EAX from the colouring without
        using up the scratch round, a member read into the call's `this` is a request)."""
        fn = self.fn
        t = fn.t
        for st in fn.nodes:
            if st.kind != "simple" or st.decl:
                continue
            where = self._arm_ok(st)
            b = st.t1 - 1
            if where is None or t[b].text != ";" or t[b - 1].text != ")":
                continue
            o = self._call_open(st.t0, b - 1)
            if o is None or o - 3 <= st.t0 or t[o - 1].kind != "id" or t[o - 2].text != "->" or not self._is_call(o):
                continue
            a, e = st.t0, o - 2
            if t[e - 1].kind != "id" or t[e - 2].text not in ("->", "."):
                continue                                   # the object is a local or parameter itself: nothing to name
            if any(op == "=" or op in _ASSIGN for _, op, _ in top_ops(t, a, b)):
                continue
            ty = self._object_type(a, e, members)
            if ty is None:
                self.refuse(k, "a call's object: its type is not in view")
                continue
            if not ty.endswith("*"):
                self.refuse(k, "a call's object: not a pointer")
                continue
            if self._has_call(a + 1, e) or self._has_call(o + 1, b - 1) or \
                    any(t[j].text in ("++", "--") or t[j].text in _ASSIGN for j in range(a, b)):
                self.refuse(k, "a call's object: another call, an increment or a store in the statement")
                continue
            last = t[e - 1].text
            name = self._read_name(last, taken)
            if name is None:
                self.refuse(k, "a call's object: a local named after the member would clash")
                continue
            cst = "const " if t[a].text != "(" and self._const_member(a, e) else ""
            base = ty.rstrip("*")
            stars = "*" * (len(ty) - len(base))
            rtxt = fn.tx(a, e)
            edits = self._declare_before(st, where, "%s%s %s%s = %s;" % (cst, base, stars, name, rtxt),
                                         name + fn.text[t[e].s:t[b].e])
            if edits is None:
                self.refuse(k, "a call's object: the statement is not on lines of its own")
                continue
            self.add(k, t[a].s, "%s->%s( .. ) -> %s%s %s%s = ..; %s->%s( .. ) (a call's object%s)"
                     % (rtxt[:40], t[o - 1].text, cst, base, stars, name, name, t[o - 1].text,
                        ", the arm braced" if where == "arm" else ""), edits)

    # ---- resultlocal: `p = (T *) f( p );` -> `T *r = (T *) f( p ); p = r;` -------------------------------------------
    # (Vehicle::setTrackedTarget: `SimObject *child = (SimObject *) ssFindHighestPriorityChild( target ); target = child;`
    # matched: the call's result is a candidate of its own, which the round requests, where assigning the parameter in
    # place is no request.)
    def resultlocals(self):
        fn = self.fn
        t = fn.t
        k = "resultlocal"
        taken = self._names_taken(self._member_names())
        for st in fn.nodes:
            if st.kind != "simple" or st.decl:
                continue
            where = self._arm_ok(st)
            b = st.t1 - 1
            if where is None or t[b].text != ";" or st.t0 + 2 >= b or t[st.t0].kind != "id" or t[st.t0 + 1].text != "=":
                continue
            p = t[st.t0].text
            ty = fn.type_of_name(p, st.t0)
            if ty is None:
                continue                                   # a member or global: not a variable of the function
            r0 = st.t0 + 2
            cast, c0 = None, r0
            if t[r0].text == "(" and is_cast(t, r0, match_close(t, r0, b)):
                c = match_close(t, r0, b)
                cast, c0 = norm(fn.tx(r0 + 1, c)), c + 1
            elif t[r0].text in _CASTS and t[r0 + 1].text == "<":
                c = template_close(t, r0 + 1, b)
                if c is None or t[c + 1].text != "(" or match_close(t, c + 1, b) != b - 1:
                    continue
                cast, c0 = norm(fn.tx(r0 + 2, c)), c + 2
            close = b - 1 if cast is None or t[r0].text == "(" else b - 2
            if t[close].text != ")":
                continue
            o = self._call_open(c0, close)
            if o is None or o <= c0 or t[o - 1].kind != "id" or not self._is_call(o):
                continue
            callee = t[o - 1].text
            if o - 1 != c0 and t[o - 2].text not in ("->", "."):
                continue
            if self._has_call(c0, o - 1) or self._has_call(o + 1, close):
                self.refuse(k, "another call in the statement")
                continue
            args = [j for j in range(o + 1, close) if t[j].text == p and t[j - 1].text in ("(", ",")
                    and t[j + 1].text in (")", ",")]
            if not args:
                continue
            if any(t[j].text in ("++", "--") or t[j].text in _ASSIGN for j in range(r0, b)):
                self.refuse(k, "an increment or a store in the statement")
                continue
            rty = cast or ty
            stem = re.sub(r"^(ss|SS)?([Ff]ind|[Gg]et)?", "", callee) or callee
            words = re.findall(r"[A-Z][a-z0-9]*", stem)
            name = None
            for w in ([words[-1]] if words else []) + [stem]:
                w = w[0].lower() + w[1:] if w else w
                if w and w not in taken and w != p and w not in _NOT_TYPE and w not in SCALARS and w not in _BUILTIN_WORDS:
                    name = w
                    break
            if name is None:
                name = "result" if "result" not in taken else None
            if name is None:
                self.refuse(k, "a local's name would clash")
                continue
            base = rty.rstrip("*")
            stars = "*" * (len(rty) - len(base))
            rhs = fn.tx(r0, b)
            edits = self._declare_before(st, where, "%s %s%s = %s;" % (base, stars, name, rhs),
                                         "%s = %s;" % (p, name))
            if edits is None:
                self.refuse(k, "the statement is not on lines of its own")
                continue
            self.add(k, t[st.t0].s, "%s = %s( .. %s .. ) -> %s %s%s = ..; %s = %s;%s"
                     % (p, callee, p, base, stars, name, p, name, " (the arm braced)" if where == "arm" else ""), edits)

    # ---- the folding research's forms that show in the bytes (reference/BCC32-ALLOCATOR.md, "Expression folding") -----
    # floatrecip: `x / K` (a float, K a literal) is a long double reciprocal loaded first (`fld tbyte [1/K]; fmul x`);
    # `x * ( 1.0 / K )` folds in double and narrows (`fld x; fmul [c]`), `( 1.0f / K )` in float.  floatassoc: `x * a * b`
    # is two fmuls in source order, `x * ( a * b )` one constant.  decrcmpunsafe: `x < 1` / `x <= 0` against `x - 1 <
    # 0` (`dec; test; jge`), the same for `>= 1` / `> 0`; equal only where x - 1 cannot overflow (x != INT_MIN), so a
    # person checks it.  (`x < 1` against `x <= 0` is inequality's.)
    _FLOAT_LIT = re.compile(r"^(\d+\.\d*|\.\d+|\d+\.?\d*[eE][-+]?\d+)[fFlL]?$|^\d+[fF]$")

    def _float_lit(self, a, b):
        t = self.fn.t
        return b == a + 1 and t[a].kind == "num" and bool(self._FLOAT_LIT.match(t[a].text))

    def _paren_pair(self, a, b, op):
        """t[a:b] is `( u OP v )` with u and v single tokens -> (u index, v index) or None."""
        t = self.fn.t
        if b - a == 5 and t[a].text == "(" and t[b - 1].text == ")" and t[a + 2].text == op:
            return a + 1, a + 3
        return None

    def floatfolds(self):
        fn = self.fn
        t = fn.t
        done = set()
        for a, b in self._exprs():
            if self._templatey(a, b):
                continue
            nodes = []
            self._binnodes(a, b, nodes)
            for i, L, R, lv in nodes:
                op = t[i].text
                if (L[0], R[1]) in done:
                    continue
                whole = (L[0], R[1])
                cur = fn.tx(*whole)
                if op in ("/", "*") and "floatrecip" in self.kinds:
                    if op == "/" and self._float_lit(*R) and self._numcls(*L) == "float" and not self._float_lit(*L):
                        try:
                            kv = float(t[R[0]].text.rstrip("fFlL"))
                        except ValueError:
                            kv = 0.0
                        if not pure(t, *L):
                            self.refuse("floatrecip", "an operand with a side effect")
                        elif kv == 0.0 or math.frexp(kv)[0] in (0.5, -0.5):
                            # a power of two: 1/K is exact, `x / 2.0f` and `x * 0.5f` compile alike (fmul dword)
                            self.refuse("floatrecip", "K a power of two (its reciprocal is exact: no difference)")
                        else:
                            k = t[R[0]].text
                            lt = wrap(fn, fn.tx(*L), level(t, *L), 12)
                            for one in ("1.0f", "1.0"):
                                if one == "1.0f" and not k[-1] in "fF":
                                    continue
                                if one == "1.0" and k[-1] in "fFlL":
                                    continue
                                new = "%s * ( %s / %s )" % (lt, one, k)
                                self.add("floatrecip", t[L[0]].s, "%s -> %s" % (cur[:40], new[:50]),
                                         [(t[L[0]].s, t[R[1] - 1].e, new)])
                            done.add(whole)
                    elif op == "*" and self._numcls(*L) == "float":
                        pp = self._paren_pair(R[0], R[1], "/")
                        if pp and t[pp[0]].text in ("1.0f", "1.0", "1.0F", "1.f") and self._float_lit(pp[1], pp[1] + 1):
                            new = "%s / %s" % (wrap(fn, fn.tx(*L), level(t, *L), 12), t[pp[1]].text)
                            self.add("floatrecip", t[L[0]].s, "%s -> %s" % (cur[:40], new[:50]),
                                     [(t[L[0]].s, t[R[1] - 1].e, new)])
                            done.add(whole)
                if op == "*" and "floatassoc" in self.kinds and self._numcls(*whole) == "float":
                    lops = [o for o in top_ops(t, *L) if o[2] == 12]
                    pp = self._paren_pair(R[0], R[1], "*")
                    if len(lops) >= 1 and lops[-1][1] == "*" and self._float_lit(lops[-1][0] + 1, L[1]) and \
                            self._float_lit(*R):
                        x = (L[0], lops[-1][0])
                        new = "%s * ( %s * %s )" % (fn.tx(*x), t[lops[-1][0] + 1].text, t[R[0]].text)
                        self.add("floatassoc", t[L[0]].s, "%s -> %s" % (cur[:40], new[:50]),
                                 [(t[L[0]].s, t[R[1] - 1].e, new)])
                    elif pp and self._float_lit(pp[0], pp[0] + 1) and self._float_lit(pp[1], pp[1] + 1) and \
                            not (L[1] - L[0] == 1 and t[L[0]].kind == "num"):
                        new = "%s * %s * %s" % (fn.tx(*L), t[pp[0]].text, t[pp[1]].text)
                        self.add("floatassoc", t[L[0]].s, "%s -> %s" % (cur[:40], new[:50]),
                                 [(t[L[0]].s, t[R[1] - 1].e, new)])
                if op in ("<", "<=", ">=", ">") and "decrcmpunsafe" in self.kinds:
                    rt = fn.tx(*R)
                    lops = [o for o in top_ops(t, *L) if o[2] == 11]
                    if (op, rt) in (("<", "1"), ("<=", "0"), (">=", "1"), (">", "0")) and not lops:
                        if not pure(t, *L) or self._numcls(*L) != "int":
                            self.refuse("decrcmpunsafe", "not a pure integer expression (or its type is not known)")
                            continue
                        new = "%s - 1 %s 0" % (wrap(fn, fn.tx(*L), level(t, *L), 12), "<" if op in ("<", "<=") else ">=")
                        self.add("decrcmpunsafe", t[L[0]].s, "%s -> %s (equal unless x is INT_MIN)" % (cur[:40], new[:50]),
                                 [(t[L[0]].s, t[R[1] - 1].e, new)])
                    elif op in ("<", ">=") and rt == "0" and len(lops) == 1 and lops[0][1] == "-" and \
                            fn.tx(lops[0][0] + 1, L[1]) == "1" and pure(t, *L) and \
                            self._numcls(L[0], lops[0][0]) == "int":
                        new = "%s %s 1" % (fn.tx(L[0], lops[0][0]), op)
                        self.add("decrcmpunsafe", t[L[0]].s, "%s -> %s" % (cur[:40], new[:50]),
                                 [(t[L[0]].s, t[R[1] - 1].e, new)])

    # ---- calllocal: a call's result as an operand of arithmetic, named -------------------------------------------------
    # (GuiFancyList::drawHeaderCell: `Int32 length = strlen( buf ); for( Int32 i = length - 1; ..` gives `lea edi,[eax-1]`
    # where `strlen( buf ) - 1` gives `mov edi,eax; dec edi`: a register variable's `x - 1` is a lea, a call's result is
    # not one (reference/BCC32-ALLOCATOR.md, "Expression folding"); GuiButton::drawWrappedText: `Int32 width =
    # font->getStrWidth( line ); textAt.x += ( extent.x - width ) >> 1;`.  The reverse is onceuse's.)
    _CALL_NAMES = {"strlen": "length", "size": "count", "getStrWidth": "width", "atoi": "value", "atol": "value"}
    _C_RESULTS = {"strlen": "Int32", "atoi": "Int32", "atol": "Int32"}
    _ARITH = {"+", "-", "*", "/", "%", "<<", ">>", "&", "|", "^"}

    def _calllocal_name(self, m, taken):
        name = self._CALL_NAMES.get(m)
        if name is None:
            stem = re.sub(r"^(ss|SS)?([Ff]ind|[Gg]et)(?=[A-Z])", "", m) or m
            words = re.findall(r"[A-Z][a-z0-9]*", stem)
            w = words[-1] if words else stem
            name = w[0].lower() + w[1:]
        if name in taken or name in _NOT_TYPE or name in SCALARS or name in _BUILTIN_WORDS or name == m:
            return None
        return name

    def calllocals(self):
        fn = self.fn
        t = fn.t
        k = "calllocal"
        taken = self._names_taken(self._member_names())
        for st in fn.nodes:
            if st.kind == "for":
                if st.parent is None or st.parent.kind != "block" or not st.cond:
                    continue
                lo = st.cond[0]
                hi = next((i for i in range(*st.cond) if t[i].text == ";"), None)
                where = "block"
                if hi is None or lo == hi:
                    continue
            elif st.kind == "simple":
                where = self._arm_ok(st)
                lo, hi = st.t0, st.t1 - 1
                if where is None or t[hi].text != ";":
                    continue
            else:
                continue
            if not any(t[j].text in _ASSIGN for j in range(lo, hi)):
                continue                                   # no initialiser or assignment
            p = lo
            while p < hi:
                if not (t[p].kind == "id" or t[p].text == "(") or (p and t[p - 1].text in (".", "->", "::")) \
                        or (t[p].text == "(" and p and self._is_call(p)) or t[p].text in _NOT_TYPE:
                    p += 1
                    continue
                got = self._postfix(p, hi)
                if got is None or got[0] <= p + 1 or t[got[0] - 1].text != ")":
                    p += 1
                    continue
                end = got[0]
                o = self._call_open(p, end - 1)
                if o is None or not self._is_call(o) or t[o - 1].kind != "id" or (o - 1 != p and t[o - 2].text not in ("->", ".")):
                    p += 1
                    continue
                before = t[p - 1].text if p > lo else None
                binary_before = before in self._ARITH and p - 2 >= lo and \
                    (t[p - 2].kind in ("id", "num", "chr") or t[p - 2].text in (")", "]"))
                if not (t[end].text in self._ARITH or binary_before):
                    p = end
                    continue
                m = t[o - 1].text
                if self._has_call(lo, p) or self._has_call(end, hi) or self._has_call(p, o - 1):
                    self.refuse(k, "another call in the statement")
                    p = end
                    continue
                if any(t[j].text in ("++", "--", "?", "&&", "||") for j in range(lo, hi)) or \
                        sum(t[j].text in _ASSIGN for j in range(lo, hi)) > 1:
                    self.refuse(k, "an increment, a second store or a decision in the statement")
                    p = end
                    continue
                ty = self._C_RESULTS.get(m) if o - 1 == p else None
                if ty is None:
                    r = self._call_result(p, o)
                    if r is None and o - 1 != p and t[o - 2].text == "->":
                        # through a smart handle: `Resource<GFXFont> font; font->getStrWidth( .. )`
                        ot = self._etype(p, o - 2)
                        h = re.match(r"^Resource\s*<\s*(\w+)\s*>$", ot or "")
                        r = self._method(h.group(1), m) if h else None
                    if r is None:
                        self.refuse(k, "the callee's declaration is not in view")
                        p = end
                        continue
                    ty, ref = r
                    if ref:
                        self.refuse(k, "the callee returns a reference")
                        p = end
                        continue
                words = [w for w in re.sub(r"[*&]", " ", ty).split() if w not in _QUAL]
                if not (ty.endswith("*") or (words and all(w in SCALARS for w in words))):
                    self.refuse(k, "the callee's result is not a scalar or pointer")
                    p = end
                    continue
                name = self._calllocal_name(m, taken)
                if name is None:
                    self.refuse(k, "a local's name would clash")
                    p = end
                    continue
                call = fn.tx(p, end)
                head = fn.text[t[st.t0].s:t[p].s] + name + fn.text[t[end - 1].e:t[st.t1 - 1].e]
                base = ty.rstrip("*").rstrip()
                stars = "*" * (len(ty) - len(ty.rstrip("*")))
                edits = self._declare_before(st, where, "%s %s%s = %s;" % (base, stars, name, call), head)
                if edits is None:
                    self.refuse(k, "the statement is not on lines of its own")
                    p = end
                    continue
                self.add(k, t[p].s, "%s .. -> %s %s%s = %s; .. %s%s" % (
                    call[:40], base, stars, name, call[:30], name, " (the arm braced)" if where == "arm" else ""), edits)
                if st.kind == "for":
                    self._calllocal_infor(st, lo, hi, p, end, "%s %s%s = %s;" % (base, stars, name, call), name)
                p = end
        self._calllocal_cmps()
        self._calllocal_args()

    def _calllocal_args(self):
        """A call statement with a call as an argument, nothing else in it calling (`Sfx::Manager::Play( getManager(),
        IDSFX_PILOT_HIT );`) -> the argument's result named just before: `T *v = g(); f( v, .. );`, in a case arm also
        in braces of its own `{ T *v = g(); f( v, .. ); }` (Vehicle::updateArtilleryState's case 7, dad9c1ad: one table
        entry more, ahead of case 9's).  The name is the tool's."""
        fn = self.fn
        t = fn.t
        k = "calllocal"
        taken = self._taken()
        for st in fn.nodes:
            if st.kind != "simple" or st.decl:
                continue
            where = self._arm_ok(st)
            b = st.t1 - 1
            if where is None or t[b].text != ";" or t[b - 1].text != ")":
                continue
            o = self._call_open(st.t0, b - 1)
            if o is None or o <= st.t0 or not self._is_call(o) or t[o - 1].kind != "id":
                continue
            if any(op in _ASSIGN for _, op, _ in top_ops(t, st.t0, b)) or self._has_call(st.t0, o - 1):
                continue
            args, s = [], o + 1
            for q, op, lv in top_ops(t, o + 1, b - 1):
                if op == ",":
                    args.append((s, q))
                    s = q + 1
            if s < b - 1:
                args.append((s, b - 1))
            calls = [(s0, s1) for s0, s1 in args if self._has_call(s0, s1)]
            if len(calls) != 1:
                if len(calls) > 1:
                    self.refuse(k, "an argument call: another argument calls too (the order would change)")
                continue
            s0, s1 = calls[0]
            if t[s1 - 1].text != ")" or t[s0].kind != "id" or t[s0].text in _NOT_TYPE:
                continue
            got = self._postfix(s0, s1)
            o2 = self._call_open(s0, s1 - 1)
            if got is None or got[0] != s1 or o2 is None or not self._is_call(o2) or t[o2 - 1].kind != "id":
                continue
            if self._has_call(o2 + 1, s1 - 1):
                self.refuse(k, "an argument call: its own arguments call")
                continue
            ty, why = self._named_result(s0, o2)
            if why:
                self.refuse(k, "an argument call: " + why)
                continue
            name = self._cmp_name(s0, o2, s1, taken)
            if name is None:
                self.refuse(k, "an argument call: no fresh name")
                continue
            base = ty.rstrip("*").rstrip()
            stars = "*" * (len(ty) - len(ty.rstrip("*")))
            call = fn.tx(s0, s1)
            decl = "%s %s%s = %s;" % (base, stars, name, call)
            head = fn.text[t[st.t0].s:t[s0].s] + name + fn.text[t[s1 - 1].e:t[b].e]
            edits = self._declare_before(st, where, decl, head)
            if edits is None:
                self.refuse(k, "an argument call: the statement is not on lines of its own")
                continue
            self.add(k, t[s0].s, "%s as an argument -> %s %s%s = ..; .. ( %s ) (the name is the tool's)%s"
                     % (call[:40], base, stars, name, name, " (the arm braced)" if where == "arm" else ""), edits)
            sw = st.parent is not None and st.parent.parent is not None and st.parent.parent.kind == "switch"
            reg = fn.region(st)
            if where == "block" and sw and reg is not None:
                ind = fn.indent(st)
                tail = fn.text[t[b].e:reg[1]]
                self.add(k, t[s0].s, "%s as an argument -> { %s %s%s = ..; .. ( %s ) } in braces of its own in the "
                         "case arm (the name is the tool's)" % (call[:40], base, stars, name, name),
                         [(reg[0], reg[1], "%s{\n%s%s\n%s%s%s\n%s}" % (ind, ind, decl, ind, head, tail, ind))])

    def _named_result(self, p, o):
        """The type a local naming the call t[p:..] (its `(` at t[o]) takes -> (type, None), `const` kept on a pointer
        result (`const char *` for SimTagDictionary::getString); (None, why) for a callee not in view, a reference
        or class result, or a template parameter (`T *` of Vector<T>::address)."""
        m = self.fn.t[o - 1].text
        r = self._C_RESULTS.get(m) if o - 1 == p else None
        self._result_const = False
        r = (r, False) if r else self._call_result(p, o)
        if r is None:
            return None, "the callee's declaration is not in view"
        ty, ref = r
        ty = norm(ty)
        words = [w for w in re.sub(r"[*&]", " ", ty).split() if w not in _QUAL]
        if ref or not (ty.endswith("*") or (words and all(w in SCALARS for w in words))):
            return None, "the result is not a scalar or pointer"
        if re.search(r"\b[A-Z]\b", ty):
            return None, "the result is a template parameter"
        if self._result_const and ty.endswith("*") and not ty.startswith("const "):
            ty = "const " + ty
        return ty, None

    def _calllocal_cmp_site(self, st):
        """An if whose condition's first operand (before any top-level && || ?) is one comparison with a call (or a
        call chain) on a side -> [(p, end, o)] of those calls: t[p:end] the call, t[o] its `(`."""
        fn = self.fn
        t = fn.t
        a, b = st.cond
        cut = [q for q, op, lv in top_ops(t, a, b) if op in ("&&", "||", "?")]
        ce = cut[0] if cut else b
        ops = top_ops(t, a, ce)
        if len(ops) != 1 or ops[0][1] not in _CMP:
            return []
        q = ops[0][0]
        out = []
        for s0, s1 in ((a, q), (q + 1, ce)):
            if t[s1 - 1].text != ")" or not (t[s0].kind == "id" and t[s0].text not in _NOT_TYPE):
                continue
            got = self._postfix(s0, s1)
            if got is None or got[0] != s1:
                continue
            o = self._call_open(s0, s1 - 1)
            if o is None or not self._is_call(o) or t[o - 1].kind != "id":
                continue
            out.append((s0, s1, o))
        return out

    def _calllocal_cmps(self):
        """A call's result compared in an if's condition -> named: `T *v = f(); if( v != g() ..` (in place), `T *v;`
        at the function's top and `v = f();` before the if, and, when two or more ifs compare the same call, ONE
        function-level local assigned before each (Vehicle::updateArtilleryState on 15af4de3: `SimManager *server;`,
        `server = SimGame::get()->getManager( SimGame::SERVER ); if( server != getManager() ..` in cases 8 and 21).
        The name is the tool's: a constant argument's (`SimGame::SERVER` -> `server`), else the callee's."""
        fn = self.fn
        t = fn.t
        k = "calllocal"
        taken = self._taken()
        groups = {}
        for st in fn.nodes:
            if st.kind != "if" or st.parent is None:
                continue
            where = self._arm_ok(st)
            if where is None:
                continue
            for p, end, o in self._calllocal_cmp_site(st):
                r, why = self._named_result(p, o)
                if why:
                    self.refuse(k, "a compared call: " + why)
                    continue
                call = fn.tx(p, end)
                groups.setdefault(" ".join(call.split()), []).append((st, where, p, end, o, r))
        top = self._top_place()
        if top is None and fn.body.kids:
            r0 = fn.region(fn.body.kids[0])
            top = (r0[0], fn.indent(fn.body.kids[0])) if r0 else None
        for key, sites in groups.items():
            st0, _, p0, end0, o0, ty = sites[0]
            name = self._cmp_name(p0, o0, end0, taken)
            if name is None:
                self.refuse(k, "a compared call: no fresh name")
                continue
            base = ty.rstrip("*").rstrip()
            stars = "*" * (len(ty) - len(ty.rstrip("*")))
            decl = "%s %s%s;" % (base, stars, name)
            short = key[:40]
            asgs = []
            for st, where, p, end, o, _ in sites:
                head = fn.text[t[st.t0].s:t[p].s] + name + fn.text[t[end - 1].e:t[st.t1 - 1].e]
                edits = self._declare_before(st, where, "%s %s%s = %s;" % (base, stars, name, fn.tx(p, end)), head)
                if edits is None:
                    self.refuse(k, "a compared call: the if is not on lines of its own")
                    continue
                self.add(k, t[p].s, "%s compared -> %s %s%s = ..; if( %s .. ) (the name is the tool's)%s"
                         % (short, base, stars, name, name, " (the arm braced)" if where == "arm" else ""), edits)
                reg = fn.region(st)
                if where != "block" or reg is None or top is None or top[0] >= reg[0]:
                    continue
                one = [(reg[0], reg[0], "%s%s = %s;\n" % (fn.indent(st), name, fn.tx(p, end))),
                       (t[p].s, t[end - 1].e, name)]
                asgs.append(one)
                self.add(k, t[p].s, "%s compared -> %s at the function's top, %s = ..; before the if (the name is "
                         "the tool's)" % (short, decl, name), [(top[0], top[0], "%s%s\n" % (top[1], decl))] + one)
            if len(asgs) > 1:
                self.add(k, t[p0].s, "%s compared in %d ifs -> ONE %s at the function's top, assigned before each "
                         "(the name is the tool's)" % (short, len(asgs), decl),
                         [(top[0], top[0], "%s%s\n" % (top[1], decl))] + [x for one in asgs for x in one])

    def _cmp_name(self, p, o, end, taken):
        """A compared call's local: its one constant argument's name in lower case (`SimGame::SERVER` -> `server`),
        else the callee's (`getManager` -> `manager`), else that with a number (`manager2`): never a name the
        function, its parameters or its class's members use."""
        t = self.fn.t
        cands = []
        args = [x for x in t[o + 1:end - 1] if x.text != "::"]
        if len(args) == 1 or (args and all(x.kind == "id" for x in args) and t[end - 2].kind == "id"):
            c = t[end - 2].text
            if t[end - 2].kind == "id" and re.match(r"^[A-Z][A-Z0-9_]+$", c):
                cands.append(c.lower().split("_")[-1] if "_" in c else c.lower())
        m = t[o - 1].text
        stem = re.sub(r"^(ss|SS)?([Ff]ind|[Gg]et)(?=[A-Z])", "", m) or m
        words = re.findall(r"[A-Z][a-z0-9]*", stem)
        w = words[-1] if words else stem
        cands.append(w[0].lower() + w[1:])
        for c in cands:
            if c and c not in taken and c not in _NOT_TYPE and c not in SCALARS and c not in _BUILTIN_WORDS:
                return c
        return self._scope_name(cands[-1], taken)

    def _calllocal_infor(self, st, lo, hi, p, end, decl_core, name):
        """For a `for( x = f( .. ) - k; ..)` right after `T x;` (x's only declarator, x not mentioned after the loop):
        also `T n = f( .. ); for( T x = n - k; ..)`, the declaration gone (drawHeaderCell matched only so)."""
        fn = self.fn
        t = fn.t
        kids = st.parent.kids
        j = kids.index(st)
        prev = kids[j - 1] if j else None
        if prev is None or not prev.decl or len(prev.decl.decls) != 1 or prev.decl.decls[0][2] is not None:
            return
        d = prev.decl.decls[0]
        x = t[d[0]].text
        if d[1] or d[3] or d[4] or not (t[lo].text == x and t[lo + 1].text == "=") or \
                fn.mentions(x, st.t1, fn.body.t1) or fn.mentions(x, prev.t1, lo):
            return
        ty = fn.tx(prev.decl.a, prev.decl.b)
        reg = fn.region(prev)
        rst = fn.region(st)
        if reg is None or rst is None:
            return
        ind = fn.indent(st)
        new = fn.text[t[st.t0].s:t[lo].s] + ty + " " + fn.text[t[lo].s:t[p].s] + name + fn.text[t[end - 1].e:t[st.t1 - 1].e]
        self.add("calllocal", t[p].s, "%s .. -> %s .. for( %s %s = .. %s (the declaration into the for)"
                 % (fn.tx(p, end)[:40], decl_core[:40], ty, x, name),
                 [(reg[0], rst[0], ""), (rst[0], rst[0], "%s%s\n" % (ind, decl_core)), (t[st.t0].s, t[st.t1 - 1].e, new)])

    # ---- fieldlocal: `obj->field = ( a == b );` -> `U v = ( a == b ); obj->field = v;`, U the field's type ---------
    # (Vehicle::OrderGuard::execute: `UInt8 active = ( group == 0 ); owner->taskController->flags.active = active;`
    # matched: the comparison's byte is a candidate the colouring gives EAX, where stored in place it is a `setcc` into
    # the round's next register.  A byte field gets a UInt8 and a bool local: they compile differently.)
    _BYTE_TYPES = {"UInt8", "Int8", "bool", "char", "unsigned char", "signed char", "BYTE", "Bool"}

    def fieldlocals(self):
        fn = self.fn
        t = fn.t
        k = "fieldlocal"
        if fn.types is None:
            return
        members = self._member_names()
        taken = self._names_taken(members)
        for st in fn.nodes:
            if st.kind != "simple" or st.decl:
                continue
            where = self._arm_ok(st)
            b = st.t1 - 1
            if where is None or t[b].text != ";":
                continue
            eq = next((q for q, op, lv in top_ops(t, st.t0, b) if op == "="), None)
            if eq is None or eq == st.t0:
                continue
            lhs_through = any(x.text in ("->", ".") for x in t[st.t0:eq])
            if not lhs_through:
                continue
            r0 = eq + 1
            inner = (r0 + 1, b - 1) if t[r0].text == "(" and match_close(t, r0, b) == b - 1 else (r0, b)
            ops = top_ops(t, *inner)
            kind_ = None
            if any(op in _CMP for _, op, _ in ops) and not any(op in ("?", "=") for _, op, _ in ops):
                kind_ = "a comparison"
            elif any(op in ("&&", "||") for _, op, _ in ops) and not any(op in ("?", "=") for _, op, _ in ops):
                kind_ = "a condition"
            elif not ops and t[inner[0]].text == "!":
                kind_ = "a negation"
            elif any(op == "?" for _, op, _ in ops):
                q = next(x for x, op, _ in ops if op == "?")
                col = next((x for x, op, _ in ops if op == ":" and x > q), None)
                if col is not None and fn.tx(q + 1, col) in ("1", "true") and fn.tx(col + 1, inner[1]) in ("0", "false"):
                    kind_ = "a ?: of 1 and 0"
            if kind_ is None:
                continue
            if self._has_call(r0, b) or any(t[j].text in ("++", "--") or t[j].text in _ASSIGN for j in range(r0, b)) or \
                    self._has_call(st.t0, eq):
                self.refuse(k, "a call, an increment or a store in the statement")
                continue
            fty = fn.type_of(st.t0, eq)
            if fty is None:
                self.refuse(k, "the field's type is not in view")
                continue
            fty = norm(fty)
            if fty not in SCALARS and fty not in self._BYTE_TYPES:
                self.refuse(k, "the field is not a scalar")
                continue
            last = t[eq - 1].text if t[eq - 1].kind == "id" else None
            name = self._read_name(last, taken) if last else None
            if name is None:
                name = "value" if "value" not in taken else None
            if name is None:
                self.refuse(k, "a local's name would clash")
                continue
            types_ = [fty] + [u for u in ("UInt8", "bool") if u != fty] if fty in self._BYTE_TYPES else [fty]
            rhs = fn.tx(r0, b)
            for u in types_:
                edits = self._declare_before(st, where, "%s %s = %s;" % (u, name, rhs),
                                             "%s %s;" % (fn.tx(st.t0, r0), name))
                if edits is None:
                    self.refuse(k, "the statement is not on lines of its own")
                    break
                self.add(k, t[st.t0].s, "%s = %s -> %s %s = ..; .. = %s (%s, the field %s%s)"
                         % (fn.tx(st.t0, eq)[:40], rhs[:30], u, name, name, kind_, fty,
                            ", the arm braced" if where == "arm" else ""), edits)

    # ---- reread: a local holding a member read -> the member read again at each use ---------------------------------
    # (reference/BCC32-ALLOCATOR.md, "What keeps a value live without code": a second read of the same member in code
    # the first read dominates, nothing between that can change it, emits no code -- the optimizer's temporary holds
    # the first load -- but its base stays live to where the source writes it.  Reactor::capacity: `const T *t; if(
    # ( t = type ) != 0 ) { .. ( b ? .. ) + t->baseCapacity; }` -> `if( type ) { .. type->baseCapacity + ( b ? .. ); }`.
    # A tree written from a decompiler's output caches every loaded member in a local.  `cache` does the same for a
    # pointer local initialised in its declaration; this kind also takes `T x; if( ( x = e ) .. )` and `T x; x = e;`,
    # scalars, and writes the use first in a + or * (before a ?:'s join, where the read is still the test's load).)

    def _reread_source(self, a, b, members):
        """t[a:b] is a plain member read: `m` (a member of the class), `this->m`, `p->m`, `p->a.b`, `o->list[ K ]` with
        K a literal or an upper-case constant; -> its base names (the roots, `this` for a bare member), else None."""
        fn = self.fn
        t = fn.t
        if a >= b or t[a].kind != "id" or t[a].text in _CASTS:
            return None
        got = self._read_chain(a, b, members)
        if got is None or got[0] != b:
            return None
        if any(t[k].text == "(" for k in range(a, b)):
            return None
        if b == a + 1:
            return {"this"}
        if not any(t[k].text in (".", "->", "[") for k in range(a, b)):
            return None
        k = a
        while k < b:
            if t[k].text == "[":
                c = match_close(t, k, b)
                if not all(x.kind == "num" or (x.kind == "id" and _MACRO.match(x.text)) or x.text in ("+", "-", "*")
                           for x in t[k + 1:c]) or c == k + 1:
                    return None
                k = c + 1
            else:
                k += 1
        root = t[a].text
        if root != "this" and root in members and not fn.declared()[root] and root not in fn.params:
            return {"this", root}
        return {root}

    def _reread_between(self, lo, hi, bases, local_types, addr_only=False):
        """What in t[lo:hi] could change a member read whose base names are `bases` (or run before it): a call that is
        not a plain inline getter, new or delete, a store through memory or to a member or global, an assignment to a
        base, a label -> words for the label, None when nothing; 'label' when a label or case lies there.
        addr_only: the local holds the member's ADDRESS (or is a reference to it): no call or store moves a member,
        so only an assignment to a base (or its address taken) counts."""
        fn = self.fn
        t = fn.t
        loc = self._locals()
        for k in range(lo, hi):
            x = t[k]
            s = x.text
            if x.kind == "id" and s in ("case", "default", "goto"):
                return "label"
            if x.kind == "op" and s == ":" and k > 0 and t[k - 1].kind == "id" and t[k - 2].text in (";", "{", "}"):
                return "label"
            if addr_only:
                if x.kind == "op" and (s in _ASSIGN or s in ("++", "--")):
                    if s in _ASSIGN and k and t[k - 1].text in bases and (k < 2 or t[k - 2].text not in (".", "->", "::")):
                        return "the base %s assigned at L%d" % (t[k - 1].text, fn.line(x.s))
                    if s in ("++", "--") and ((k + 1 < hi and t[k + 1].text in bases) or (k and t[k - 1].text in bases)):
                        return "the base %s stepped at L%d" % (t[k + 1].text if t[k + 1].text in bases else t[k - 1].text,
                                                               fn.line(x.s))
                if x.kind == "op" and s == "&" and k + 1 < hi and t[k + 1].text in bases and not _operand_end(t[k - 1]):
                    return "the address of %s at L%d" % (t[k + 1].text, fn.line(x.s))
                continue
            if x.kind == "id" and s in ("new", "delete", "throw"):
                return "%s at L%d" % (s, fn.line(x.s))
            if x.kind == "op" and s == "(" and self._is_call(k):
                if k >= 3 and t[k - 2].text in ("->", ".") and t[k - 3].kind == "id" and t[k + 1].text == ")":
                    ty = local_types.get(t[k - 3].text) or fn.type_of_name(t[k - 3].text, k)
                    g = self._getter(ty, t[k - 1].text) if ty else None
                    if g and g[1]:
                        continue
                c = match_close(t, k)
                j = k - 1
                while j > lo and t[j - 1].text in (".", "->", "::") and t[j - 2].kind == "id":
                    j -= 2
                if t[k - 1].kind != "id":
                    return "a call through a pointer at L%d" % fn.line(x.s)
                return "the call %s( .. ) at L%d" % (fn.tx(j, k)[:30], fn.line(x.s)) if c > k + 1 else \
                    "the call %s() at L%d" % (fn.tx(j, k)[:30], fn.line(x.s))
            if x.kind == "op" and (s in _ASSIGN or s in ("++", "--")):
                if s == "=":
                    nd = self._node_at(k)
                    dd = nd.decl if nd is not None else None
                    if dd is None and nd is not None and nd.kind == "for":
                        dd = fn.for_init(nd)
                    if dd and any(d[2] and d[2][0] == k + 1 for d in dd.decls):
                        continue                    # a declaration's initialiser, not a store
                if s in _ASSIGN:
                    j = k - 1
                    # back to the statement's start, or a `)` (an if's condition: `if( c ) x = 1;`; a cast or a
                    # call's result before -> . counts as a store through memory, which it is)
                    while j >= 0 and t[j].text not in (";", "{", "}", "(", ")", ",", "?", ":", "&&", "||"):
                        j -= 1
                    lv = (j + 1, k)
                else:
                    if k + 1 < len(t) and t[k + 1].kind == "id" and (k == 0 or not _operand_end(t[k - 1])):
                        e = fn.chain_end(k + 1, len(t)) or k + 2
                        lv = (k + 1, e)
                    else:
                        j = k - 1
                        while j > lo and (t[j].kind == "id" or t[j].text in (".", "->", "]", "[") or
                                          t[j].kind == "num"):
                            j -= 1
                        lv = (j + 1, k)
                if lv[1] - lv[0] == 1 and t[lv[0]].kind == "id":
                    name = t[lv[0]].text
                    if name in bases:
                        return "the base %s assigned at L%d" % (name, fn.line(x.s))
                    if name in loc:
                        continue
                    return "a store to %s at L%d" % (name, fn.line(x.s))
                return "the store %s %s at L%d" % (fn.tx(*lv)[:30], s, fn.line(x.s))
            if x.kind == "op" and s == "&" and k + 1 < hi and t[k + 1].text in bases and not _operand_end(t[k - 1]):
                return "the address of %s at L%d" % (t[k + 1].text, fn.line(x.s))
        return None

    def _reread_sites(self):
        """[(name, decl node, def statement node or None, (e0, e1) the member read, cond group (g0, gc) or None, uses,
        why it is unsafe or None)] for the locals this kind rewrites; refusals counted under 'reread'."""
        fn = self.fn
        t = fn.t
        k = "reread"
        members = self._member_names()
        declared = fn.declared()
        self._locals()
        out = []
        for n in fn.nodes:
            if not n.decl or n.parent is None or n.parent.kind != "block" or n.kind != "simple":
                continue
            for name_i, ptr, init, ctor, arr in n.decl.decls:
                name = t[name_i].text
                if arr or ctor or declared[name] != 1 or name in fn.params:
                    continue
                if init is not None and t[init[0]].text == "{":
                    continue
                form = None
                if init is not None:
                    src, form = self._reread_src_form(init[0], init[1], ptr, members)
                    if src is None:
                        continue
                    later = [i for i in fn.mentions(name) if i >= n.t1]
                    if len(later) < 2:
                        continue                    # one use: onceuse's
                    site = (n, None, init, None, later, n.t1)
                else:
                    later = [i for i in fn.mentions(name) if i > name_i]
                    asg = [i for i in later if i + 1 < len(t) and t[i + 1].text == "="]
                    if len(asg) != 1:
                        continue
                    ai = asg[0]
                    if any(i < ai for i in later):
                        continue
                    st = self._node_at(ai)
                    grp = None
                    if st.kind == "simple" and not st.decl and st.t0 == ai and st.parent is n.parent:
                        e = (ai + 2, st.t1 - 1)
                        dend = st.t1
                    elif st.kind == "if" and st.cond[0] <= ai < st.cond[1] and t[ai - 1].text == "(" and \
                            not (ai >= 2 and self._is_call(ai - 1)):
                        g0 = ai - 1
                        gc = match_close(t, g0, st.cond[1])
                        e = (ai + 2, gc)
                        if any(t[j].text in ("&&", "||", "?") for j in range(st.cond[0], g0)):
                            self.refuse(k, "the assignment is evaluated under a condition (after && || ?)")
                            continue
                        if st.parent is None or st.parent.kind != "block":
                            self.refuse(k, "an else-if's condition: the uses after it are not dominated")
                            continue
                        if st.parent is not n.parent and not (n.parent.t0 <= st.t0 < n.parent.t1):
                            continue
                        grp = (g0, gc)
                        dend = gc + 1
                    else:
                        continue
                    src, form = self._reread_src_form(e[0], e[1], ptr, members)
                    if src is None:
                        continue
                    if form is not None and grp is not None:
                        self.refuse(k, "a member's address assigned in a condition")
                        continue
                    uses = [i for i in later if i != ai]
                    if len(uses) + (1 if grp else 0) < 2:
                        continue
                    if grp is None and st.parent is not n.parent:
                        continue
                    site = (n, st, e, grp, uses, dend)
                    later = uses
                n_, st, e, grp, uses, dend = site
                if "&" in ptr and form != "ref":
                    self.refuse(k, "a reference local")
                    continue
                if "*" not in ptr and form is None:
                    base = [x.text for x in t[n.decl.a:n.decl.b] if x.text not in _QUAL]
                    if not base or not all(w in SCALARS for w in base):
                        self.refuse(k, "not a scalar or pointer local")
                        continue
                # a reference local IS the member: a store through it, an increment, its address are the member's
                if form != "ref" and any(t[u + 1].text in _ASSIGN or t[u + 1].text in ("++", "--")
                                         or t[u - 1].text in ("&", "++", "--") for u in uses):
                    self.refuse(k, "the local is assigned again or its address taken")
                    continue
                # the uses must lie in the block the definition dominates
                home = (st or n).parent
                if any(not (home.t0 <= u < home.t1) for u in uses):
                    self.refuse(k, "a use outside the block of the definition")
                    continue
                lty = norm(fn.tx(n.decl.a, n.decl.b) + " " + ptr)
                ety = fn.type_of(e[0] + 1, e[1]) if form == "addr" else fn.type_of(*e)
                if ety is None:
                    self.refuse(k, "the member's type is not in view")
                    continue
                strip = self._type_canon
                if form == "addr":
                    ety = ety.rstrip("&") + "*"
                elif form == "ref":
                    lty = lty.rstrip().rstrip("&")
                    ety = ety.rstrip("&")
                if strip(lty) != strip(ety):
                    self.refuse(k, "the local's type is not the member's (a conversion)")
                    continue
                # the range the member must not change in: the definition to the last use, a loop holding a use
                # but not the definition to its end, the call whose arguments hold the last use to its close
                last = uses[-1]
                hi = last
                dpos = (st or n).t0
                for u in uses:
                    m = self._node_at(u)
                    while m is not None and not (m.t0 <= dpos < m.t1):
                        if m.kind in ("for", "while", "do"):
                            hi = max(hi, m.t1)
                        m = m.parent
                for j in range(last - 1, (self._node_at(last) or n).t0 - 1, -1):
                    if t[j].text == "(" and self._is_call(j):
                        c = match_close(t, j)
                        if c > last:
                            hi = max(hi, c)
                why = self._reread_between(dend, hi, src, {name: lty}, addr_only=form is not None)
                if why == "label":
                    self.refuse(k, "a label or case between the definition and a use")
                    continue
                if why is None and form is None and any(self._call_arg(u) for u in uses):
                    u = next(u for u in uses if self._call_arg(u))
                    why = "%s passed bare to a call at L%d (a reference parameter would bind the member)" % (
                        name, fn.line(t[u].s))
                out.append((name, n, st, e, grp, uses, why, form))
        return out

    def _type_canon(self, s):
        """A type's text without const and spaces, its base name followed through the typedefs
        (`SSVehicleESDamage *` -> `ESDamage*`)."""
        s = norm(re.sub(r"\bconst\b", "", s)).replace(" ", "")
        m = re.match(r"^(.*?)([*&]*)$", s)
        base, stars = m.group(1), m.group(2)
        types = self.fn.types
        for _ in range(8):
            td = (types.local[1].get(base) or types.typedefs.get(base)) if types is not None else None
            if not td or norm(td) == base:
                break
            m = re.match(r"^(.*?)([*&]*)$", norm(re.sub(r"\bconst\b", "", td)).replace(" ", ""))
            base, stars = m.group(1), m.group(2) + stars
        return base + stars

    def _reread_src_form(self, a, b, ptr, members):
        """The definition t[a:b] of a reread local declared with `ptr` -> (bases, form): form None for a plain member
        read, 'addr' for `&p->m` / `&m` / `&p->a.b` into a pointer local, 'ref' for `p->m` bound to a reference local;
        (None, None) when it is none of them."""
        t = self.fn.t
        if "&" in ptr:
            src = self._reread_source(a, b, members)
            return (src, "ref") if src is not None else (None, None)
        if t[a].text == "&" and ptr.count("*") == 1:
            src = self._reread_source(a + 1, b, members)
            return (src, "addr") if src is not None else (None, None)
        return self._reread_source(a, b, members), None

    def _reread_joins(self, kind, e, et, uses, drop, use_edits, note):
        """The combined variant (ssAreaRunPartDestructionWalk on 15af4de3^): two consecutive tests that both read the
        local, `if( !A ) continue; if( B ) S;` (or `return ..;`, where that equals falling off the block, as ifchain's
        gate asks) or `if( A ) { if( B ) S; }`, also joined as `if( A && B ) S;` with the member read again in both:
        the optimizer shares a member's address (or load) only inside one condition, so the reread alone and the join
        alone each score no better and the climb needs both in one step."""
        fn = self.fn
        t = fn.t
        ue = dict(zip(uses, use_edits))
        sp = fn.sp

        def has(a, b):
            return any(a <= u < b for u in uses)

        def render(a, b):
            base = t[a].s
            s = fn.text[base:t[b - 1].e]
            for u in sorted((u for u in uses if a <= u < b), reverse=True):
                s0, e0, new = ue[u]
                s = s[:s0 - base] + new + s[e0 - base:]
            return s

        def first_test(a, b):
            """The condition A of `if( !A )` as (text, level), the uses in it rewritten."""
            if t[a].text == "!" and level(t, a + 1, b) >= 14:
                if t[a + 1].text == "(" and match_close(t, a + 1, b) == b - 1:
                    return render(a + 2, b - 1), level(t, a + 2, b - 1)
                return render(a + 1, b), level(t, a + 1, b)
            if not has(a, b):
                neg = negations(fn, a, b)[0]
                return neg[1], neg[2]
            return None

        for blk in fn.blocks():
            kids = blk.kids
            for k, a1 in enumerate(kids):
                if a1.kind != "if" or a1.els is not None or not has(*a1.cond):
                    continue
                jt = self.jump(a1.then)
                if jt is not None and k + 1 < len(kids):
                    a2 = kids[k + 1]
                    rest = kids[k + 2:]
                    if a2.kind != "if" or a2.els is not None or not has(*a2.cond):
                        continue
                    ends = (not rest and self._jump_ends(blk, jt)) or (
                        len(rest) == 1 and rest[0].kind in ("return", "continue", "break")
                        and fn.ntx(rest[0]).replace(" ", "") == jt.replace(" ", ""))
                    if not ends:
                        self.refuse(kind, "a join of two tests: the jump does not equal what follows the second")
                        continue
                    reg = fn.region(a1, a2)
                    A = first_test(*a1.cond)
                    if reg is None or A is None:
                        self.refuse(kind, "a join of two tests: not on lines of their own, or the first test's "
                                          "negation reads the local")
                        continue
                    b0, b1 = a2.cond
                    wb = level(t, b0, b1) < 4
                    lead = fn.indent(a1) + "if" + fn.ksp + "(" + sp + wrap(fn, A[0], A[1], 4) + " && " + \
                        ("(" + sp if wb else "")
                    edits = drop + [(reg[0], t[b0].s, lead)] + ([(t[b1 - 1].e, t[b1 - 1].e, sp + ")")] if wb else []) \
                        + [x for u, x in ue.items() if not (a1.t0 <= u < a1.t1)]
                    self.add(kind, t[a1.t0].s, "%s read again, and `if( !A ) %s if( B ) ..` joined as `if( A && B ) ..`%s"
                             % (et[:40], jt, note), edits)
                    continue
                # nested: if( A ) { if( B ) S; }
                th = a1.then
                if th.kind != "block" or len(th.kids) != 1:
                    continue
                inner = th.kids[0]
                if inner.kind != "if" or inner.els is not None or not has(*inner.cond):
                    continue
                close = th.t1 - 1
                ls, le = fn.lstart(t[close].s), fn.lend(t[close].e)
                if fn.region(a1) is None or fn.text[ls:le].strip() != "}" or fn.region(inner) is None:
                    self.refuse(kind, "a join of nested tests: not on lines of their own")
                    continue
                a0, ab = a1.cond
                b0, b1 = inner.cond
                wa, wb = level(t, a0, ab) < 4, level(t, b0, b1) < 4
                edits = drop + [x for x in use_edits]
                if wa:
                    edits.append((t[a0].s, t[a0].s, "(" + sp))
                edits.append((t[ab - 1].e, t[b0].s, (sp + ")" if wa else "") + " && " + ("(" + sp if wb else "")))
                if wb:
                    edits.append((t[b1 - 1].e, t[b1 - 1].e, sp + ")"))
                edits.append((ls, le + 1, ""))
                delta = len(fn.indent(inner)) - len(fn.indent(a1))
                p = fn.lend(t[b1].e) + 1
                while delta > 0 and p < ls:
                    if fn.text[p:p + delta].strip() == "" and "\n" not in fn.text[p:p + delta]:
                        edits.append((p, p + delta, ""))
                    p = fn.lend(p) + 1
                self.add(kind, t[a1.t0].s, "%s read again, and `if( A ) { if( B ) .. }` joined as `if( A && B ) ..`%s"
                         % (et[:40], note), edits)

    def _reread_use(self, u, et, form):
        """The edit (s, e, new) that writes use t[u] of a reread local as the member: `x` -> et; for an address local
        `x->f` -> `p->m.f`, `*x` -> `p->m`, a bare `x` -> `&p->m` (in parentheses before a postfix operator)."""
        fn = self.fn
        t = fn.t
        if form != "addr":
            return (t[u].s, t[u].e, et)
        inner = et[1:].lstrip()                        # et is `&p->m`
        if u + 1 < len(t) and t[u + 1].text == "->":
            return (t[u].s, t[u + 1].e, inner + ".")
        if u and t[u - 1].text == "*" and not _operand_end(t[u - 2]):
            return (t[u - 1].s, t[u].e, inner)
        if u + 1 < len(t) and t[u + 1].text in ("[", "(", ".", "++", "--"):
            return (t[u].s, t[u].e, fn.P(et))
        return (t[u].s, t[u].e, et)

    def _reread_subst(self, a, b, uses, et):
        """The text of t[a:b] with each use (token index) in it replaced by et."""
        fn = self.fn
        t = fn.t
        base = t[a].s
        s = fn.text[base:t[b - 1].e]
        for u in sorted((u for u in uses if a <= u < b), reverse=True):
            s = s[:t[u].s - base] + et + s[t[u].e - base:]
        return s

    def rereads(self):
        fn = self.fn
        t = fn.t
        sites = self._reread_sites()
        nodes = []
        for a, b in self._exprs():
            if not self._templatey(a, b):
                self._binnodes(a, b, nodes)
        made = []                                   # (unsafe, edits) of each local's first variant
        for name, n, st, e, grp, uses, why, form in sites:
            kind = "reread" if why is None else "rereadunsafe"
            et = fn.tx(*e)
            note = "" if why is None else " [between: %s: check it]" % why
            if form == "addr":
                note = " (the member's address)" + note
            elif form == "ref":
                note = " (a reference local)" + note
            drop = []
            for m in ([n] + ([st] if st is not None and st.kind == "simple" else [])):
                reg = fn.region(m)
                if reg is None:
                    drop = None
                    break
                drop.append((reg[0], reg[1] + 1, ""))
            if drop is None:
                self.refuse(kind, "the declaration or assignment is not on lines of its own")
                continue
            tests = [None]
            if grp is not None:
                g0, gc = grp
                nx = t[gc + 1].text if gc + 1 < len(t) else ""
                end_ok = lambda j: j >= st.cond[1] or t[j].text in (")", "&&", "||", "?")
                if nx in ("!=", "==") and gc + 2 < st.cond[1] and t[gc + 2].text in ("0", "NULL") and end_ok(gc + 3):
                    k0 = "%s %s" % (nx, t[gc + 2].text)
                    alt = et if nx == "!=" else "!" + et
                    tests = [(g0, gc + 3, "%s %s" % (et, k0)), (g0, gc + 3, alt)]
                elif end_ok(gc + 1) and t[g0 - 1].text == "!":
                    tests = [(g0 - 1, gc + 1, "!" + et), (g0 - 1, gc + 1, et + " == 0")]
                elif end_ok(gc + 1):
                    tests = [(g0, gc + 1, et), (g0, gc + 1, et + " != 0")]
                else:
                    tests = [(g0, gc + 1, et)]
            use_edits = [self._reread_use(u, et, form) for u in uses]
            what = "T %s; ( %s = e )" % (name, name) if grp else "%s = e" % name
            for j, tt in enumerate(tests):
                cond = [] if tt is None else [(t[tt[0]].s, t[tt[1] - 1].e, tt[2])]
                edits = drop + cond + use_edits
                self.add(kind, t[e[0]].s, "%s, e = %s, used %d times -> %s read again at each use%s%s"
                         % (what, et[:40], len(uses) + (1 if grp else 0), et[:40],
                            "" if tt is None else " (the test `%s`)" % tt[2][:40], note), edits)
                if j == 0:
                    made.append((why is not None, edits))
                    if grp is None:
                        self._reread_joins(kind, e, et, uses, drop, use_edits, note)
                if form == "addr":
                    continue
                # the read first in a + or * (before a ?:'s join the read is still the dominating load)
                done = set()
                for i, L, R, lv in nodes:
                    if i in done or t[i].text not in ("+", "*") or R[0] not in uses or fn.chain_end(R[0], R[1]) != R[1]:
                        continue
                    done.add(i)
                    if _numclass(fn.type_of(*R)) not in ("int", "float"):
                        continue
                    if any(t[q].text in _ASSIGN or t[q].text in ("++", "--") for q in range(L[0], R[1])):
                        continue
                    rt = self._reread_subst(R[0], R[1], uses, et)
                    new = "%s %s %s" % (rt, t[i].text,
                                        wrap(fn, self._reread_subst(L[0], L[1], uses, et), level(t, *L), lv + 1))
                    inside = [x for x in use_edits if t[L[0]].s <= x[0] < t[R[1] - 1].e]
                    rest = [x for x in use_edits if x not in inside]
                    self.add(kind, t[e[0]].s, "%s -> %s read again, and first in `%s %s ..` at L%d%s%s"
                             % (what, et[:40], rt[:40], t[i].text, fn.line(t[i].s),
                                "" if tt is None else " (the test `%s`)" % tt[2][:40], note),
                             drop + cond + rest + [(t[L[0]].s, t[R[1] - 1].e, new)])
        if len(made) > 1:
            for unsafe in (False, True):
                pick = [ed for u, ed in made if unsafe or not u]
                if len(pick) < 2 or (unsafe and len(pick) == sum(1 for u, _ in made if not u)):
                    continue
                if any(overlap(x, y) for x, y in itertools.combinations(pick, 2)):
                    continue
                self.add("rereadunsafe" if unsafe else "reread", fn.S(fn.body),
                         "every such local (%d) read again at its uses%s" % (len(pick), " [some unsafe: check them]"
                                                                            if unsafe else ""),
                         [x for ed in pick for x in ed])


# ---------------------------------------------------------------------------------------------
# inlineapply: the one-expression inline functions of the headers

_INL = re.compile(r"\b(\w+::)?(~?\w+)\s*\(([^()]*)\)\s*(const\s*)?\{\s*return\s+([^;{}]+?)\s*;\s*\}")


class Inline:
    __slots__ = ("name", "cls", "params", "ptypes", "pat", "path", "private")

    def __init__(self, name, cls, params, ptypes, pat, path, private):
        self.name, self.cls, self.params, self.ptypes = name, cls, params, ptypes
        self.pat, self.path, self.private = pat, path, private


def _strip_comments(text):
    return re.sub(r"//[^\n]*|/\*.*?\*/", lambda m: " " * len(m.group(0)) if "\n" not in m.group(0) else
                  re.sub(r"[^\n]", " ", m.group(0)), text, flags=re.S)


def scan_inlines(text, path):
    """[Inline] of the functions in text whose body is one `return expr;`: a free inline, a member
    defined in its class, or `inline T C::f( .. ) { return .. }`."""
    text = _strip_comments(text)
    classes, _ = Types._scan(text, path)
    spans = [(b, _brace_end(text, b), name, text[max(0, b - 300):b]) for name, (_, b, _, _, _) in classes.items()]
    out = []
    for m in _INL.finditer(text):
        name = m.group(2)
        if name in _NOT_TYPE or name in ("operator", "if", "while", "for", "switch") or name.startswith("~"):
            continue
        params, ptypes = [], []
        ok = True
        for p in [x.strip() for x in m.group(3).split(",")] if m.group(3).strip() not in ("", "void") else []:
            p = p.split("=")[0].strip()
            ids = re.findall(r"[A-Za-z_]\w*", p)
            if len(ids) < 2 or ids[-1] in _BUILTIN_WORDS or ids[-1] in _QUAL:
                ok = False
                break
            params.append(ids[-1])
            ptypes.append(norm(p[:p.rfind(ids[-1])]))
        if not ok:
            continue
        toks, _, _ = tokenize(m.group(5))
        if not toks or not any(x.kind == "op" and x.text in _BIN and x.text not in ("?", ":", ",") for x in toks):
            continue
        if any(x.text in _ASSIGN or x.text in ("++", "--") for x in toks):
            continue
        cls = m.group(1)[:-2] if m.group(1) else None
        private = False
        if cls is None:
            inside = [s for s in spans if s[0] < m.start() < s[1]]
            if inside:
                s = min(inside, key=lambda s: s[1] - s[0])
                cls = s[2]
                body = text[s[0]:m.start()]
                acc = re.findall(r"\b(public|private|protected)\s*:", body)
                private = (acc[-1] != "public") if acc else re.search(r"\bclass\s+%s\b" % re.escape(cls), s[3]) is not None
            else:
                head = re.split(r"[;{}]", text[max(0, m.start() - 160):m.start()])[-1]
                if not re.search(r"\binline\b", head):
                    continue
        out.append(Inline(name, cls, params, ptypes, toks, path, private))
    return out


_INLINES = {}


def inline_index(cfg):
    key = cfg.src if cfg else None
    if key not in _INLINES:
        out = []
        if cfg is not None:
            for root, dirs, names in os.walk(cfg.src):
                dirs.sort()
                for n in sorted(names):
                    if n.lower().endswith((".h", ".hpp", ".inl")):
                        p = os.path.join(root, n)
                        try:
                            with open(p, errors="replace") as f:
                                out += scan_inlines(f.read(), p)
                        except OSError:
                            continue
        _INLINES[key] = out
    return _INLINES[key]


_HEADERS = {}
_REACH = {}
_FILE_INL = {}


def reachable_headers(cfg, text):
    """Basenames (lower case) of the headers a file includes, directly or through other headers (a
    header is found by its name anywhere under src/)."""
    key = cfg.src if cfg else None
    if key not in _HEADERS:
        found = {}
        if cfg is not None:
            for root, dirs, names in os.walk(cfg.src):
                for n in names:
                    if n.lower().endswith((".h", ".hpp", ".inl")):
                        found.setdefault(n.lower(), os.path.join(root, n))
        _HEADERS[key] = (found, {})
    found, memo = _HEADERS[key]
    inc = tuple(re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', text, re.M))
    if (key, inc) in _REACH:
        return _REACH[(key, inc)]
    seen = set()
    stack = [text]
    while stack:
        txt = stack.pop()
        for m in re.finditer(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', txt, re.M):
            base = os.path.basename(m.group(1).replace("\\", "/")).lower()
            if base in seen:
                continue
            seen.add(base)
            p = found.get(base)
            if p:
                if p not in memo:
                    try:
                        with open(p, errors="replace") as f:
                            memo[p] = f.read()
                    except OSError:
                        memo[p] = ""
                stack.append(memo[p])
    _REACH[(key, inc)] = seen
    return seen


class _Eff:
    """What a statement reads and writes (Gen._eff)."""
    __slots__ = ("r", "w", "rmem", "wmem", "mr", "mw", "exact", "call", "ret", "jump", "label")

    def __init__(self):
        self.r, self.w, self.mr, self.mw = set(), set(), set(), set()
        self.rmem = self.wmem = self.call = self.ret = self.jump = self.label = False
        self.exact = True


_NARROW = {"bool", "char", "short", "Int8", "UInt8", "Int16", "UInt16", "BYTE", "WORD", "Bool", "BOOL"}
_INTS = SCALARS - {"float", "double", "RealF", "RealD", "SimTime"}
_CMP = {"==", "!=", "<", ">", "<=", ">="}
_COMMUTE = {"==", "!=", "<", ">", "<=", ">=", "+", "*", "&", "|", "^"}
_MIRROR = {"<": ">", ">": "<", "<=": ">=", ">=": "<="}
_SPLIT_LV = {5, 6, 7, 10, 11, 12}


def _numclass(ty):
    """'int', 'float' or 'ptr' for a type's text; None when it is none of them."""
    if not ty:
        return None
    ty = norm(ty).rstrip("&")
    if ty.endswith(("*", "[]")):
        return "ptr"
    words = ty.split()
    if words and all(w in SCALARS for w in words):
        return "float" if set(words) & {"float", "double", "RealF", "RealD", "SimTime"} else "int"
    return None


def _operand_start(x):
    return x.kind in ("id", "num", "str", "chr") or x.text in ("(", "!", "~", "-", "*", "&")


def apply_edits(text, edits):
    """text with the (start, end, new) edits made; they must not overlap."""
    out = text
    last = None
    for s, e, new in sorted(edits, key=lambda x: (x[0], x[1]), reverse=True):
        if last is not None and e > last:
            raise ValueError("overlapping edits")
        out = out[:s] + new + out[e:]
        last = s
    return out


def overlap(ea, eb):
    for s1, e1, _ in ea:
        for s2, e2, _ in eb:
            if s1 < e2 and s2 < e1 or (s1 == s2 and (e1 == s1 or e2 == s2)):
                return True
            if (e1 == s1 and s2 < s1 < e2) or (e2 == s2 and s1 < s2 < e1):
                return True
    return False


# the generators of the section-A kinds: (kinds it emits, Gen method)
_RUNS = ((("onceuse",), "onceuses"), (("swapstmt", "swapunsafe"), "swapstmts"), (("splitasgn",), "splitasgns"),
         (("commute",), "commutes"), (("chainasgn",), "chainasgns"), (("splitvar",), "splitvars"),
         (("mergevar",), "mergevars"), (("movetouse",), "movetouses"), (("callternary",), "callternaries"),
         (("retvar",), "retvars"), (("elsereturn",), "elsereturns"), (("paramcopy",), "paramcopies"),
         (("derefhoist",), "derefhoists"), (("scopeblock",), "scopeblocks"), (("wrapblock",), "wrapblocks"), (("constlocal",), "constlocals"),
         (("reversecond",), "reverseconds"), (("caseblock",), "caseblocks"), (("tailjoin",), "tailjoins"),
         (("inlineapply",), "inlineapplies"), (("addrinline",), "addrinlines"), (("loophoist",), "loophoists"),
         (("inequality",), "inequalities"), (("expandpartial",), "expandpartials"), (("returnbreak",), "returnbreaks"),
         (("boolset",), "boolsets"), (("addrindex",), "addrindexes"), (("preinc",), "preincs"), (("incdec",), "incdecs"),
         (("negate",), "negates"), (("demorgan",), "demorgans"), (("condzero",), "condzeros"), (("structref",), "structrefs"),
         (("parens",), "parenses"), (("switchchain",), "switchchains"), (("forwhile", "forwhileunsafe"), "forwhiles"),
         (("namedstring",), "namedstrings"), (("boollocal",), "boollocals"), (("shadowdecl",), "shadowdecls"),
         (("guardpullunsafe",), "guardpulls"), (("callargs",), "callargses"), (("condternary",), "condternaries"),
         (("namedtemp",), "namedtemps"), (("addrtemp",), "addrtemps"), (("retlocal",), "retlocals"), (("emptyblock",), "emptyblocks"),
         (("addrderef",), "addrderefs"), (("sharedcounter",), "sharedcounters"), (("casesink",), "casesinks"),
         (("getterlocal", "getterlocalunsafe"), "getterlocals"), (("readlocal",), "readlocals"), (("chainsplit",), "chainsplits"),
         (("ctorinit",), "ctorinits"), (("deadreturn",), "deadreturns"), (("zeroinit",), "zeroinits"),
         (("pointerwalk",), "pointerwalks"), (("shiftmul", "mulfold"), "shiftmuls"), (("predlocal",), "predlocals"),
         (("resultlocal",), "resultlocals"), (("fieldlocal",), "fieldlocals"), (("calllocal",), "calllocals"),
         (("floatrecip", "floatassoc", "decrcmpunsafe"), "floatfolds"), (("ctorargs",), "ctorargses"),
         (("declswap",), "declswaps"), (("accessortemp",), "accessortemps"), (("splitcounter",), "splitcounters"),
         (("forscope",), "forscopes"), (("unwrapblock",), "unwrapblocks"), (("bodydecl",), "bodydecls"), (("declmove",), "declmoves"),
         (("reread", "rereadunsafe"), "rereads"), (("incuse",), "incuses"), (("elsebreak",), "elsebreaks"),
         (("samereg",), "sameregs"), (("getteruse",), "getteruses"), (("deaddef",), "deaddefs"),
         (("boolcmp",), "boolcmps"))


def _composed(text, first, last, cfg, line, lab, at):
    """elsereturn's else-if at `line` (label `lab`), then the arms of the if/else at line `at` swapped (reversecond, the
    first spelling), then every top declaration moved to where it is first assigned (movetouse), each applied to the
    text the step before left -> (position, label, [one edit: the function's lines]) or None when the first two are
    not generated.  The parts that are not generated are left out of the label."""
    def step(body, lo, hi, kind, pick):
        try:
            vs, _, _ = generate(body, lo, hi, [kind], 1, cfg, compose=False)
        except (ParseError, IndexError, ValueError):
            return None
        v = next((v for v in vs if pick(v)), None)
        if v is None:
            return None
        new = apply_edits(body, v[3])
        return new, hi + new.count("\n") - body.count("\n"), v
    got = step(text, first, last, "elsereturn", lambda v: v[1] == line and v[2] == lab)
    if got is None:
        return None
    body, hi, _ = got
    got = step(body, first, hi, "reversecond", lambda v: v[1] == at)
    if got is None:
        return None
    body, hi, v2 = got
    words = ["the if/else at L%d: %s" % (at, v2[2])]
    got = step(body, first, hi, "movetouse", lambda v: v[2].startswith("every T x;"))
    if got is not None:
        body, hi, v3 = got
        words.append(v3[2])
    starts = [0] + [m.end() for m in re.finditer("\n", text)]
    lo_off = starts[first - 1]
    hi_off = starts[last] if last < len(starts) else len(text)
    bstarts = [0] + [m.end() for m in re.finditer("\n", body)]
    new = body[bstarts[first - 1]:bstarts[hi] if hi < len(bstarts) else len(body)]
    return lo_off, "%s, with %s" % (lab, "; ".join(words)), [(lo_off, hi_off, new)]


def generate(text, first, last, kinds=DEFAULT, depth=1, cfg=None, compose=True, inlines=True):
    """The shape variants of the function at lines first..last ->
    (variants [(kind, line, label, edits)], refusals Counter{(kind, why): n}, duplicates)."""
    fn = Fn(text, first, last, cfg)
    if set(kinds) & _TYPED:
        fn.types = Types(cfg, text)
    g = Gen(fn, kinds, depth)
    g.cfg = cfg
    if g.kinds & {"ifchain", "earlyret", "gatenest", "earlyblock"}:
        g.chains()
    if "ternary" in g.kinds:
        g.ternaries()
    if g.kinds & {"structcopy", "compound"}:
        g.structs()
    if g.kinds & {"compound", "compoundint"}:
        g.compounds()
    if "loopvar" in g.kinds:
        g.loopvars()
    if "decl" in g.kinds:
        g.declarations()
        g.decl_more()
    if "cache" in g.kinds:
        g.caches()
    for kind, run in (("inttype", g.inttypes), ("retternary", g.retternaries), ("loopform", g.loopforms),
                      ("emptysize", g.emptysizes), ("indexwalk", g.indexwalks), ("asgncond", g.asgnconds),
                      ("cacheunsafe", g.unsafe_caches)):
        if kind in g.kinds:
            run()
    for kinds_, run in _RUNS:
        if g.kinds & set(kinds_):
            getattr(g, run)()
    for line, lab, at in (g.compose if compose else []):
        v = _composed(text, first, last, cfg, line, lab, at)
        if v is not None:
            g.add("elsereturn", v[0], v[1], v[2])
    seen = {}
    out = []
    dup = 0
    for v in g.out:
        try:
            body = apply_edits(text, v[3])
        except ValueError:
            g.skip[(v[0], "overlapping edits (tool)")] += 1
            continue
        if body == text:
            continue
        if body in seen:
            dup += 1
            continue
        seen[body] = len(out)
        out.append(v)
    if inlines:
        for v in _inline_variants(text, fn, kinds, cfg, g.skip):
            body = apply_edits(text, v[3])
            if body == text or body in seen:
                dup += body != text
                continue
            seen[body] = len(out)
            out.append(v)
    return out, g.skip, dup


INLINE_FNS = 3          # same-file inlines a function expands whose statements the kinds rewrite too
INLINE_VARIANTS = 60    # their variants at most, all inlines together
# kinds that read the function itself, not a statement (its callers, its parameters' copies, other inlines)
_NOT_IN_INLINES = {"retlocal", "samereg", "sharedcounter", "paramcopy", "inlineapply", "addrinline", "deadreturn"}
_INLINE_DEF = re.compile(r"(?:^|[;}\s])(?:static\s+)?inline\s+[^;{}()]*?\b(\w+)\s*\([^;{}]*\)\s*(?:const\s*)?\{", re.M)


def _inline_variants(text, fn, kinds, cfg, skip):
    """The kinds applied to the same-file inlines (`inline` or `static inline` functions defined in this file) that
    the function calls, nearest above it first, at most INLINE_FNS of them and INLINE_VARIANTS variants: the radar
    constructor matched from `Int32 t = a - b;` in its helper chordSquared (86f7ef4f), a statement of the inline.
    Each label says which inline: `[inline NAME] ..`."""
    t = fn.t
    called = {t[i].text for i in range(fn.body.t0, fn.body.t1 - 1)
              if t[i].kind == "id" and t[i + 1].text == "(" and t[i - 1].text not in (".", "->")}
    if not called:
        return []
    pre = _strip_comments(text)
    starts = []
    for m in _INLINE_DEF.finditer(pre):
        name = m.group(1)
        at = m.end() - 1
        if name not in called or name == fn.name or fn.lo <= at < fn.hi:
            continue
        starts.append((abs(fn.lo - at), name, text.count("\n", 0, m.start() + 1) + 1, at))
    starts.sort()
    ks = [k for k in kinds if k not in _NOT_IN_INLINES]
    out = []
    for _, name, line, brace in starts[:INLINE_FNS]:
        try:
            end = _brace_end(pre, brace)
        except (IndexError, ValueError):
            continue
        last = text.count("\n", 0, end) + 1
        first = line
        try:
            vs, sk, _ = generate(text, first, last, ks, 1, cfg, compose=False, inlines=False)
        except (ParseError, IndexError, ValueError, KeyError, AttributeError):
            skip[("inline", "%s does not parse as a function" % name)] += 1
            continue
        for v in vs:
            if len(out) >= INLINE_VARIANTS:
                skip[("inline", "past %d variants of the same-file inlines" % INLINE_VARIANTS)] += 1
                break
            out.append((v[0], v[1], "[inline %s] %s" % (name, v[2])) + tuple(v[3:]))
    return out


def edit_lines(text, edits):
    """(first, last) source lines an edit list changes (an insertion counts as the line it goes before)."""
    lines = []
    for s, e, _ in edits:
        lines.append(text.count("\n", 0, s) + 1)
        lines.append(text.count("\n", 0, max(s, e - 1)) + 1)
    return min(lines), max(lines)


def within(text, vs, first, last):
    """The variants whose every edit lies in lines first..last (`ssm try --shapes --within FIRST-LAST`)."""
    out = []
    for v in vs:
        lo, hi = edit_lines(text, v[3])
        if first <= lo and hi <= last:
            out.append(v)
    return out


def map_span(old, new, first, last):
    """Lines first..last of `old` as lines of `new` (a climb's later body): the first and last line of the range
    that survive, by difflib's matching blocks, widened over lines inserted inside it."""
    import difflib
    a, b = old.split("\n"), new.split("\n")
    if a == b:
        return first, last
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    m = {}
    for i, j, n in sm.get_matching_blocks():
        for d in range(n):
            m[i + d + 1] = j + d + 1
    lo = next((m[x] for x in range(first, last + 1) if x in m), None)
    hi = next((m[x] for x in range(last, first - 1, -1) if x in m), None)
    if lo is None or hi is None:
        return first, last
    return lo, hi


def label(v):
    kind, line, what, _ = v
    return "L%d %s: %s" % (line, kind, what)


def is_locator(name):
    """A variant (by its label) that is a locator: never applied, never combined (`--apply` should refuse
    it as it refuses `(void) &x;`)."""
    return "[locator]" in name or name.startswith("(void) &")


WIDTH = {2: 10, 3: 7}        # how many of the best single variants each depth combines
CAP = 60                     # compiles per depth


def combine(rows, ext, k0, vs, depth, text, have=()):
    """Depth 2 and 3: the single shape variants (rows k0.. of `ssm try`) that raise the layout-blind
    score, or else bring the function's length closer to the original's, taken two and three at a
    time (edits that overlap cannot both apply).  -> (bodies [(label, text, "")], report lines)."""
    from .search import improves
    base = rows[0]
    off = abs(base[5] - ext[0]) if 0 in ext else None
    raise_, closer, lower = [], [], []
    for j in range(len(vs)):
        k = k0 + j
        r = rows[k]
        if r[2] < 0 or is_locator(r[0]):
            continue
        # a raise as the climb takes one (search.improves: not by the layout-blind count alone with the length
        # moving away from the original's)
        if r[3] > base[3] and improves(r, base, ext.get(k)):
            raise_.append(k)
        elif off is not None and k in ext and abs(r[5] - ext[k]) < off:
            closer.append(k)
        elif len(r) > 8 and len(base) > 8 and 0 <= r[8] < base[8]:
            # the graded distance lower alone (ProfileDelegate::onMessage on 31b5628^: one counter for two loops is
            # exact -1, layout +0, distance 31 -> 27 by itself, and MATCH with the split moved back to the cast)
            lower.append(k)
    pool = sorted(raise_ + closer, key=lambda k: (rows[k][1] != MATCH, -rows[k][3], -rows[k][2],
                                                  abs(rows[k][5] - ext.get(k, rows[k][5])), k))
    pool += sorted(lower, key=lambda k: (rows[k][8], k))
    report = ["depth: %d single variants qualify (%d raise the layout-blind score, %d bring the length closer to the "
              "original's %s bytes, %d lower the graded distance only)" % (len(pool), len(raise_), len(closer),
                                                                          ext.get(0, "?"), len(lower))]
    out = []
    seen = set(have)
    for d in range(2, depth + 1):
        width = pool[:WIDTH[d]]
        n = lap = cap = same = 0
        for combo in itertools.combinations(width, d):
            edits = [vs[k - k0][3] for k in combo]
            if any(overlap(x, y) for x, y in itertools.combinations(edits, 2)):
                lap += 1
                continue
            if n >= CAP:
                cap += 1
                continue
            body = apply_edits(text, [e for x in edits for e in x])
            if body in seen:
                same += 1
                continue
            seen.add(body)
            out.append((" + ".join(label(vs[k - k0]) for k in combo), body, ""))
            n += 1
        report.append("depth %d: the best %d of them, %d at a time: %d compiled, %d skipped (overlapping edits), "
                      "%d skipped (more than %d), %d skipped (same text)" % (d, len(width), d, n, lap, cap, CAP, same))
    return out, report


def summary(rows, mine, refused, report):
    """The lines `ssm try --shapes` prints after its ranking."""
    out = []
    ok = [k for k in mine if rows[k][2] >= 0]
    bad = [k for k in mine if rows[k][2] < 0]
    base = rows[0]
    out.append("shapes: %d variants compiled, %d did not; %d MATCH; %d raise the layout-blind score, %d lower it"
               % (len(ok), len(bad), sum(1 for k in ok if rows[k][1] == MATCH),
                  sum(1 for k in ok if rows[k][3] > base[3]), sum(1 for k in ok if rows[k][3] < base[3])))
    if bad:
        out.append("  failed to compile (a tool bug unless the cause is outside the rewrite), e.g. #%d %s: %s"
                   % (bad[0], rows[bad[0]][0], rows[bad[0]][7]))
    out += ["  " + r for r in report]
    if refused:
        by = {}
        for (kind, why), n in refused.items():
            by.setdefault(kind, []).append((n, why))
        out.append("sites refused (a rewrite whose meaning could change, or whose text could not be placed):")
        for kind in KINDS:
            if kind in by:
                for k, (n, why) in enumerate(sorted(by[kind], reverse=True)):
                    out.append("  %-10s %3d  %s" % (kind if k == 0 else "", n, why))
    return "\n".join(out)


def reparses(text, first, last):
    """Whether text still parses as a function in lines first..last (for checks)."""
    try:
        Fn(text, first, last)
        return True
    except (ParseError, IndexError):
        return False
