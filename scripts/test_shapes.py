#!/usr/bin/env python3
"""Checks for ssm/shapes.py (`ssm try --shapes`), without compiling.

A small synthetic function per kind: the variants it must produce (by their text), that every
variant parses back as a function, and that sites where the rewrite could change the meaning are
refused.  Then one real function (Herc::processCollision as it was before it matched): the form that
matched is among the variants.

    PYTHONPATH=. python3 scripts/test_shapes.py
"""
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from ssm import shapes, units  # noqa: E402
from ssm.config import Config  # noqa: E402

FAILS = []


def gen(src, kinds):
    text = src.strip("\n") + "\n"
    it = [i for i in units.items(text) if i.kind == "func"][-1]
    vs, skip, dup = shapes.generate(text, it.core[0], it.core[1], kinds)
    bodies = []
    at = len("\n".join(text.split("\n")[:it.core[0] - 1]))      # the function's first line, as an offset
    for v in vs:
        body = shapes.apply_edits(text, v[3])
        nl = body.count("\n") - text.count("\n")
        # an edit above the function (a same-file inline's) moves its first line too
        above = shapes.apply_edits(text[:at], [e for e in v[3] if e[1] <= at]) if all(
            e[1] <= at or e[0] >= at for e in v[3]) else text[:at]
        up = above.count("\n") - text[:at].count("\n")
        if not shapes.reparses(body, it.core[0] + up, it.core[1] + nl):
            FAILS.append("does not parse back: %s" % shapes.label(v))
        bodies.append(body)
    return bodies, skip


def pt_class():
    return """
class Point3F
{
public:
   float x, y, z;
   Point3F &set( float, float, float );
};
"""


def check(name, cond):
    print("%-4s %s" % ("ok" if cond else "FAIL", name))
    if not cond:
        FAILS.append(name)


def has(bodies, *frags):
    flat = [" ".join(b.split()) for b in bodies]
    return any(all(" ".join(f.split()) in b for f in frags) for b in flat)


def refused(skip, kind, words):
    return any(k == kind and words in why for (k, why) in skip)


NODE = """
struct Node { Node *next; Int32 v; Int32 w; float f; };
"""


def section_a():
    """The kinds of reference/SWEEP-TECHNIQUES.md section A: a site each rewrites, a site each refuses."""
    # onceuse
    b, s = gen(NODE + """
void f( Node *n, Int32 k )
{
   Int32 key = n->v;
   g( key, k );
   UInt32 r = h();
   if( r % 3 == 0 )
      g( 1, 2 );
}
""", ["onceuse"])
    check("onceuse: a local read once, inlined", has(b, "g( n->v, k );") and not has(b, "Int32 key = n->v; g( n->v"))
    check("onceuse: a call result used by the next statement", has(b, "if( h() % 3 == 0 )"))
    b, s = gen(NODE + """
void f( Node *n, Int32 k )
{
   Int32 key = n->v;
   h();
   g( key, k );
   Int32 c = r();
   x();
   g( c, 1 );
   UInt8 b = k + 300;
   g( b, 2 );
}
""", ["onceuse"])
    check("onceuse: a call between declaration and use is refused", not has(b, "g( n->v, k )") and refused(s, "onceuse", "a call"))
    check("onceuse: a call initialiser with a statement between is refused", not has(b, "g( r(), 1 )") and refused(s, "onceuse", "statement between"))
    check("onceuse: a narrow local is refused", not has(b, "g( k + 300, 2 )") and refused(s, "onceuse", "narrow"))
    b, s = gen(NODE + """
void f( Node *n, Int32 k )
{
   g( n->next->v, k );
   if( n->w == k )
      h();
}
""", ["onceuse"])
    check("onceuse: name a value: an argument", has(b, "Int32 v = n->next->v; g( v, k );"))
    check("onceuse: name a value: a compared operand", has(b, "Int32 w = n->w; if( w == k )"))
    b, s = gen(NODE + """
void f( Node *n, Int32 k )
{
   g( h(), n->next->v );
}
""", ["onceuse"])
    check("onceuse: name a value after a call is refused", not has(b, "Int32 v = n->next->v;") and refused(s, "onceuse", "evaluated first"))

    # swapstmt
    b, s = gen(NODE + """
void f( Node *n, Int32 k )
{
   Int32 a = k + 1;
   Int32 c = k * 2;
   n->v = a;
   g( c );
   n->w = c;
}
""", ["swapstmt", "swapunsafe"])
    check("swapstmt: two independent declarations", has(b, "Int32 c = k * 2; Int32 a = k + 1;"))
    check("swapstmt: a store and a declaration it does not read", not has(b, "n->v = a; Int32 a"))
    check("swapstmt: a call and a store are not swapped", not has(b, "n->w = c; g( c );"))
    b, s = gen(NODE + """
void f( Node *n, Node *m )
{
   n->v = 1;
   m->w = 2;
   n->v = 3;
   m->v = 4;
}
""", ["swapstmt", "swapunsafe"])
    check("swapunsafe: stores to differently named members, labelled", has(b, "m->w = 2; n->v = 1;"))
    check("swapunsafe: stores to one member name are not swapped", not has(b, "m->v = 4; n->v = 3;"))
    check("swapstmt: swapunsafe is not in the default set", "swapunsafe" not in shapes.DEFAULT and "swapunsafe" in shapes.SWEEP)

    # splitasgn
    b, s = gen("""
void f( Int32 row, Int32 choice, float s )
{
   Int32 index;
   index = row * 9 + choice;
   g( index );
   Int32 x = row << 8;
   g( x );
   Int32 y = s * 2.0f;
   g( y );
}
""", ["splitasgn"])
    check("splitasgn: x = a op b -> x = a; x op= b", has(b, "index = row * 9; index += choice;"))
    check("splitasgn: and the other operand split off", has(b, "index = choice; index += row * 9;"))
    check("splitasgn: a declaration split", has(b, "Int32 x = row; x <<= 8;"))
    check("splitasgn: a float operand into an Int32 is refused", not has(b, "Int32 y = s;") and refused(s, "splitasgn", "type"))
    b, s = gen("""
void f( Int32 row, Int32 choice )
{
   Int32 index = row * 9;
   index += choice;
   g( index );
   index = row;
   index -= index + 1;
}
""", ["splitasgn"])
    check("splitasgn: the reverse", has(b, "Int32 index = row * 9 + choice;"))
    check("splitasgn: the reverse refused when b reads x", not has(b, "index = row - ( index + 1 )") and refused(s, "splitasgn", "b reads x"))

    # commute
    b, s = gen("""
void f( Int32 exclude, Int32 i, float dist, float range, Int32 a, Int32 mask )
{
   if( exclude != i )
      g( a & mask );
   if( dist < range )
      g( a + i * 2 + exclude );
   g( h() == k() );
}
""", ["commute"])
    check("commute: != swapped", has(b, "if( i != exclude )"))
    check("commute: < mirrored", has(b, "if( range > dist )"))
    check("commute: & swapped", has(b, "g( mask & a );"))
    check("commute: a chain keeps its tree", has(b, "g( exclude + ( a + i * 2 ) );") and not has(b, "exclude + a + i * 2"))
    check("commute: two calls are not swapped", not has(b, "k() == h()") and refused(s, "commute", "both operands call"))

    # chainasgn
    b, s = gen("""
struct R { Int32 left; Int32 right; UInt8 b; };
void f( R *r, Int32 k )
{
   r->left = 0;
   r->right = 0;
   r->left = k;
   r->b = k;
}
""", ["chainasgn"])
    check("chainasgn: two stores of one value -> a chain", has(b, "r->left = r->right = 0;") and has(b, "r->right = r->left = 0;"))
    check("chainasgn: destinations of different types are refused", not has(b, "r->left = r->b = k;") and refused(s, "chainasgn", "types"))
    b, s = gen("""
void f( Int32 a, Int32 b, Int32 c )
{
   a = b = 0;
   g( a, b );
   a = b = c;
}
""", ["chainasgn"])
    check("chainasgn: the reverse", has(b, "b = 0; a = 0; g( a, b );") and has(b, "b = 0; a = b;"))
    section_a2()


def section_a2():
    # splitvar / mergevar
    b, s = gen("""
void f( List *list )
{
   Weapon *w = list->first();
   use( w );
   w = list->getPeer();
   use2( w );
}
""", ["splitvar"])
    check("splitvar: the second value gets its own local", has(b, "Weapon *peer = list->getPeer(); use2( peer );"))
    b, s = gen("""
void f( List *list )
{
   Weapon *w = list->first();
   while( w )
   {
      use( w );
      w = w->next;
      use2( w );
   }
}
""", ["splitvar"])
    check("splitvar: a value carried around a loop is refused", not b and refused(s, "splitvar", "loop"))
    b, s = gen("""
void f( Int32 a )
{
   Int32 count = g( a );
   h( count );
   Int32 count2 = k( a );
   h( count2 );
   Int32 other = k( a );
   h( other );
}
""", ["mergevar"])
    check("mergevar: two lives of one name stem -> one local", has(b, "count = k( a ); h( count ); Int32 other"))
    check("mergevar: different names are refused", not has(b, "count = k( a ); h( count ); count") and refused(s, "mergevar", "different things"))

    # movetouse
    b, s = gen("""
struct L { Node *first; Int32 n; };
void f( L *list, Int32 *out )
{
   Node *obj = list->first;
   Int32 count = 0;
   *out = 3;
   obj->touch();
   g( count );
}
""", ["movetouse"])
    check("movetouse: a declaration down past an independent one", has(b, "Int32 count = 0; Node *obj = list->first; *out = 3;"))
    check("movetouse: a constant down to its use", has(b, "obj->touch(); Int32 count = 0; g( count );"))
    check("movetouse: a memory read not moved past a store", not has(b, "*out = 3; Node *obj = list->first;"))

    # callternary
    b, s = gen("""
void f( Bm *m_array, bool focus, Int32 hi, Int32 lo )
{
   m_array->getBitmap( focus ? hi : lo );
   g( h(), focus ? hi : lo );
   if( focus )
      m_array->draw( hi, 2 );
   else
      m_array->draw( lo, 2 );
}
""", ["callternary"])
    check("callternary: ?: argument -> if/else calls", has(b, "if( focus ) m_array->getBitmap( hi ); else m_array->getBitmap( lo );"))
    check("callternary: and back", has(b, "m_array->draw( focus ? hi : lo, 2 );"))
    check("callternary: another argument with a call is refused", not has(b, "if( focus ) g( h(), hi );") and refused(s, "callternary", "another argument"))

    # retvar
    b, s = gen("""
Int32 f( Obj *obj )
{
   if( !obj )
      return 0;
   return obj->count;
}
""", ["retvar"])
    check("retvar: returns -> a result variable", has(b, "Int32 result; if( !obj ) result = 0; else result = obj->count; return result;"))
    check("retvar: the initialised form", has(b, "Int32 result = 0; if( obj ) { result = obj->count; } return result;"))
    b, s = gen("""
Int32 f( Obj *obj )
{
   Int32 result = 0;
   if( obj )
      result = obj->count;
   return result;
}
""", ["retvar"])
    check("retvar: the reverse", has(b, "{ if( obj ) return obj->count; return 0; }"))
    b, s = gen("""
Int32 f( Obj *obj )
{
   Int32 result = 0;
   if( obj )
   {
      result = obj->count;
      g();
   }
   return result;
}
""", ["retvar"])
    check("retvar: a result set before other statements is refused", not b and refused(s, "retvar", "last statement"))

    # elsereturn
    b, s = gen("""
void f( Int32 a )
{
   if( a > 3 )
   {
      g();
      return;
   }
   h();
   k();
}
""", ["elsereturn"])
    check("elsereturn: the rest into an else", has(b, "return; } else { h(); k(); }"))
    b, s = gen("""
Int32 f( Int32 a )
{
   if( a > 3 )
   {
      g();
      return 1;
   }
   else
   {
      h();
   }
   return 0;
}
""", ["elsereturn"])
    check("elsereturn: the else dropped", has(b, "return 1; } h(); return 0; }"))
    b, s = gen("""
Int32 f( Int32 a )
{
   if( a > 3 ) {
      return 1;
   } else {
      h();
   }
   return 0;
}
""", ["elsereturn"])
    check("elsereturn: an else not on its own line is refused", not has(b, "} h(); return 0;") and refused(s, "elsereturn", "else does not stand"))
    # the end of a loop body: `if( c ) break; S;` <-> `if( !c ) S; else break;` (sendScoreboardColumns)
    b, s = gen("""
void f( Int32 n )
{
   Int32 start = 0;
   for( ;; )
   {
      Int32 taken = g( start );
      if( taken + start >= n )
         break;
      start += taken;
   }
   while( start )
   {
      if( start > 9 )
         break;
      h();
      start--;
   }
}
""", ["elsereturn"])
    check("elsereturn: `if( c ) break; S` ending a loop body -> `if( !c ) S; else break;`",
          has(b, "if( taken + start < n ) start += taken; else break; }"))
    check("elsereturn: ... with the other spelling of the negation too", has(b, "if( !( taken + start >= n ) ) start += taken; else break; }"))
    check("elsereturn: the break-else form only where S is the body's one last statement after the if",
          not has(b, "if( start <= 9 ) h();"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 start = 0;
   for( ;; )
   {
      Int32 taken = g( start );
      if( taken + start < n )
         start += taken;
      else
         break;
   }
}
""", ["elsereturn"])
    check("elsereturn: and back, `if( c ) S; else break;` -> `if( !c ) break; S`",
          has(b, "if( taken + start >= n ) break; start += taken; }"))

    # paramcopy
    b, s = gen("""
void f( Int32 count )
{
   Int32 n = count;
   while( n-- > 0 )
      g();
}
""", ["paramcopy"])
    check("paramcopy: the copy dropped", has(b, "{ while( count-- > 0 ) g(); }"))
    b, s = gen("""
void f( Int32 count )
{
   Int32 n = count;
   n++;
   g( count, n );
   h( count );
}
""", ["paramcopy"])
    check("paramcopy: a written copy of a parameter read later is refused", not has(b, "count++;") and refused(s, "paramcopy", "written"))
    b, s = gen("""
void f( Int32 count )
{
   g( count );
   h( count );
}
""", ["paramcopy"])
    check("paramcopy: the reverse", has(b, "Int32 c = count; g( c ); h( c );"))

    # derefhoist
    vec = """
template <class T> class Vector
{
public:
   int size() const;
   T &operator[]( int );
};
"""
    b, s = gen(vec + """
void f( Vector<Node *> *list, Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
      ( *list )[ i ]->update();
}
""", ["derefhoist"])
    check("derefhoist: ( *list ) -> a reference", has(b, "Vector<Node*> &items = *list; for( Int32 i = 0; i < n; i++ ) items[ i ]->update();"))
    b, s = gen(vec + """
void f( Vector<Node *> *list, Int32 n )
{
   g( ( *list )[ 0 ] );
   list = n;
   g( ( *list )[ 1 ] );
}
""", ["derefhoist"])
    check("derefhoist: the pointer written between is refused", not b and refused(s, "derefhoist", "store"))
    b, s = gen(vec + """
void f( Vector<Node *> *list, Int32 n )
{
   Vector<Node *> &items = *list;
   g( items[ 0 ] );
   g( items[ 1 ] );
}
""", ["derefhoist"])
    check("derefhoist: the reverse", has(b, "g( ( *list )[ 0 ] ); g( ( *list )[ 1 ] );"))

    # scopeblock
    b, s = gen("""
void f( L *list )
{
   Int32 i;
   if( list )
   {
      for( i = 0; i < 3; i++ )
         g( i );
   }
}
""", ["scopeblock"])
    check("scopeblock: into the block of its uses", has(b, "if( list ) { Int32 i; for( i = 0;"))
    b, s = gen("""
void f( L *list )
{
   Int32 i = 0;
   while( list )
   {
      i++;
   }
}
""", ["scopeblock"])
    check("scopeblock: not into a loop", not b and refused(s, "scopeblock", "loop"))
    b, s = gen("""
void f( L *list )
{
   if( list )
   {
      Int32 n = list->count;
      g( n );
   }
}
""", ["scopeblock"])
    check("scopeblock: hoisted one block up", has(b, "Int32 n; if( list ) { n = list->count; g( n ); }"))

    # constlocal
    b, s = gen("""
void f( Pt *p )
{
   p->x -= 20.0f;
   p->y -= 20.0f;
}
""", ["constlocal"])
    check("constlocal: a repeated float literal in a local", has(b, "float step = 20.0f; p->x -= step; p->y -= step;")
          and has(b, "const float step = 20.0f;"))
    b, s = gen("""
void f( Pt *p, float step )
{
   p->x -= 20.0f;
   p->y -= 20.0f;
}
""", ["constlocal"])
    check("constlocal: a clashing name is refused", not b and refused(s, "constlocal", "clash"))

    # reversecond
    b, s = gen("""
void f( Int32 a )
{
   if( a < 3 )
   {
      g();
   }
   else
   {
      h();
   }
   Int32 x = a ? 1 : 2;
   if( a == 1 )
      g();
   else if( a == 2 )
      h();
}
""", ["reversecond"])
    check("reversecond: if/else arms swapped", has(b, "if( a >= 3 ) { h(); } else { g(); }"))
    check("reversecond: ?: swapped", has(b, "Int32 x = !a ? 2 : 1;"))
    check("reversecond: an else-if chain is refused", refused(s, "reversecond", "else-if"))

    # caseblock
    b, s = gen("""
void f( Int32 a )
{
   switch( a )
   {
      case 1:
      {
         Int32 n = g();
         h( n );
      }
      break;
      case 2:
      {
         Int32 m = g();
         h( m );
         break;
      }
      case 3:
      {
         return;
      }
      break;
   }
}
""", ["caseblock"])
    check("caseblock: the break into the block", has(b, "h( n ); break; } case 2:"))
    check("caseblock: the break out of the block", has(b, "h( m ); } break; case 3:"))
    check("caseblock: a block ending in a jump is refused", refused(s, "caseblock", "jump"))

    # tailjoin
    b, s = gen("""
void f( Int32 c, Int32 *a, Q *q )
{
   if( c )
   {
      *a = g();
      q->dirty = true;
   }
   else
   {
      *a = h();
      q->dirty = true;
   }
}
""", ["tailjoin"])
    check("tailjoin: the shared tail after the if/else", has(b, "if( c ) { *a = g(); } else { *a = h(); } q->dirty = true;"))
    b, s = gen("""
Int32 f( Int32 c, Int32 *a )
{
   if( c )
   {
      *a = g();
      return 0;
   }
   else
   {
      *a = h();
      return 0;
   }
}
""", ["tailjoin"])
    check("tailjoin: a shared return is refused", not b and refused(s, "tailjoin", "jumps"))
    b, s = gen("""
void f( Int32 c, Int32 *a, Q *q )
{
   if( c )
      *a = g();
   else
      *a = h();
   q->dirty = true;
}
""", ["tailjoin"])
    check("tailjoin: the reverse", has(b, "if( c ) { *a = g(); q->dirty = true; } else { *a = h(); q->dirty = true; }"))

    # inlineapply
    b, s = gen("""
class Point3F
{
public:
   float x, y, z;
   float lenSquared() const { return x * x + y * y + z * z; }
};
inline float m_dot( const Point3F &a, const Point3F &b ) { return a.x * b.x + a.y * b.y + a.z * b.z; }
void f( Point3F &d, Point3F &e, Point3F *p )
{
   float l = d.x * d.x + d.y * d.y + d.z * d.z;
   float m = d.x * e.x + d.y * e.y + d.z * e.z;
   float q = p->x * p->x + p->y * p->y + p->z * p->z;
   float r = g( 1 ).x * g( 1 ).x + g( 1 ).y * g( 1 ).y + g( 1 ).z * g( 1 ).z;
}
""", ["inlineapply"])
    check("inlineapply: a member inline", has(b, "float l = d.lenSquared();") and has(b, "float q = p->lenSquared();"))
    check("inlineapply: a free inline", has(b, "float m = m_dot( d, e );"))
    check("inlineapply: an argument with a call is refused", not has(b, "g( 1 ).lenSquared()") and refused(s, "inlineapply", "side effect"))

    # addrinline (GuiActionList::rebindInputEvent)
    bind = """
struct B { Ev event; Act action; Int32 flags; };
"""
    b, s = gen(bind + """
void f( B *binding, Map *map )
{
   Ev *event = &binding->event;
   map->mapEvent( event, &binding->action, binding->flags );
   map->mapEvent( event, &binding->action, binding->flags );
   B *match = map->findMatch( event );
}
""", ["addrinline"])
    check("addrinline: &binding->event at every use", has(b, "{ map->mapEvent( &binding->event, &binding->action, binding->flags ); "
                                                          "map->mapEvent( &binding->event,", "findMatch( &binding->event );"))
    check("addrinline: the reverse, a repeated &a->b named", has(b, "Act *action = &binding->action;", "mapEvent( event, action, binding->flags );"))
    b, s = gen(bind + """
void f( B *binding, Map *map )
{
   Ev *event = &binding->event;
   map->mapEvent( event, 0, 0 );
   binding = binding->next;
   map->mapEvent( event, 0, 0 );
}
""", ["addrinline"])
    check("addrinline: the object's pointer reassigned between is refused", not b and refused(s, "addrinline", "store"))

    # loophoist (OptionsDelegate::loadPacketRateSetting)
    b, s = gen("""
void f( Opt *o, Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
   {
      const char *a = o->srv( i );
      const char *b = o->port( i );
      g( a, b );
   }
}
""", ["loophoist"])
    check("loophoist: declared before the loop, assigned inside", has(b, "const char *a, *b; for( Int32 i = 0; i < n; i++ ) { a = o->srv( i ); b = o->port( i );"))
    check("loophoist: one at a time too", has(b, "const char *b; for( Int32 i = 0; i < n; i++ ) { const char *a = o->srv( i ); b = o->port( i );"))
    b, s = gen("""
void f( Opt *o, Int32 n )
{
   const char *a, *b;
   for( Int32 i = 0; i < n; i++ )
   {
      a = o->srv( i );
      b = o->port( i );
      g( a, b );
   }
}
""", ["loophoist"])
    check("loophoist: the reverse", has(b, "{ const char *a = o->srv( i ); const char *b = o->port( i ); g( a, b ); }"))
    b, s = gen("""
void f( Opt *o, Int32 n )
{
   const char *a;
   for( Int32 i = 0; i < n; i++ )
   {
      g( a );
      a = o->srv( i );
   }
}
""", ["loophoist"])
    check("loophoist: a value carried to the next iteration is refused", not b and refused(s, "loophoist", "first assigned"))

    # cache: all uses at once, more than three (Vehicle::maybePostRandomChatMessage)
    b, s = gen("""
void Vehicle::chat( Int32 k )
{
   CampaignState *pilot = pilotRecord;
   if( pilot && pilot->recordId != 0 && pilot->recordId < 16 && pilot->quick[ k ] )
      g();
}
""", ["cache"])
    section_tail()
    check("cache: a pointer local with four uses read in place at all of them",
          has(b, "if( pilotRecord && pilotRecord->recordId != 0 && pilotRecord->recordId < 16 && pilotRecord->quick[ k ] )"))


def bugs():
    """Sites the sweep found generating code that does not compile."""
    b, s = gen("""
void f( Sock *s )
{
   Int32 blocked = 0;
   Int32 n = 3;
   s->ioctl( &blocked );
   g( n );
}
""", ["inttype"])
    check("inttype: an address-taken local is refused (long * is not int *)",
          not has(b, "int blocked") and has(b, "int n = 3;") and refused(s, "inttype", "address is taken"))
    b, s = gen("""
class BitSet32 { public: unsigned bits; void set( unsigned ); };
class Turret { public: BitSet32 stateFlags; Node *node; void init(); };
void Turret::init()
{
   stateFlags = 0;
   stateFlags.set( 4 );
   Node *n = node;
   n->touch();
}
""", ["cacheunsafe"])
    check("cacheunsafe: a copy into a class object is not propagated into a member call",
          not has(b, "0.set( 4 )") and not has(b, "( 0 ).set") and refused(s, "cacheunsafe", "class object"))


def section_tail():
    bugs()
    b, s = gen("""
void f( Int32 x, Node *p )
{
   const bool stale = x > 3;
   g( stale );
   p--;
   if( p->v )
      g( 1 );
}
""", ["boolset", "preinc"])
    check("boolset: a const flag loses its const when assigned twice", has(b, "bool stale = false; if( x > 3 ) stale = true;")
          and not has(b, "const bool stale = false;"))
    check("preinc: --p->v is refused (it decrements the member)", not has(b, "--p->v") and refused(s, "preinc", "dereferenced"))
    b, s = gen("""
void f( Int32 n, Int32 *marks, Int32 *other )
{
   Int32 *mark = marks;
   for( Int32 j = 0; j < n; j++ )
   {
      g( j );
      *mark++ = j;
   }
   Int32 *o = other;
   for( Int32 k = 0; k < n; k++ )
   {
      if( k )
         continue;
      *o++ = k;
   }
}
""", ["indexwalk"])
    check("indexwalk: *p++ in the body -> a[ i ]", has(b, "for( Int32 j = 0; j < n; j++ ) { g( j ); marks[ j ] = j; }"))
    check("indexwalk: *p++ after a continue is refused", not has(b, "other[ k ] = k;") and refused(s, "indexwalk", "every iteration"))
    """Rows 36 to 57 of the ranked table."""
    b, s = gen("""
void f( Int32 n, UInt32 u, float x )
{
   if( n < 4 )
      g();
   if( n >= 1 )
      g();
   if( u < 0x10 )
      g();
   if( u > 0 )
      g();
   if( x < 4 )
      g();
}
""", ["inequality"])
    check("inequality: n < 4 -> n <= 3", has(b, "if( n <= 3 )"))
    check("inequality: n >= 1 -> n > 0", has(b, "if( n > 0 )"))
    check("inequality: hex kept", has(b, "if( u <= 0xf )"))
    check("inequality: a float operand is refused", not has(b, "if( x <= 3 )") and refused(s, "inequality", "integer"))
    check("inequality: unsigned u > 0 -> u >= 1, never u <= -1", has(b, "if( u >= 1 )"))

    b, s = gen(NODE + """
void f( Node *list, Int32 k )
{
   Int32 n = list->v;
   Int32 a = n + 1;
   Int32 b = n * 2;
   g( a, b );
   Int32 m = list->w;
   x();
   h( m );
   h( m );
}
""", ["expandpartial"])
    check("expandpartial: one use replaced, the local kept", has(b, "Int32 n = list->v; Int32 a = list->v + 1; Int32 b = n * 2;") and
          has(b, "Int32 a = n + 1; Int32 b = list->v * 2;"))
    check("expandpartial: not past a call", not has(b, "h( list->w );") and refused(s, "expandpartial", "call"))

    b, s = gen("""
Int32 f( Int32 a )
{
   switch( a )
   {
      case 1:
         return load( a );
      case 2:
         return 4;
         break;
   }
   return 0;
}
""", ["returnbreak"])
    check("returnbreak: a dead break added", has(b, "return load( a ); break; case 2:"))
    check("returnbreak: and dropped", has(b, "return 4; } return 0;"))

    b, s = gen("""
void f( L *list, Int32 x )
{
   bool found = false;
   if( list->contains( x ) )
      found = true;
   g( found );
   bool more = x > 3;
   g( more );
   bool loop = false;
   if( loop || x )
      loop = true;
}
""", ["boolset"])
    check("boolset: false then true -> one initialiser", has(b, "bool found = list->contains( x ); g( found );"))
    check("boolset: the reverse", has(b, "bool more = false; if( x > 3 ) more = true;"))
    check("boolset: a flag read in its condition is refused", refused(s, "boolset", "own condition"))

    b, s = gen("""
void f( Row *rows, Int32 k, Point3F &pt )
{
   Row *q = &rows[ k ];
   rows = &rows[ k ];
   g( q, pt );
   Row *r = rows + 2;
}
""", ["addrindex"])
    check("addrindex: &p[ i ] -> p + i", has(b, "Row *q = rows + k;"))
    check("addrindex: p = &p[ i ] -> p += i", has(b, "rows += k;"))
    check("addrindex: p + i -> &p[ i ]", has(b, "Row *r = &rows[ 2 ];"))

    b, s = gen("""
void f( Int32 n, Int32 x )
{
   x++;
   if( x > n )
      g();
   if( --n )
      g();
   n--;
   if( g( n ) )
      h();
}
""", ["preinc"])
    check("preinc: x++; if( x > n ) -> if( ++x > n )", has(b, "{ if( ++x > n )"))
    check("preinc: the reverse", has(b, "n--; if( n ) g();"))
    check("preinc: a condition not starting with it is refused", refused(s, "preinc", "does not start"))

    b, s = gen("""
void f( Int32 x, Node *n )
{
   x++;
   n->v += 1;
   g( x++ );
}
""", ["incdec"])
    check("incdec: x++ -> ++x and x += 1", has(b, "++x; n->v") and has(b, "x += 1; n->v"))
    check("incdec: n->v += 1 -> n->v++", has(b, "n->v++;"))
    check("incdec: not inside an expression", not has(b, "g( ++x );"))

    b, s = gen("""
void f( float x, float *v )
{
   x = -x;
   v[ 0 ] *= -1;
   x = -v[ 1 ];
}
""", ["negate"])
    check("negate: x = -x -> x *= -1", has(b, "x *= -1;"))
    check("negate: the reverse", has(b, "v[ 0 ] = -v[ 0 ];"))
    check("negate: another value is left alone", not has(b, "x *= -1; v[ 0 ] *= -1; x *= -1;"))

    b, s = gen("""
void f( Int32 n, Int32 a, Int32 b )
{
   if( n != a && n != b )
      g();
   bool z = !( a && b );
}
""", ["demorgan"])
    check("demorgan: a && b -> !( .. || .. )", has(b, "if( !( n == a || n == b ) )"))
    check("demorgan: !( a && b ) -> !a || !b", has(b, "bool z = !a || !b;"))

    b, s = gen(NODE + """
void f( Node *p, Int32 n, bool flag )
{
   if( p )
      g();
   if( !n )
      g();
   if( n != 0 && flag )
      g();
}
""", ["condzero"])
    check("condzero: if( p ) -> if( p != 0 )", has(b, "if( p != 0 )"))
    check("condzero: if( !n ) -> if( n == 0 )", has(b, "if( n == 0 )"))
    check("condzero: n != 0 -> n", has(b, "if( n && flag )"))
    check("condzero: a bool is never compared", not has(b, "flag != 0"))

    b, s = gen(NODE + """
void f( Node *p )
{
   ( *p ).v = 1;
   p[ 0 ].w = 2;
   g( p->v );
}
""", ["structref"])
    check("structref: ( *p ). -> p->", has(b, "p->v = 1; p[ 0 ].w = 2;"))
    check("structref: p[ 0 ]. -> p->", has(b, "( *p ).v = 1; p->w = 2;"))
    check("structref: p-> -> ( *p ).", has(b, "g( ( *p ).v );"))

    b, s = gen(NODE + """
void f( Node *p, float k )
{
   g( p->f * k );
}
""", ["parens", "emptyblock", "addrderef"])
    check("parens: a member operand in parentheses", has(b, "g( ( p->f ) * k );"))
    check("emptyblock: a statement in braces, labelled a locator", has(b, "{ { g( p->f * k ); } }") and
          "emptyblock" in shapes.LOCATORS and "emptyblock" not in shapes.DEFAULT)
    check("addrderef: *&p at a first read", has(b, "g( ( *&p )->f * k );"))


def section_fixes():
    """Rewrites that did not compile in the sweep of 2026-12-01, now refused or written correctly."""
    # ifchain [flip] read `static_cast<T *>` as two comparisons (`static_cast >= T *>`)
    b, s = gen(NODE + """
void f( Node **list, Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( ( list[ i ]->v & 4 ) && !static_cast<Node *>( list[ i ] )->next )
         continue;
      g( i );
   }
}
""", ["ifchain"])
    check("fix: no flipped comparison inside a template argument list", b and not any(">=" in x and "static_cast" in x and
                                                                                    "static_cast<" not in x for x in b))
    check("fix: the cast kept whole in a gate", has(b, "static_cast<Node *>( list[ i ] )->next"))
    # commute read `(Int32) &p` as a binary `&`
    b, s = gen(NODE + """
void f( Node *p, Int32 k )
{
   g( k, (Int32) &p, 0 );
   g( k & 3, ( UInt32 ) *p, 1 );
}
""", ["commute"])
    check("fix: commute leaves a cast's operand alone", not has(b, "p & (Int32)") and not has(b, "p * ( UInt32 )"))
    check("fix: commute still swaps a real binary &", has(b, "g( 3 & k,"))
    # splitasgn on a const local: the split form assigns it twice, so its const goes
    b, s = gen("""
void f( float r )
{
   const float span = 2.0f * r;
   g( span );
}
""", ["splitasgn"])
    check("fix: splitasgn drops the local's own const", has(b, "float span = 2.0f; span *= r;") and
          not has(b, "const float span = 2.0f; span"))
    # cacheunsafe substituted a Resource<> object where a pointer was (an ambiguous conversion)
    b, s = gen("""
template <class T> class Resource { public: operator T *() const; operator bool() const; };
class Font { public: Int32 h; };
class Button { public: Resource<Font> hFont; void draw(); };
void Button::draw()
{
   Resource<Font> *fr = &hFont;
   Font *font = *fr;
   if( font )
      g( font->h );
}
""", ["cacheunsafe"])
    check("fix: cacheunsafe does not substitute a converting initialiser back", not has(b, "if( *fr )") and
          refused(s, "cacheunsafe", "has another type"))
    # cacheunsafe declared a local before the block that declares its operand
    b, s = gen(NODE + """
const char *f( Int32 id, Node **set )
{
   switch( id )
   {
      case 1:
      {
         Node *planet = set[ 0 ];
         Int32 k = h();
         return planet->next[ k ].v == 0 ? "False" : "True";
      }
   }
   return 0;
}
""", ["cacheunsafe"])
    check("fix: no declaration among a switch's case labels", not has(b, "case 1: Node *node"))
    check("fix: cacheunsafe places a local after its operand's declaration",
          has(b, "Node &node = planet->next[ k ];") and not any(x.find("= planet->next[ k ]") >= 0 and x.find("= planet->next[ k ]") < x.find("Node *planet") for x in b))
    # a nested type is named through its class; a two-dimensional array's row is not walked; a record
    # without set() gets no set(); a for-init with a comma keeps its variables
    b, s = gen("""
namespace Hud { class Layout { public: struct Element { Int32 a; Int32 b; }; Element elements[ 8 ]; }; }
class Grid { public: struct Cell { Int32 used; Int32 object; }; Cell cells[ 256 ][ 4 ]; Grid(); void f( Hud::Layout *layout, Int32 g ); };
void Grid::f( Hud::Layout *layout, Int32 g )
{
   h( layout->elements[ g ].a, layout->elements[ g ].b );
   for( Int32 row = 0; row < 256; row++ )
   {
      cells[ row ][ 1 ].used = 0;
      cells[ row ][ 1 ].object = 0;
   }
   Int32 i;
   Int32 *to;
   for( i = 0, to = 0; i < 4; i++, to++ )
      h( i, 0 );
   for( i = 0, to = 0; i < 4; i++, to++ )
      h( i, 1 );
}
""", ["cacheunsafe", "cache", "indexwalk", "structcopy", "loopvar"])
    check("fix: a nested type declared through its namespace and class", has(b, "Hud::Layout::Element &element = layout->elements[ g ];"))
    check("fix: no walking pointer over a two-dimensional array's rows", not has(b, "Cell[] *") and
          refused(s, "indexwalk", "one-dimensional"))
    check("fix: no set() on a record without one", not has(b, ".set( 0, 0 )") and refused(s, "structcopy", "no set()"))
    check("fix: no declaration in a for-init with a comma", not has(b, "for( Int32 i = 0, to") and
          refused(s, "loopvar", "comma"))


def section_new_kinds():
    """switchchain, forwhile, namedstring."""
    b, s = gen("""
void f( Int32 n )
{
   switch( n )
   {
      case 2:
      case 101:
         a();
         break;
      default:
         b();
   }
}
""", ["switchchain"])
    check("switchchain: a switch as one if/else", has(b, "if( n == 2 || n == 101 ) { a(); } else { b(); }"))
    b, s = gen("""
void f( Int32 n )
{
   if( n == 2 || n == 101 )
      a();
   else
      b();
}
""", ["switchchain"])
    check("switchchain: an if/else as a switch", has(b, "switch( n ) { case 2: case 101: a(); break; default: b(); break; }"))
    b, s = gen("""
void f( Int32 n )
{
   switch( n )
   {
      case 1:
         a();
      case 2:
         b();
         break;
   }
   switch( g() )
   {
      case 1:
         a();
         break;
      case 2:
         b();
         break;
   }
}
""", ["switchchain"])
    check("switchchain: fallthrough refused", refused(s, "switchchain", "falls through"))
    check("switchchain: a switched call refused", refused(s, "switchchain", "side effect"))
    b, s = gen("""
void f( Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( i == 3 || i == 4 )
         break;
      g( i );
   }
   switch( n )
   {
      case 1:
         a();
         break;
      case 7:
         break;
   }
}
""", ["switchchain"])
    check("switchchain: a loop's break in a branch refused", refused(s, "switchchain", "binds to a loop"))
    check("switchchain: an empty case arm removed", has(b, "case 1: a(); break; } }") and not has(b, "case 7:", "case 1: a(); break; } }"))
    check("switchchain: default: break; added", has(b, "case 7: break; default: break; }"))

    b, s = gen(NODE + """
void f( Node *p )
{
   for( p = p->next; p; p = p->next )
      g( p );
}
""", ["forwhile"])
    check("forwhile: for( x = e; x; x = e ) as while( ( x = e ) != 0 )", has(b, "while( ( p = p->next ) != 0 ) { g( p ); }"))
    b, s = gen(NODE + """
void f( Node *p )
{
   while( ( p = p->next ) != 0 )
      g( p );
}
""", ["forwhile"])
    check("forwhile: and back", has(b, "for( p = p->next; p; p = p->next ) { g( p ); }"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 i;
   for( i = 0; i < n; i++ )
      g( i );
   for( Int32 j = 0; j < n; j++ )
   {
      if( j == 2 )
         continue;
      g( j );
   }
}
""", ["forwhile"])
    check("forwhile: for as init; while { body step }", has(b, "i = 0; while( i < n ) { g( i ); i++; }"))
    check("forwhile: a continue refused", refused(s, "forwhile", "continue"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 i = 0;
   while( i < n )
   {
      g( i );
      i++;
   }
}
""", ["forwhile"])
    check("forwhile: init; while { body step } as a for", has(b, "for( Int32 i = 0; i < n; i++ ) { g( i ); }"))

    b, s = gen("""
void f( Int32 n )
{
   g( "MissionEditor", n );
   printf( "%d items", n );
   char path[] = "a/b";
   h( path );
}
""", ["namedstring"])
    check("namedstring: a literal as char name[]", has(b, 'char missionEditor[] = "MissionEditor"; g( missionEditor, n );'))
    check("namedstring: a const char * where the callee takes one", has(b, 'const char *format = "%d items"; printf( format, n );'))
    check("namedstring: a local read once as its literal", has(b, 'h( "a/b" );') and not has(b, 'char path[] = "a/b"; h( "a/b" )'))
    b, s = gen("""
void f( Int32 n )
{
   char path[] = "a/b";
   h( path, sizeof( path ) );
   const char *name = "x";
   name = "y";
   h( name );
}
""", ["namedstring"])
    check("namedstring: a measured or written local kept", not has(b, 'h( "a/b"') and not has(b, 'h( "x" )'))


def section_round_kinds():
    """boollocal, shadowdecl, guardpullunsafe (the forms of colCollisionImpulse, buildDamageRegionNodeTables and
    SimPlanet::load)."""
    b, s = gen("""
void f( Vehicle *o, Int32 n )
{
   const int hostile = teamsHostile( n, o->mask );
   int seen = 0;
   if( n > 3 && hostile )
      g( 1 );
   if( !hostile )
      g( 2 );
   seen = n > 4;
   h( seen ? 1 : 2 );
   while( seen )
      seen = false;
}
""", ["boollocal"])
    check("boollocal: a const int read only as a truth value -> const bool", has(b, "const bool hostile = teamsHostile( n, o->mask );"))
    check("boollocal: assigned tests only -> bool", has(b, "bool seen = false;"))
    b, s = gen("""
Int32 f( Int32 n )
{
   bool ok = n > 3;
   int count = g();
   bool far = h();
   if( ok )
      g( count + 1 );
   if( count )
      return 1;
   return far;
}
""", ["boollocal"])
    check("boollocal: the reverse, bool -> int, where the initialiser is a test", has(b, "int ok = n > 3;"))
    check("boollocal: arithmetic on it refused", not has(b, "bool count") and
          refused(s, "boollocal", "not a truth value"))
    check("boollocal: the reverse refused where the initialiser is not a test", not has(b, "int far") and
          refused(s, "boollocal", "not a test"))

    b, s = gen("""
void f( Vector *v, Int32 n )
{
   for( ;; )
   {
      Int32 id = find( n );
      if( id < 0 )
         break;
   }
   for( Int32 index = 0; index < n; index++ )
   {
      Vector *ids = v[ index ];
      Int32 id = ( *ids )[ 0 ];
      node = getNode( id );
      for( Int32 i = 1; i < ids->size(); i++ )
      {
         id = ( *ids )[ i ];
         node = node->next = getNode( id );
      }
   }
}
""", ["shadowdecl"])
    check("shadowdecl: an inner loop's assignment as a fresh declaration, the outer kept (the name declared in a sibling scope too)",
          has(b, "Int32 id = ( *ids )[ 0 ]; node = getNode( id ); for( Int32 i = 1; i < ids->size(); i++ ) "
                 "{ Int32 id = ( *ids )[ i ];"))
    b, s = gen("""
void f( Vector *v, Int32 n )
{
   Int32 id;
   Int32 last;
   for( Int32 i = 0; i < n; i++ )
   {
      if( v[ i ] )
      {
         id = v[ i ]->id;
         g( id );
      }
      last = v[ i ]->id;
      g( last );
      last = 4;
   }
   h( last );
}
""", ["shadowdecl"])
    check("shadowdecl: in an if inside the loop, the unused outer declaration removed",
          has(b, "{ if( v[ i ] ) { Int32 id = v[ i ]->id; g( id ); }") and not has(b, "Int32 id; Int32 last;"))
    check("shadowdecl: a value read after the loop refused", not has(b, "Int32 last = v[ i ]->id;") and
          refused(s, "shadowdecl", "after the loop"))
    b, s = gen("""
void f( Vector *v, Int32 n )
{
   Int32 sum = 0;
   for( Int32 i = 0; i < n; i++ )
   {
      g( sum );
      sum = v[ i ]->id;
   }
}
""", ["shadowdecl"])
    check("shadowdecl: a value carried to the next iteration refused", not b and
          refused(s, "shadowdecl", "before the assignment"))

    b, s = gen("""
void f( Point3F &d, float maxZ )
{
   if( -d.z < maxZ )
      d.z = -maxZ;
   const float xyLen = m_sqrt( d.x * d.x + d.y * d.y );
   const float xyScale = m_sqrt( 1.0f - d.z * d.z );
   d.x *= xyScale / xyLen;
   d.y *= xyScale / xyLen;
   shadows = !never;
}
""", ["guardpullunsafe"])
    check("guardpullunsafe: the recomputation pulled into the clamp's arm",
          has(b, "if( -d.z < maxZ ) { d.z = -maxZ; const float xyLen = m_sqrt( d.x * d.x + d.y * d.y ); "
                 "const float xyScale = m_sqrt( 1.0f - d.z * d.z ); d.x *= xyScale / xyLen; d.y *= xyScale / xyLen; } "
                 "shadows = !never;"))
    check("guardpullunsafe: a declaration is not pulled without the statements that use it",
          has(b, "if( -d.z < maxZ ) { d.z = -maxZ; const float xyLen = m_sqrt( d.x * d.x + d.y * d.y ); } const float xyScale")
          is False and refused(s, "guardpullunsafe", "used after"))
    check("guardpullunsafe: not in the default set, in the sweep's",
          "guardpullunsafe" in shapes.UNSAFE and "guardpullunsafe" not in shapes.DEFAULT and "guardpullunsafe" in shapes.SWEEP
          and "boollocal" in shapes.DEFAULT and "shadowdecl" in shapes.DEFAULT)
    b, s = gen("""
void f( Point3F &d, float maxZ )
{
   if( d.z < maxZ )
   {
      d.z = maxZ;
   }
   d.x = d.z * 2.0f;
   g( 3 );
}
""", ["guardpullunsafe"])
    check("guardpullunsafe: into a braced arm, a statement not using it left out",
          has(b, "if( d.z < maxZ ) { d.z = maxZ; d.x = d.z * 2.0f; } g( 3 );") and not has(b, "g( 3 ); } }") and
          refused(s, "guardpullunsafe", "does not use"))
    b, s = gen("""
void f( Point3F &d, float maxZ )
{
   if( d.z < maxZ )
      d.z = maxZ;
   g( 3 );
   d.x = d.z;
}
""", ["guardpullunsafe"])
    check("guardpullunsafe: refused where the next statement does not use the assigned value", not b and
          refused(s, "guardpullunsafe", "does not use"))


def section_evening_kinds():
    """callargs, condternary, namedtemp, retlocal (the forms of HudMtrSelectPopUp::onRender,
    ChatScheduler::scheduleChatEvent, GuiPilotSummaryCtrl::load and ssChooseUnoccupiedDropPoint)."""
    b, s = gen("""
void f( GFXSurface *surface, Point2I offset )
{
   Point2I titlePosition( 1, 2 );
   GFXFont *font = m_resourceSets[ m_index ].font;
   const char *title = SimTagDictionary::getString( manager, 7 );
   surface->drawText_p( font, &titlePosition, title );
   g( 1 );
}
""", ["callargs"])
    check("callargs: two once-used locals inlined into the one call together",
          has(b, "Point2I titlePosition( 1, 2 ); surface->drawText_p( m_resourceSets[ m_index ].font, &titlePosition, "
                 "SimTagDictionary::getString( manager, 7 ) ); g( 1 );"))
    check("callargs: only the pair (onceuse does one at a time)", len(b) == 1)
    b, s = gen("""
void f( Int32 n )
{
   const char *a = getA( n );
   const char *b = getB( n );
   g( a, b );
   Int32 x = n + 1;
   Int32 y = n * 2;
   h( x, y, k( 3 ) );
}
""", ["callargs"])
    check("callargs: two initialisers with calls refused", not has(b, "g( getA( n ), getB( n ) );") and
          refused(s, "callargs", "two initialisers"))
    check("callargs: pure initialisers beside a call among the arguments", has(b, "h( n + 1, n * 2, k( 3 ) );"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 a = n + 1;
   Int32 b = n + 2;
   g( a, n++, b );
}
""", ["callargs"])
    check("callargs: refused where the call statement writes what an initialiser reads", not b and
          refused(s, "callargs", "writes what an initialiser reads"))

    b, s = gen("""
bool f( Event *event, Event *oldest )
{
   bool same;
   if( event->ref )
      same = event->ref == oldest->ref;
   else
      same = stricmp( event->name, oldest->name ) == 0;
   if( same && stricmp( event->text, oldest->text ) == 0 )
      return true;
   return false;
}
""", ["condternary"])
    check("condternary: the if/else flag as a ?: in the next if's condition",
          has(b, "bool f( Event *event, Event *oldest ) { if( ( event->ref ? event->ref == oldest->ref : "
                 "stricmp( event->name, oldest->name ) == 0 ) && stricmp( event->text, oldest->text ) == 0 ) return true;"))
    b, s = gen("""
bool f( Event *event, Int32 n )
{
   bool same = event->ref ? event->ref == n : event->id == n;
   if( n > 2 && same )
      return true;
   bool seen = event->ref ? event->ref == n : event->id == n;
   if( g( n ) && seen )
      return true;
   int hit = n > 4 ? 1 : 0;
   if( !hit )
      return false;
   return true;
}
""", ["condternary"])
    check("condternary: a ?: initialiser of pure values, after a pure test",
          has(b, "if( n > 2 && ( event->ref ? event->ref == n : event->id == n ) )"))
    check("condternary: pure values that a call before the use could change refused",
          not has(b, "if( g( n ) && (") and refused(s, "condternary", "a call between"))
    check("condternary: an int whose values are tests", has(b, "if( !( n > 4 ? 1 : 0 ) )"))
    b, s = gen("""
bool f( Event *event, Int32 n )
{
   bool same = event->ref ? lookup( n ) : event->id == n;
   if( g( n ) && same )
      return true;
   bool twice = n > 3 ? n < 9 : n == 0;
   if( twice )
      g( twice );
   return false;
}
""", ["condternary"])
    check("condternary: a call in the value refused where the condition evaluates a call first", not has(b, "g( n ) && (") and
          refused(s, "condternary", "before the flag"))
    check("condternary: a flag used twice refused", refused(s, "condternary", "more than once"))

    cls = """
class Control
{
public:
   Point2I position;
   Point2I extent;
   virtual void resize( const Point2I &newPosition, const Point2I &newExtent );
};
class TextWrap : public Control
{
public:
   Int32 getMinYExtent();
};
"""
    b, s = gen(cls + """
void f( TextWrap *wrap, Int32 y, Point2I newExtent )
{
   wrap->resize( Point2I( wrap->position.x, y ), newExtent );
   g( 1 );
}
""", ["namedtemp"])
    check("namedtemp: the temporary named after the callee's parameter, declared before the statement",
          has(b, "Point2I newPosition( wrap->position.x, y ); wrap->resize( newPosition, newExtent ); g( 1 );"))
    b, s = gen(cls + """
void f( TextWrap *wrap, Int32 y, Point2I newExtent )
{
   Point2I position( wrap->position.x, y );
   wrap->resize( position, newExtent );
   wrap->resize( Point2I( 0, y ), getExtent( wrap ) );
   h( Point2F( 1.0f, 2.0f ), 3 );
}
""", ["namedtemp"])
    check("namedtemp: the reverse, a local constructed and used once as an argument -> the temporary",
          has(b, "wrap->resize( Point2I( wrap->position.x, y ), newExtent );"))
    check("namedtemp: another call in the statement refused", not has(b, "Point2I newPosition( 0, y );") and
          refused(s, "namedtemp", "another call"))
    check("namedtemp: with no prototype in view, the type's name", has(b, "Point2F point2f( 1.0f, 2.0f ); h( point2f, 3 );"))
    check("namedtemp: no variant for an &name use (addrtemp's)", not any("&Point2I(" in x for x in b))

    surf = """
class GFXSurface
{
public:
   void drawText_p( GFXFont *font, const Point2I *ptr, const char *text );
};
"""
    b, s = gen(surf + """
void f( GFXSurface *surface, GFXFont *font, Pilot *pilot, Int32 x, Int32 y )
{
   if( pilot->name ) {
      Point2I textPosition( x + font->getWidth(), y );
      surface->drawText_p( font, &textPosition, pilot->name );
   }
   Point2I second = Point2I( x, y + 1 );
   surface->drawText_p( font, &second, pilot->name );
   g( 1 );
}
""", ["addrtemp"])
    check("addrtemp: a local used once as &name in the next call -> &T( args ) there (onRender's pilot name)",
          has(b, "if( pilot->name ) { surface->drawText_p( font, &Point2I( x + font->getWidth(), y ), pilot->name ); }"))
    check("addrtemp: `T name = T( args );` too",
          has(b, "surface->drawText_p( font, &Point2I( x, y + 1 ), pilot->name ); g( 1 );"))
    check("addrtemp: two variants, nothing else", len(b) == 2)
    b, s = gen(surf + """
void f( GFXSurface *surface, GFXFont *font, Int32 x, Int32 y, Point2I *last, const char *ptr )
{
   surface->drawText_p( font, &Point2I( x, y ), "a" );
   g( ptr );
   draw( &Box2I( 0, 0, x, y ) );
   Point2I at( x, y );
   surface->drawText_p( font, &at, "b" );
   *last = at;
   Point2I two( x, y );
   g( 2 );
   surface->drawText_p( font, &two, "c" );
   Point2I three( x, y );
   surface->drawText_p( font, &three, next() );
   Point2I four( x, y );
   surface->drawText_p( font, ( &four ), "d" );
   surface->drawText_p( font, &Point2I( x, y ), name() );
   Point2I five( x, y );
   surface->drawText_p( font, &five + 1, "e" );
}
""", ["addrtemp"])
    check("addrtemp: the reverse, named after the callee's parameter, not shadowing a later name (ptr)",
          has(b, "Point2I ptr2( x, y ); surface->drawText_p( font, &ptr2, \"a\" );"))
    check("addrtemp: the reverse with no prototype in view, the type's name",
          has(b, "Box2I box2i( 0, 0, x, y ); draw( &box2i );"))
    check("addrtemp: a local mentioned again later refused", not has(b, "&Point2I( x, y ), \"b\""))
    check("addrtemp: a local whose use is not in the next statement left alone", not has(b, "&Point2I( x, y ), \"c\""))
    check("addrtemp: a call in the statement besides the one refused (the arguments' order)",
          not has(b, "&Point2I( x, y ), next()") and refused(s, "addrtemp", "a call in the statement"))
    check("addrtemp: the reverse beside another call refused", not has(b, "( font, &point2i, name() )") and
          refused(s, "addrtemp", "another call in the statement"))
    check("addrtemp: &name not a whole argument refused", not has(b, "&Point2I( x, y ) + 1") and
          refused(s, "addrtemp", "not a whole call argument"))
    check("addrtemp: the reverse only, no more", len(b) == 2)

    # retlocal edits the inline above the function: checked by hand (gen reparses the function at its old lines)
    src = """
static inline Point2F ssGroundPoint( const Point3F &p )
{
   return Point2F( p.x, p.y );
}

static inline Point2F ssOther( const Point3F &p ) { Point2F r( p.y, p.x ); return r; }

class Wrap { public: Wrap( Int32 ); ~Wrap(); };
static inline Wrap ssWrap( Int32 n ) { return Wrap( n ); }

bool f( Point3F &q )
{
   Wrap w = ssWrap( 2 );
   return g( ssGroundPoint( q ), ssOther( q ) );
}
"""
    text = src.strip("\n") + "\n"
    it = [i for i in units.items(text) if i.kind == "func"][-1]
    vs, skip, dup = shapes.generate(text, it.core[0], it.core[1], ["retlocal"])
    bodies = [shapes.apply_edits(text, v[3]) for v in vs]
    check("retlocal: return T( args ); -> a named local returned, on lines of its own",
          any("{\n   Point2F r( p.x, p.y );\n   return r;\n}" in x for x in bodies))
    check("retlocal: the reverse, on the inline's one line",
          any("{ return Point2F( p.y, p.x ); }" in x for x in bodies))
    check("retlocal: a class with a destructor refused", refused(skip, "retlocal", "not a value class") and
          not any("Wrap r(" in x for x in bodies))
    ok = True
    for x in bodies:
        nl = x.count("\n") - text.count("\n")
        ok = ok and shapes.reparses(x, it.core[0] + nl, it.core[1] + nl)
    check("retlocal: the function parses at its moved lines", ok and len(bodies) == 2)


def _c_truth(expr, env):
    """A C condition over plain identifiers with ! && || and parentheses, evaluated in env."""
    py = expr.replace("&&", " and ").replace("||", " or ").replace("!", " not ")
    return bool(eval(py, {}, dict(env)))


def _runs_rest(src_tests, env):
    """Whether the rest of the loop body runs under a list of tests: [("flat", d)] or [("nest", g, [c..])]
    (each a jump to the next iteration when it holds)."""
    for it in src_tests:
        if it[0] == "flat":
            if _c_truth(it[1], env):
                return False
        elif _c_truth(it[1], env) and any(_c_truth(c, env) for c in it[2]):
            return False
    return True


def section_night_kinds():
    """sharedcounter, the nested continue tests of ifchain, compound on a commuted sum (the forms of
    ESDamage::buildShapeNodeAndSequenceLists and GuiFancyList::columnAtPoint)."""
    import itertools
    import re
    b, s = gen("""
void f( Int32 n, Int32 m, Int32 *a, Int32 *c )
{
   g( 0 );
   for( Int32 i = 0; i < n; i++ )
   {
      a[ i ] = i;
   }
   for( Int32 j = 0; j < m; j++ )
      c[ j ] = a[ j ] + j;
}
""", ["sharedcounter"])
    check("sharedcounter: two loops' counters -> one, declared above the first, the second renamed",
          has(b, "g( 0 ); Int32 i; for( i = 0; i < n; i++ ) { a[ i ] = i; } for( i = 0; i < m; i++ ) c[ i ] = a[ i ] + i;"))
    b, s = gen("""
void f( Int32 n, Int32 m, Int32 *a, Int32 *c )
{
   for( Int32 i = 0; i < n; i++ )
      a[ i ] = i;
   for( Int32 j = 0; j < m; j++ )
      c[ j ] = a[ j ];
   h( j );
}
""", ["sharedcounter"])
    check("sharedcounter: refused where a counter is used outside its loop", not b and
          refused(s, "sharedcounter", "used outside its own loop"))
    b, s = gen("""
void f( Int32 n, Int32 *a )
{
   for( Int32 i = 0; i < n; i++ )
      for( Int32 j = 0; j < n; j++ )
         a[ j ] = i;
}
""", ["sharedcounter"])
    check("sharedcounter: refused for nested loops", not b and refused(s, "sharedcounter", "inside another"))
    b, s = gen("""
void f( Int32 n, Int32 *a, float *c )
{
   for( Int32 i = 0; i < n; i++ )
      a[ i ] = i;
   for( float x = 0; x < n; x++ )
      c[ 0 ] = x;
}
""", ["sharedcounter"])
    check("sharedcounter: refused where the counters' types differ", not b and refused(s, "sharedcounter", "types differ"))
    b, s = gen("""
void f( Int32 n, Int32 *a, Int32 *c )
{
   Int32 i;
   g( 0 );
   for( i = 0; i < n; i++ )
      a[ i ] = i;
   for( i = 0; i < n; i++ )
      c[ i ] = i;
}
""", ["sharedcounter"])
    check("sharedcounter: the reverse, a shared counter -> one per loop",
          has(b, "g( 0 ); for( Int32 i = 0; i < n; i++ ) a[ i ] = i; for( Int32 i = 0; i < n; i++ ) c[ i ] = i;"))
    b, s = gen("""
void f( Int32 n, Int32 *a, Int32 *c )
{
   Int32 x = 0;
   g( x );
   for( Int32 i = 0; i < n; i++ )
   {
      Int32 right = a[ i ] + x;
      if( right > n )
         return;
      x = right;
   }
   if( n )
   {
      for( Int32 k = 0; k < n; k++ )
      {
         Int32 right = c[ k ] + x;
         x = right;
      }
   }
}
""", ["sharedcounter"])
    check("sharedcounter: a helper declared in two loop bodies -> one above the first loop",
          has(b, "g( x ); Int32 right; for( Int32 i = 0; i < n; i++ ) { right = a[ i ] + x;", "right = c[ k ] + x;"))
    check("sharedcounter: .. and after the leading declarations", sum(1 for x in b if "Int32 right;" in x) == 2)
    b, s = gen("""
void f( Int32 n, Int32 *a, Int32 *c )
{
   for( Int32 i = 0; i < n; i++ )
   {
      Int32 right = a[ i ];
      g( right );
   }
   for( Int32 k = 0; k < n; k++ )
   {
      float right = c[ k ];
      h( right );
   }
}
""", ["sharedcounter"])
    check("sharedcounter: a helper of another type in the second loop is refused",
          not any("right;" in x for x in b) and refused(s, "sharedcounter", "types differ"))

    # ifchain: a nest of continue tests against one guard, and back; the truth table kept
    src = """
void f( Int32 n, bool a, bool b, bool c, bool d )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( d )
         continue;
      if( !a )
      {
         if( !b )
            continue;
         if( c )
            continue;
      }
      g( i );
   }
}
"""
    b_, s = gen(src, ["ifchain"])
    check("ifchain: a nest of continue tests -> one gate",
          has(b_, "if( !d && ( a || ( b && !c ) ) ) { g( i ); }"))
    tests = [("flat", "d"), ("nest", "!a", ["!b", "c"])]
    gates = [re.search(r"if\( (.*) \)\s*\{\s*g\( i \);", x, re.S) for x in b_ if "g( i );" in x and "continue" not in x]
    gates = [g.group(1) for g in gates if g]
    ok = bool(gates)
    for gc in gates:
        for vals in itertools.product((False, True), repeat=4):
            env = dict(zip("abcd", vals))
            if _c_truth(gc, env) != _runs_rest(tests, env):
                ok = False
                FAILS.append("ifchain nest: %r differs at %s" % (gc, env))
    check("ifchain: every gate of the nest has the nest's truth table (%d gates, 16 rows each)" % len(gates), ok)
    b_, s = gen("""
void f( Int32 n, bool a, bool b, bool c )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( !a )
      {
         if( !b )
            continue;
         if( c )
            continue;
      }
   }
}
""", ["ifchain"])
    check("ifchain: a nest with nothing after it is refused", refused(s, "ifchain", "nested continue tests: nothing follows"))
    b_, s = gen("""
void f( Int32 n, bool a, bool b, bool c )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( !a )
      {
         if( !b )
            break;
         if( c )
            break;
      }
      g( i );
   }
}
""", ["ifchain"])
    check("ifchain: a nest of breaks is not the end of the body: refused",
          not has(b_, "if( a || ( b && !c ) )") and refused(s, "ifchain", "does not equal falling off"))
    b_, s = gen("""
void f( Int32 n, bool a, bool b, bool c )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( a || ( b && !c ) )
      {
         g( i );
      }
   }
}
""", ["ifchain"])
    check("ifchain: the reverse, a || gate -> a nest of continue tests",
          has(b_, "if( !a ) { if( !b ) continue; if( c ) continue; } g( i );"))
    nests = [x for x in b_ if "if( !a )" in x and "continue" in x]
    ok = bool(nests)
    for x in nests:
        m = re.search(r"if\( (!a) \)\s*\{\s*if\( (.*?) \)\s*continue;\s*if\( (.*?) \)\s*continue;", x, re.S)
        if not m:
            ok = False
            continue
        for vals in itertools.product((False, True), repeat=3):
            env = dict(zip("abc", vals))
            if _runs_rest([("nest", m.group(1), [m.group(2), m.group(3)])], env) != _c_truth("a || ( b && !c )", env):
                ok = False
    check("ifchain: the reverse keeps the truth table", ok)
    b_, s = gen("""
Int32 f( Int32 n, bool a, bool b, bool c )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( a || ( b && !c ) )
      {
         g( i );
      }
      h( i );
   }
   return 0;
}
""", ["ifchain"])
    check("ifchain: the reverse only where the if ends the loop body", not has(b_, "if( !a ) {"))

    # compound: a commuted sum
    b, s = gen(NODE + """
void f( Node *x, float v, Int32 *p, Int32 k )
{
   x->f = v + x->f;
   x->w += k * 2;
   x->v -= k;
   x->v *= k + 1;
   p[ k++ ] += v;
}
""", ["compound"])
    check("compound: x = e + x -> x += e", has(b, "x->f += v;"))
    check("compound: an integer destination is compoundint's (INERT: bcc32 folds the forms alike)",
          not has(b, "x->w = k * 2 + x->w;") and not has(b, "x->v = ( k + 1 ) * x->v;"))
    bi, _ = gen(NODE + """
void f( Node *x, float v, Int32 *p, Int32 k )
{
   x->f = v + x->f;
   x->w += k * 2;
   x->v -= k;
   x->v *= k + 1;
   p[ k++ ] += v;
}
""", ["compoundint"])
    check("compoundint: x += e -> x = e + x", has(bi, "x->w = k * 2 + x->w;"))
    check("compoundint: x *= e -> x = ( e ) * x", has(bi, "x->v = ( k + 1 ) * x->v;"))
    check("compoundint: never commuted for -", not has(bi, "x->v = k - x->v;"))
    check("compoundint: not the float", not has(bi, "x->f += v;"))
    check("compound: nothing where the left side has a side effect", not any("p[ k++ ] = " in x for x in b + bi))


def section_late_kinds():
    """casesink and getterlocal (the forms OptionsDelegate::populateDisplayModeLists matched from, 8c284b7)."""
    sw = """
void f( Dev *d, Int32 n, List *l )
{
   for( Int32 i = 0; i < n; i++ )
   {
      switch( d[ i ].id )
      {
         case 5:
            if( d[ i ].bad )
               continue;
         case 1:
         case 2:
            break;
         default:
            continue;
      }
      l->add( d[ i ].name );
      l->select( i );
   }
}
"""
    b, s = gen(sw, ["casesink"])
    check("casesink: the work after the switch into the one arm that breaks",
          has(b, "case 1: case 2: l->add( d[ i ].name ); l->select( i ); break; default: continue; } }"))
    check("casesink: .. and with `default: continue;` dropped",
          has(b, "case 1: case 2: l->add( d[ i ].name ); l->select( i ); break; } } }"))
    lifted = [x for x in b if "default" not in x][0]
    b2, s2 = gen(lifted, ["casesink"])
    check("casesink: the reverse gives the original back (default: continue; added)",
          has(b2, " ".join(sw.split()).replace("void f(", "void f(")))
    b, s = gen(sw.replace("         case 1:\n", "         case 1:\n            g();\n            break;\n"), ["casesink"])
    check("casesink: two breaks leave the switch: refused (the work would be duplicated)",
          not b and refused(s, "casesink", "not exactly one break"))
    b, s = gen(sw.replace("         default:\n            continue;\n", ""), ["casesink"])
    check("casesink: no default: refused", not b and refused(s, "casesink", "no default"))
    b, s = gen(sw.replace("      l->select( i );", "      if( i > 3 )\n         break;"), ["casesink"])
    check("casesink: a break of the work's own: refused", not b and refused(s, "casesink", "break of its own"))
    b, s = gen(sw.replace("      l->add( d[ i ].name );", "      Int32 k = d[ i ].name;\n      l->add( k );"), ["casesink"])
    check("casesink: a declaration in the work with a label after its arm: only the form without the default",
          len(b) == 1 and "default" not in b[0] and refused(s, "casesink", "jump past its initialisation"))
    b, s = gen(sw.replace("         case 1:\n", "         case 1:\n            {\n               Int32 name = 0;\n            }\n"), ["casesink"])
    check("casesink: refused where the switch declares a name the work uses",
          not b and refused(s, "casesink", "declare is used in the work"))

    cls = """
class Dev { public: Int32 getId(); };
class Canvas
{
   Dev *win;
   Dev *full;
public:
   Dev *getWindowedDevice() { return win; }
   Dev *getFullScreenDevice() { return full; }
   Dev *findDevice();
};
"""
    two = cls + """
void f( Canvas *canvas )
{
   Int32 windowedId = canvas->getWindowedDevice() ? canvas->getWindowedDevice()->getId() : 0;
   Int32 fullscreenId = canvas->getFullScreenDevice() ? canvas->getFullScreenDevice()->getId() : 0;
   g( windowedId, fullscreenId );
}
"""
    b, s = gen(two, ["getterlocal"])
    check("getterlocal: a plain inline getter twice in a ?: -> a pointer local",
          has(b, "Dev *windowedDevice = canvas->getWindowedDevice(); Int32 windowedId = windowedDevice ? "
                 "windowedDevice->getId() : 0;"))
    check("getterlocal: the pair moves the second read past getId(), not a plain read: not in the safe kind",
          not has(b, "Dev *fullScreenDevice = canvas->getFullScreenDevice(); Int32 windowedId"))
    b, s = gen(two, ["getterlocalunsafe"])
    check("getterlocalunsafe: both locals first, then both ids (Tribes' winDev / fsDev)",
          has(b, "Dev *windowedDevice = canvas->getWindowedDevice(); Dev *fullScreenDevice = canvas->getFullScreenDevice(); "
                 "Int32 windowedId = windowedDevice ? windowedDevice->getId() : 0; Int32 fullscreenId = fullScreenDevice ? "
                 "fullScreenDevice->getId() : 0;"))
    b, s = gen(cls + """
void f( Canvas *canvas )
{
   Int32 id = canvas->findDevice() ? canvas->findDevice()->getId() : 0;
   g( id );
}
""", ["getterlocal", "getterlocalunsafe"])
    check("getterlocal: a getter that is no plain member read goes to the unsafe kind only",
          len(b) == 1 and "Dev *findDevice = canvas->findDevice();" in " ".join(b[0].split()))
    b, s = gen(cls + """
void f( Canvas *canvas )
{
   Int32 id = canvas->lookUp() ? canvas->lookUp()->getId() : 0;
   g( id );
}
""", ["getterlocal", "getterlocalunsafe"])
    check("getterlocal: a getter whose declaration is not in view: nothing", not b)
    b, s = gen(cls + """
void f( Canvas *canvas, Int32 windowedDevice )
{
   Int32 id = canvas->getWindowedDevice() ? canvas->getWindowedDevice()->getId() : windowedDevice;
   g( id );
}
""", ["getterlocal"])
    check("getterlocal: refused where the local's name is taken", not b and refused(s, "getterlocal", "would clash"))


def section_scratch_kinds():
    """readlocal, asgncond's reverse and chainsplit (the forms the scratch-register round matched from: processEvent,
    the turret, HudMtrSelectPopUp::onAdd, applySelectedResolution)."""
    cls = """
struct Event { Int32 type; };
struct MsgEvent : public Event { Int32 message; };
struct Ext { Int32 x, y; void set( Int32, Int32 ); };
struct Sensor { UInt8 ownTeamMask; };
class Box { public: Ext extent; };
class Meter
{
   UInt8 teamMask;
   Sensor sensorRecord;
   Ext rowExtent[ 2 ];
   Box *box;
   Int32 m_count;
public:
   void f( const Event *event );
   void g( Int32 );
};
"""
    src = cls + """
void Meter::f( const Event *event )
{
   switch( event->type )
   {
      case 1:
         if( static_cast<const MsgEvent *>( event )->message == 7 )
            g( 1 );
         break;
   }
   sensorRecord.ownTeamMask = teamMask;
   box->extent.set( rowExtent[ 0 ].y, rowExtent[ 0 ].y );
   box->extent.set( rowExtent[ 1 ].y, rowExtent[ 1 ].y );
   g( m_count );
   g( box->extent.x + 1 );
}
"""
    b, s = gen(src, ["readlocal"])
    check("readlocal: a cast's member compared, among case labels: declared, then assigned (processEvent)",
          has(b, "case 1: Int32 message; message = static_cast<const MsgEvent *>( event )->message; if( message == 7 )"))
    check("readlocal: a bare member stored through another object: named after its last word (the turret's mask)",
          has(b, "UInt8 mask = teamMask; sensorRecord.ownTeamMask = mask;"))
    check("readlocal: the same element read as both arguments: one local, both uses (onAdd)",
          has(b, "Int32 y = rowExtent[ 0 ].y; box->extent.set( y, y );"))
    check("readlocal: a member as a call's argument, named without its m_", has(b, "Int32 count = m_count; g( count );"))
    check("readlocal: an argument that is no plain read (arithmetic) is left alone", not has(b, "= box->extent.x + 1"))
    # GuiCompList::setSelected: a bare member, declared const in a base class, as a call's argument
    bc, sc = gen("""
struct HardPoint { Int32 id; };
class Pane { public: const HardPoint *m_hardPoint; HardPoint *m_spare; };
class List : public Pane
{
public:
   void f();
   void g( const HardPoint * );
};

void List::f()
{
   g( m_hardPoint );
   g( m_spare );
}
""", ["readlocal"])
    check("readlocal: a bare member declared const in a base: the local is const too (setSelected's m_hardPoint)",
          has(bc, "const HardPoint *hardPoint = m_hardPoint; g( hardPoint );")
          and not has(bc, "{ HardPoint *hardPoint = m_hardPoint;"))
    check("readlocal: a bare member of a base not declared const: the local is not const",
          has(bc, "HardPoint *spare = m_spare; g( spare );") and not has(bc, "const HardPoint *spare"))
    first = [x for x in b if "Int32 y = rowExtent[ 0 ].y;" in x][0]
    b2, s2 = gen(first, ["readlocal"])
    check("readlocal: the second read assigns the earlier local again (onAdd's `size = ..[ 1 ].y;`)",
          has(b2, "y = rowExtent[ 1 ].y; box->extent.set( y, y );"))
    b, s = gen(src.replace("   sensorRecord.ownTeamMask = teamMask;", "   UInt8 mask = 0;\n   g( mask );\n"
                                                                        "   sensorRecord.ownTeamMask = teamMask;"),
               ["readlocal"])
    check("readlocal: both names taken (the member and its last word) refused",
          not has(b, "= teamMask; sensorRecord") and refused(s, "readlocal", "would clash"))
    b, s = gen(src.replace("box->extent.set( rowExtent[ 0 ].y, rowExtent[ 0 ].y );",
                           "box->extent.set( rowExtent[ 0 ].y, next() );"), ["readlocal"])
    check("readlocal: another call in the statement refused (arguments are evaluated right to left)",
          not has(b, "= rowExtent[ 0 ].y; box->extent.set( y, next() )") and refused(s, "readlocal", "another call"))
    b, s = gen(cls.replace("UInt8 teamMask;", "Matrix teamMask;") + """
void Meter::f( const Event *event )
{
   sensorRecord.ownTeamMask = teamMask;
}
""", ["readlocal"])
    check("readlocal: a member that is no scalar or pointer refused", not b and refused(s, "readlocal", "not a scalar"))

    # asgncond's reverse: `T *x; if( ( x = e ) != 0 )` -> `T *x = e; if( x )` (the turret's shape)
    b, s = gen("""
class Shape;
class Turret { Shape *shapeInstance; public: void f(); };
void Turret::f()
{
   Shape *shape;
   if( ( shape = shapeInstance ) != 0 )
      g( shape );
}
""", ["asgncond"])
    check("asgncond: the reverse, `T *x; if( ( x = e ) != 0 )` -> `T *x = e; if( x )` (no condassign kind needed)",
          has(b, "Shape *shape = shapeInstance; if( shape )"))
    b, s = gen("""
void f( Shape *p )
{
   Shape *shape;
   if( p->ok )
      return;
   if( ( shape = p->shape ) != 0 )
      g( shape );
}
""", ["asgncond"])
    check("asgncond: a declaration not just above is not merged (only `x = e;` taken out)",
          not has(b, "Shape *shape = p->shape;") and has(b, "shape = p->shape; if( shape )"))

    # chainsplit
    ccls = """
class TextList { public: const char *getSelectedText(); };
class Combo { public: TextList *getContentTextList(); };
class Ctrl { public: Ctrl *findControlWithTag( Int32 ); Ctrl &self(); };
class Root { public: Ctrl *getContentControl(); };
class Dlg { Root *root; public: void apply(); };
"""
    b, s = gen(ccls + """
void Dlg::apply()
{
   const char *selected = ( (Combo *) root->getContentControl()->findControlWithTag( 5 ) )->getContentTextList()->getSelectedText();
   g( selected );
}
""", ["chainsplit"])
    check("chainsplit: a call chain split at the intermediate, typed from the callee's declaration (applySelectedResolution)",
          has(b, "TextList *contentTextList = ( (Combo *) root->getContentControl()->findControlWithTag( 5 ) )->getContentTextList(); "
                 "const char *selected = contentTextList->getSelectedText();"))
    check("chainsplit: the inner chain (the outer chain's object) is not split: the outer calls count as other calls",
          not has(b, "Ctrl *contentControl = root->getContentControl();") and refused(s, "chainsplit", "another call"))
    split = [x for x in b if "TextList *contentTextList" in x][0]
    b2, s2 = gen(split, ["chainsplit"])
    check("chainsplit: the reverse joins the local back (one use, in the next statement)",
          has(b2, "const char *selected = ( (Combo *) root->getContentControl()->findControlWithTag( 5 ) )"
                  "->getContentTextList()->getSelectedText();"))
    b, s = gen(ccls + """
void Dlg::apply()
{
   const char *selected = root->getContentControl()->self().findControlWithTag( 5 );
}
""", ["chainsplit"])
    check("chainsplit: an intermediate that is a reference refused", not has(b, "Ctrl &self = ") and
          refused(s, "chainsplit", "not a pointer"))
    b, s = gen(ccls + """
void Dlg::apply()
{
   g( next(), root->getContentControl()->findControlWithTag( 5 ) );
}
""", ["chainsplit"])
    check("chainsplit: another call in the statement refused", not b and refused(s, "chainsplit", "another call"))
    b, s = gen(ccls + """
void Dlg::apply()
{
   const char *selected = unknown->getList()->getSelectedText();
}
""", ["chainsplit"])
    check("chainsplit: a callee whose declaration is not in view refused", not b and refused(s, "chainsplit", "not in view"))
    b, s = gen(ccls + """
void Dlg::apply()
{
   TextList *contentTextList = 0;
   g( contentTextList );
   const char *selected = ( (Combo *) root )->getContentTextList()->getSelectedText();
}
""", ["chainsplit"])
    check("chainsplit: the callee's name taken: the type's name", has(b, "TextList *textList = ( (Combo *) root )->getContentTextList();"))


def section_accessor_probe():
    """`ssm try --probe-accessor` (trial.accessor_probes): the sites, the injected member inline, what is refused,
    whether the class has its own accessor; every variant parses back.  Then HudManager::addHudElement before
    8c54938: the m_watchedVehicle store is a site and the class's setWatchedVehicle is named."""
    from ssm import trial
    src = """
struct Rep { Int32 id; };
class Ctrl
{
public:
   Int32 teamMask;
   Rep *reps[ 4 ];
   Vehicle *watched;
   Point3F pos;
   Int32 getTeam() { return teamMask; }
   void setWatched( Vehicle *v ) { watched = v; }
   Rep *getRep( int i ) { return reps[ i ]; }
   void g();
};
class Mgr
{
   Int32 count;
public:
   void f( Ctrl *c, Ctrl &r );
};
void Mgr::f( Ctrl *c, Ctrl &r )
{
   Point3F local;
   if( c->teamMask == 2 )
      c->watched = 0;
   Rep *rep = c->reps[ count ];
   g2( rep->id, r.teamMask );
   this->count = 1;
   c->g();
   g3( &c->teamMask );
   c->teamMask += 1;
   c->reps[ 1 ] = 0;
   local.x = 1.0f;
   c->pos.x = 2.0f;
}
"""
    text = src.strip("\n") + "\n"
    it = [i for i in units.items(text) if i.kind == "func"][-1]
    got = trial.accessor_probes(text, it.core[0], it.core[1])
    labels = [n for n, b, info in got]
    by = {info["what"]: (b, info) for n, b, info in got}
    for n, b, info in got:
        if not shapes.reparses(b, it.core[0] + 1, it.core[1] + 1):
            FAILS.append("accessor probe does not parse back: %s" % n)
    check("accessor: a compared read through a member inline of a derived class, the class's getTeam named",
          "c->teamMask read" in by and has([by["c->teamMask read"][0]],
                                            "struct ssmProbe_teamMask : Ctrl { Int32 get() const { return teamMask; } };",
                                            "if( static_cast<const ssmProbe_teamMask *>( c )->get() == 2 )")
          and by["c->teamMask read"][1]["has"] == "getTeam")
    check("accessor: a store -> set( e ), the class's setWatched named",
          "c->watched written" in by and has([by["c->watched written"][0]],
                                             "static_cast<ssmProbe_watched *>( c )->set( 0 );")
          and by["c->watched written"][1]["has"] == "setWatched")
    check("accessor: an element read -> at( i ), the class's getRep named",
          "c->reps[ .. ] read" in by and has([by["c->reps[ .. ] read"][0]],
                                             "Rep *rep = static_cast<const ssmProbe_reps *>( c )->at( count );")
          and by["c->reps[ .. ] read"][1]["has"] == "getRep")
    check("accessor: through a reference: &r", "r.teamMask read" in by and
          has([by["r.teamMask read"][0]], "static_cast<const ssmProbe_teamMask *>( &r )->get()"))
    check("accessor: a read through a local pointer of another class, no accessor there",
          "rep->id read" in by and by["rep->id read"][1]["has"] is None)
    check("accessor: not this->m, not a call, not &p->m, not a compound store, not an element store, not a local "
          "struct's member, not a struct member's member",
          len(got) == 5 and not any(info["line"] > 26 for n, b, info in got))
    many = text.replace("   c->pos.x = 2.0f;\n", "".join("   g2( c->teamMask, %d );\n" % k for k in range(40)))
    check("accessor: the first 30 sites", len(trial.accessor_probes(many, it.core[0], it.core[1] + 39)) == trial.ACCESSOR_CAP)
    # the known answer: addHudElement before 8c54938
    from ssm import config
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    try:
        old = subprocess.run(["git", "show", "8c54938^:src/engine/SimGui/code/ssHudManager.cpp"], cwd=root,
                             capture_output=True, text=True, check=True).stdout
    except (subprocess.CalledProcessError, OSError):
        print("skip: no git history for 8c54938")
        return
    it = [i for i in units.items(old) if i.kind == "func" and i.name and "addHudElement" in i.name][0]
    got = trial.accessor_probes(old, it.core[0], it.core[1], config.Config())
    hit = [info for n, b, info in got if info["what"] == "meter->m_watchedVehicle written"]
    check("accessor: addHudElement's m_watchedVehicle store is a site and HudMtrCtrl's setWatchedVehicle is named",
          hit and hit[0]["has"] == "setWatchedVehicle")


def section_accessor_call_probe():
    """--probe-accessor's call sites (2026-12-15): a member function called with arguments on another object,
    through an injected inline of the object's class taking them by value; what is left alone.  Then
    Vehicle::updateArtilleryState before 6b748f88: the reactor arm's apply call is a site."""
    from ssm import trial
    src = """
class Part { public: Int32 id; };
class Record
{
public:
   Int32 count;
   virtual void apply( Part *entry, Int32 type, float amount );
   Part *find( Int32 code );
   void clear();
   void set( Int32 a );
   void set( Int32 a, Int32 b );
   static void reset( Int32 a );
};
class Owner
{
   Record record;
   Record *other;
public:
   void f( Int32 code );
};
void Owner::f( Int32 code )
{
   Part *entry = record.find( code );
   record.clear();
   ( &record )->apply( entry, 0, 2.0f );
   other->apply( entry, 1, 3.0f );
   record.set( 1 );
   other->reset( 2 );
   this->g( code );
}
"""
    text = src.strip("\n") + "\n"
    it = [i for i in units.items(text) if i.kind == "func"][-1]
    got = [(n, b, info) for n, b, info in trial.accessor_probes(text, it.core[0], it.core[1]) if info["how"] == "call"]
    by = {info["what"]: b for n, b, info in got}
    for n, b, info in got:
        if not shapes.reparses(b, it.core[0] + 1, it.core[1] + 1):
            FAILS.append("accessor call probe does not parse back: %s" % n)
    check("accessor call: a member object's call through a pass-through inline, its result returned",
          "record.find( .. ) called" in by and has([by["record.find( .. ) called"]],
              "struct ssmProbe_find : Record { Part * call( Int32 a0 ) { return find( a0 ); } };",
              "Part *entry = static_cast<ssmProbe_find *>( &record )->call( code );"))
    check("accessor call: `( &obj )->f( .. )`, every argument a by-value parameter",
          "( &record )->apply( .. ) called" in by and has([by["( &record )->apply( .. ) called"]],
              "struct ssmProbe_apply : Record { void call( Part * a0, Int32 a1, float a2 ) { apply( a0, a1, a2 ); } };",
              "static_cast<ssmProbe_apply *>( ( &record ) )->call( entry, 0, 2.0f );"))
    check("accessor call: through a pointer member", "other->apply( .. ) called" in by)
    check("accessor call: not a call without arguments, an overloaded or a static member, nor this's own",
          len(got) == 3)
    from ssm import config
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    try:
        old = subprocess.run(["git", "show", "6b748f88^:src/game/code/ssVehicleModule.cpp"], cwd=root,
                             capture_output=True, text=True, check=True).stdout
    except (subprocess.CalledProcessError, OSError):
        print("skip: no git history for 6b748f88^")
        return
    it = [i for i in units.items(old) if i.kind == "func" and i.name and "updateArtilleryState" in i.name][0]
    got = trial.accessor_probes(old, it.core[0], it.core[1], config.Config())
    hit = [info for n, b, info in got if info["how"] == "call" and info["member"] == "apply"]
    check("accessor call: updateArtilleryState's two ( &esDamageRecord )->apply calls are sites",
          len(hit) == 2 and hit[0]["class"] == "ESDamage")


def section_history_kinds():
    """ctorinit, deadreturn, zeroinit, pointerwalk, shiftmul, predlocal (the forms of the history analysis):
    a positive and a refusal each; pointerwalk and predlocal also on the pre-fix texts that matched from them."""
    cls = """
class Hist
{
   Int32 maxHistory;
   Int32 historyPos;
   Vector<int> history;
   Point3F where;
public:
   Hist( Int32 n );
};
"""
    b, s = gen(cls + """
Hist::Hist( Int32 n ) : history( 5 )
{
   maxHistory = 0;
   historyPos = -1;
   g( n );
}
""", ["ctorinit"])
    check("ctorinit: leading stores into the list, in declaration order",
          has(b, "Hist::Hist( Int32 n ) : maxHistory( 0 ), historyPos( -1 ), history( 5 ) { g( n ); }"))
    b, s = gen(cls + """
Hist::Hist( Int32 n ) : historyPos( -1 ), history( n ), maxHistory( n )
{
   g( n );
}
""", ["ctorinit"])
    check("ctorinit: the list's scalars into the body's first statements",
          has(b, "Hist::Hist( Int32 n ) : history( n ) { historyPos = -1; maxHistory = n; g( n ); }"))
    check("ctorinit: the list in declaration order", has(b, ": maxHistory( n ), historyPos( -1 ), history( n ) {"))
    b, s = gen(cls + """
Hist::Hist( Int32 n )
{
   where = Point3F( 0, 0, 0 );
   maxHistory = g( n );
}
""", ["ctorinit"])
    check("ctorinit: a class member or a computed value is not moved", b == [] and refused(s, "ctorinit", "not a scalar"))
    b, s = gen("""
void Hist::f( Int32 n )
{
   maxHistory = 0;
}
""", ["ctorinit"])
    check("ctorinit: not a constructor: nothing", b == [])

    b, s = gen("""
bool f( Int32 n )
{
   g( n );
   return (true);
}
""", ["deadreturn"])
    check("deadreturn: `return (true);` then a dead `return (false);`", has(b, "return (true); return (false); }"))
    b, s = gen("""
Int32 f( Int32 n )
{
   g( n );
   return n;
   return 0;
}
""", ["deadreturn"])
    check("deadreturn: the dead second return dropped", has(b, "g( n ); return n; }"))
    b, s = gen("""
void f( Int32 n )
{
   g( n );
   return;
}
""", ["deadreturn"])
    check("deadreturn: nothing in a void function", b == [])

    b, s = gen("""
void f( Int32 n, Node *q )
{
   Int32 x;
   float y = 0.0f;
   Node *p;
   Int32 z;
   g( z );
   x = n + 1;
   y = n;
   p = q;
   z = 3;
}
""", ["zeroinit"])
    check("zeroinit: a dead initialiser added", has(b, "Int32 x = 0;") and has(b, "Node *p = 0;"))
    check("zeroinit: a dead `= 0.0f` dropped", has(b, "float y; Node *p;"))
    check("zeroinit: a local read before it is assigned is left alone",
          not has(b, "Int32 z = 0;") and refused(s, "zeroinit", "not assigned before it is read"))

    src = """
struct Cell { Int32 v; };
class Q
{
   Int32 buf[ 16 ];
   Cell cells[ 8 ];
   Int32 quota[ 8 ];
public:
   void f( Int32 n, char *buffer, char c, const Q *src );
};
void Q::f( Int32 n, char *buffer, char c, const Q *src )
{
   Int32 *p = &buf[ 2 ];
   for( Int32 i = 0; i < n; i++ )
   {
      g( *p );
      p++;
   }
   for( Int32 j = 0; j < n; j++ )
   {
      g( cells[ j + 1 ].v );
   }
   int k = 0;
   char *w = buffer;
   while( k < n )
   {
      *w = c;
      k++;
      w++;
   }
   Int32 m;
   Int32 *to;
   const Int32 *from;
   for( m = 0, to = quota, from = src->quota; m < 8; m++, to++, from++ )
   {
      if( *from > 0 )
         *to += *from;
   }
}
"""
    b, s = gen(src, ["pointerwalk"])
    check("pointerwalk: &a[ k ] stepped as the body's last statement -> a[ i + k ]", has(b, "{ g( buf[ i + 2 ] ); }")
          and not has(b, "Int32 *p = &buf[ 2 ]; for( Int32 i = 0; i < n; i++ ) { g( buf"))
    check("pointerwalk: a[ i + k ] -> a pointer from &a[ k ], stepped at the body's end and in the increment",
          has(b, "Cell *cell = &cells[ 1 ]; for( Int32 j = 0; j < n; j++ ) { g( cell->v ); cell++; }")
          and has(b, "for( Int32 j = 0; j < n; j++, cell++ ) { g( cell->v ); }"))
    check("pointerwalk: a while with the counter and the pointer stepped at its end (readQuotedField)",
          has(b, "int k = 0; while( k < n ) { buffer[ k ] = c; k++; }"))
    check("pointerwalk: the for header's pointers, each and together (ssAddVehicleQuotaAtTier)",
          has(b, "for( m = 0, from = src->quota; m < 8; m++, from++ ) { if( *from > 0 ) quota[ m ] += *from; }")
          and has(b, "for( m = 0; m < 8; m++ ) { if( src->quota[ m ] > 0 ) quota[ m ] += src->quota[ m ]; }"))
    b, s = gen(src.replace("      g( *p );\n      p++;", "      if( n )\n         continue;\n      g( *p );\n      p++;"),
               ["pointerwalk"])
    check("pointerwalk: a continue that skips the step refused",
          not has(b, "g( buf[ i + 2 ] );") and refused(s, "pointerwalk", "continue"))
    b, s = gen(src.replace("      *w = c;", "      *w = c;\n      g2( w + 1 );"), ["pointerwalk"])
    check("pointerwalk: the pointer used other than *p, p->, p[ j ] or its value refused",
          not has(b, "buffer[ k ] = c;") and refused(s, "pointerwalk", "used other than"))

    b, s = gen("""
void f( Int32 n, Int32 *a, float x )
{
   Int32 y = n * 2;
   g( a[ n << 2 ] );
   Int32 w = 2 * n * 3;
   float v = x * 2;
   Int32 u = h() * 2;
   Int32 s = 1 + n + n;
}
""", ["shiftmul"])
    check("shiftmul: x * 2 -> x + x", has(b, "Int32 y = ( n + n );"))
    check("shiftmul: x * 2 against x << 1, 2 * x is mulfold's (INERT)", not has(b, "Int32 y = ( n << 1 );")
          and not has(b, "Int32 y = 2 * n;") and not has(b, "g( a[ n * 4 ] );") and not has(b, "Int32 w = n * 6;"))
    bm, _ = gen("""
void f( Int32 n, Int32 *a, float x )
{
   Int32 y = n * 2;
   g( a[ n << 2 ] );
   Int32 w = 2 * n * 3;
   Int32 z = ( n + 4 ) * 2;
}
""", ["mulfold"])
    check("mulfold: x * 2 -> x << 1, 2 * x", has(bm, "Int32 y = ( n << 1 );") and has(bm, "Int32 y = 2 * n;")
          and not has(bm, "Int32 y = ( n + n );"))
    check("mulfold: x << 2 -> x * 4", has(bm, "g( a[ n * 4 ] );"))
    check("mulfold: constant factors folded and reordered", has(bm, "Int32 w = n * 6;") and has(bm, "Int32 w = n * 3 * 2;"))
    check("mulfold: not a sum with a constant against its shift", not has(bm, "Int32 z = ( ( n + 4 ) << 1 );"))
    bz, _ = gen("""
void f( Int32 n, Int32 k )
{
   Int32 z = ( n + 4 ) * 2;
   Int32 q = ( n + k ) << 1;
}
""", ["shiftmul"])
    bq, _ = gen("""
void f( Int32 n, Int32 k )
{
   Int32 q = ( n + k ) << 1;
}
""", ["mulfold"])
    check("mulfold: ( n + k ) << 1 -> ( n + k ) * 2", has(bq, "Int32 q = ( n + k ) * 2;"))
    check("shiftmul: ( h + 4 ) * 2 -> ( h + 4 ) << 1 (a shift does not distribute)",
          has(bz, "Int32 z = ( ( n + 4 ) << 1 );") and not has(bz, "Int32 z = 2 * ( n + 4 );"))
    check("shiftmul: ( n + k ) << 1 -> * 2 is mulfold's (no constant to distribute)", not has(bz, "Int32 q = ( n + k ) * 2;"))
    check("shiftmul: never a float, never a call", not has(b, "x << 1") and not has(b, "h() << 1") and
          refused(s, "shiftmul", "not an integer") and refused(s, "shiftmul", "side effect"))
    check("shiftmul: `1 + n + n` is no x + x (the left operand is 1 + n)", not has(b, "Int32 s = 1 + ( n << 1 )"))

    pred = """
class Stream
{
   bool playback;
public:
   bool isPlaybackView() { return playback; }
   bool remote();
};
class Dlg
{
   Stream *stream;
public:
   void f( Int32 n );
};
void Dlg::f( Int32 n )
{
   if( stream->isPlaybackView() )
      g( n );
   if( stream->remote() )
      g( 1 );
}
"""
    b, s = gen(pred, ["predlocal"])
    check("predlocal: an inline bool predicate named before its if",
          has(b, "bool playbackView = stream->isPlaybackView(); if( playbackView ) g( n );"))
    check("predlocal: a predicate whose body is not in view refused",
          not has(b, "= stream->remote();") and refused(s, "predlocal", "not an inline"))
    # the known answers: pre-fix texts that matched from these two kinds
    from ssm import config
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for rev, path, name, kind, want in (
            ("bc47e7d^", "src/game/code/ssJoinDelegate.cpp", "readQuotedField", "pointerwalk", "buffer[ i ] = c;"),
            ("277ab8b^", "src/game/code/ssWeaponArray.cpp", "WeaponArray::inspectRead", "pointerwalk", "list.bytes[ i + 1 ] = 0;"),
            ("bccd5f0^", "src/game/code/ssDustPool.cpp", "updateAndReapEntries", "pointerwalk", "PoolBlock* pBlock = blocks[ i ];"),
            ("2385a68^", "src/game/code/ssHudDlgPrefPopUp.cpp", "HudDlgPrefPopUp::onMessage", "predlocal",
             "bool playbackView = ((PlayerPacketStreamClient *)manager->findObject(PlayerPSCId))->ssIsPlaybackView();")):
        try:
            old = subprocess.run(["git", "show", "%s:%s" % (rev, path)], cwd=root, capture_output=True, text=True,
                                 check=True).stdout
        except (subprocess.CalledProcessError, OSError):
            print("skip: no git history for %s" % rev)
            continue
        it = [i for i in units.items(old) if i.kind == "func" and i.name and name in i.name][0]
        vs, skip, dup = shapes.generate(old, it.core[0], it.core[1], [kind], 1, config.Config())
        check("%s: %s's pre-fix text (%s) gives the form it matched from" % (kind, name, rev),
              any(" ".join(want.split()) in " ".join(shapes.apply_edits(old, v[3]).split()) for v in vs))


def section_elsebreak():
    """elsebreak (2026-12-03, the weight-only family of ssm/wsolve.py): the else after an arm that leaves, anywhere; the
    jump into both arms of an if/else and back; earlyblock's `if( c ) work; break;` -> `if( !c ) break; work; break;`
    (ChatPlugin::consoleCallback's Say arm, De Morgan spelled too)."""
    b, s = gen("""
void f( Int32 a, Int32 b, Node *n )
{
   switch( a )
   {
      case 1:
      {
         if( b == 0 )
         {
            g( b );
            break;
         }
         delete n;
         break;
      }
      case 2:
      {
         if( b > 3 )
            g( b );
         else
            h( b );
         break;
      }
      case 3:
      {
         if( !n || b <= 4 )
            g( a );
         break;
      }
   }
}
""", ["elsebreak", "earlyblock"])
    check("elsebreak: the rest of a case arm after an arm that breaks as the else", has(b, "break; } else delete n; break; }"))
    check("elsebreak: the rest with its jump inside the else", has(b, "break; } else { delete n; break; } }"))
    check("elsebreak: the break moved into both arms", has(b, "if( b > 3 ) { g( b ); break; } else { h( b ); break; } }"))
    check("earlyblock: `if( c ) work; break;` -> `if( !c ) break; work; break;`",
          has(b, "if( !( !n || b <= 4 ) ) break; g( a ); break;"))
    check("earlyblock: the same with De Morgan's spelling", has(b, "if( n && b > 4 ) break; g( a ); break;"))
    b, s = gen("""
void f( Int32 a, Int32 b )
{
   while( a )
   {
      if( b )
      {
         g( b );
         continue;
      }
      else
      {
         h( a );
         continue;
      }
   }
}
""", ["elsebreak"])
    check("elsebreak: a jump ending both arms moved after the if/else", has(b, "else { h( a ); } continue; }"))
    b, s = gen("""
void f( Int32 a, Int32 b )
{
   switch( a )
   {
      case 1:
         if( b )
            return;
         Int32 x = b;
         g( x );
         break;
      case 2:
         g( x );
         break;
   }
}
""", ["elsebreak"])
    check("elsebreak: a declaration of the rest used after it is refused", refused(s, "elsebreak", "used after it"))


def section_round_g_kinds():
    """The three forms of the round that matched the radar constructor and buildDamageRegionNodeTables (2026-12-09):
    (1) splitasgn inside a same-file inline the function calls (`Int32 t = a; t -= b;` <-> `Int32 t = a - b;` in
    chordSquared, 86f7ef4f), every statement kind being applied to such inlines; (2) elsereturn's loop-body form for a
    rest of several statements (`if( c ) break; S..` <-> `if( !c ) { S.. } else break;`, 6bf1491d); (3) zeroinit's hoist
    of an inner loop's local to the ENCLOSING loop's body, also for a name other loops declare (6bf1491d)."""
    b, s = gen("""
static inline Int32 sq( const Int32 &r, const Int32 &w )
{
   Int32 t = r * r;
   t -= ( w >> 1 ) * ( w >> 1 );
   return t;
}

static inline Int32 unused( Int32 a )
{
   Int32 t = a;
   t += 2;
   return t;
}

void f( Int32 *out, Int32 r, Int32 w )
{
   out[ 0 ] = sq( r, w );
}
""", ["splitasgn"])
    check("inline: splitasgn in the same-file inline the function calls",
          has(b, "Int32 t = r * r - ( w >> 1 ) * ( w >> 1 ); return t;"))
    check("inline: an inline the function does not call is not rewritten", not has(b, "Int32 t = a + 2;"))
    b, s = gen("""
void f( Node *node, Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( node == 0 )
         break;
      Node *next = find( i + 1 );
      node->next = next;
      node = next;
   }
}
""", ["elsereturn"])
    check("elsereturn: `if( c ) break; S..` -> `if( !c ) { S.. } else break;`",
          has(b, "if( node != 0 ) { Node *next = find( i + 1 ); node->next = next; node = next; } else break; }"))
    b, s = gen("""
void f( Node *node, Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( node != 0 )
      {
         Node *next = find( i + 1 );
         node->next = next;
         node = next;
      }
      else
         break;
   }
}
""", ["elsereturn"])
    check("elsereturn: `if( c ) { S.. } else break;` -> `if( !c ) break; S..`",
          has(b, "if( node == 0 ) break; Node *next = find( i + 1 ); node->next = next; node = next; }"))
    b, s = gen("""
void f( Node *node, Int32 n, Int32 **rows )
{
   for( Int32 i = 0; i < n; i++ )
   {
      Node *next = find( i );
      node->next = next;
   }
   for( Int32 j = 0; j < n; j++ )
   {
      Int32 *ids = rows[ j ];
      node = get( ids[ 0 ] );
      for( Int32 k = 1; k < ids[ 1 ]; k++ )
      {
         Node *next = get( ids[ k ] );
         node->next = next;
         node = next;
      }
   }
}
""", ["zeroinit"])
    check("zeroinit: an inner loop's local after the enclosing body's declarations, a name another loop declares",
          has(b, "Int32 *ids = rows[ j ]; Node *next = 0; node = get( ids[ 0 ] );", "next = get( ids[ k ] );"))
    check("zeroinit: .. and at the top of the enclosing loop's body",
          has(b, "{ Node *next = 0; Int32 *ids = rows[ j ];"))
    check("zeroinit: a name declared twice is not hoisted to the function's top",
          not has(b, "{ Node *next = 0; for( Int32 i = 0;"))


def section_week_kinds():
    """The forms of the week's matches (2026-12-02, later): gatenest, earlyblock, chainsplit's split moved back to the
    cast, ctorargs, declswap, accessortemp; a positive and a refusal each."""
    b, s = gen("""
void f( Int32 a, Int32 b, Int32 c )
{
   if( a && b && c )
   {
      g( a );
   }
}
""", ["gatenest"])
    check("gatenest: the last test as an if of its own", has(b, "if( a && b ) { if( c ) { g( a ); } }"))
    b, s = gen("""
void f( Int32 a, Int32 b )
{
   switch( a )
   {
      case 1:
      {
         if( b == 0 )
            return;
         g( b );
         return;
      }
      case 2:
      {
         if( b == 0 )
            return;
         g( b );
      }
   }
   h( a );
}
""", ["earlyblock", "earlyret"])
    check("earlyblock: in a case arm, the rest ending in a jump: the gate with the jump kept after it",
          has(b, "if( b != 0 ) { g( b ); return; } return; } case 2:"))
    check("earlyblock: a rest that falls off the arm is not gated", not has(b, "if( b != 0 ) { g( b ); } return; }"))
    check("earlyblock: earlyret's refusal stands for that arm", refused(s, "earlyret", "does not equal falling off"))
    b, s = gen("""
void f( Int32 a, Int32 b )
{
   switch( a )
   {
      case 1:
      {
         if( b != 0 )
         {
            g( b );
            return;
         }
         return;
      }
   }
   h( a );
}
""", ["earlyblock"])
    check("earlyblock, the reverse: if( c ) { work; return; } return; -> if( !c ) return; work",
          has(b, "if( b == 0 ) return; g( b ); return; } }"))
    classes = """
class TextList
{
public:
   const char *getSelectedText();
};
class Combo
{
public:
   TextList *getContentTextList();
   TextList *list;
   TextList *getList() { return list; }
};
class Box
{
public:
   Combo *combo;
   Combo *getCombo() { return combo; }
   void *find( Int32 );
   void f( Int32 n );
};
"""
    b, s = gen(classes + """
void Box::f( Int32 n )
{
   TextList *list = static_cast<Combo *>( find( n ) )->getContentTextList();
   const char *sel = list->getSelectedText();
   g( sel );
}
""", ["chainsplit"])
    check("chainsplit: the split moved back to the cast", has(b, "Combo *combo = static_cast<Combo *>( find( n ) ); "
                                                              "const char *sel = combo->getContentTextList()->getSelectedText();"))
    b, s = gen(classes + """
void Box::f( Int32 n )
{
   Combo *c = (Combo *) find( n );
   g( c->list );
   Combo *d = (Combo *) find( n );
   g( d->combo2 );
}
""", ["accessortemp"])
    check("accessortemp: a pointer used once for a member with an inline accessor -> the accessor on the expression",
          has(b, "g( ( (Combo *) find( n ) )->getList() );"))
    check("accessortemp: no accessor for the member: refused", refused(s, "accessortemp", "no inline accessor"))
    b, s = gen("""
void f( Int32 n )
{
   float x = fa( n );
   float y = fb( n );
   Point2F p( x, y );
   float v = fa( n );
   float u = fb( n );
   Point2F q( u, v );
   float w = 1.0f;
   float z = 2.0f;
   Point2F r( w, z );
   h( p, q, r );
}
""", ["ctorargs"])
    check("ctorargs: declared last argument first (right-to-left evaluation kept) -> in place",
          has(b, "Point2F q( fb( n ), fa( n ) );"))
    check("ctorargs: pure initialisers in any order", has(b, "Point2F r( 1.0f, 2.0f );"))
    check("ctorargs: calls in the other order are refused", not has(b, "Point2F p( fa( n ), fb( n ) );") and
          refused(s, "ctorargs", "evaluated in the other order"))
    b, s = gen("""
void f( const char *s )
{
   g( s );
   {
      Int32 n = atoi( s );
      PlayerRep *rep;
      Int32 a = atoi( s );
      Int32 b = atoi( s );
      rep = h( n, a, b );
   }
}
""", ["declswap"])
    check("declswap: a call's initialiser and a declaration without one, in a nested block",
          has(b, "PlayerRep *rep; Int32 n = atoi( s ); Int32 a"))
    check("declswap: two calls are not swapped", not has(b, "Int32 b = atoi( s ); Int32 a = atoi( s );") and
          refused(s, "declswap", "both initialisers call"))


def section_match_round_kinds():
    """The forms three functions matched from (2026-12-02): readlocal's call object, resultlocal, fieldlocal; a
    positive and a refusal each, and the pre-fix texts."""
    classes = """
struct Image
{
   void clear();
};
class Owner
{
public:
   struct Flags
   {
      UInt8 active;
      bool on;
      Int32 count;
   } flags;
   union { void *raw; Image *image; };
};
class Obj
{
public:
   Owner *owner;
   Image *pic;
   void f( Obj *o, Int32 n );
};
"""
    b, s = gen(classes + """
void Obj::f( Obj *o, Int32 n )
{
   if( n )
      ( (Owner *) o )->image->clear();
   owner->image->clear();
   pic->clear();
   o->owner->image->clear( g( n ) );
}
""", ["readlocal"])
    check("readlocal: a call's object through a cast in an unbraced arm, named and braced (an anonymous union's member)",
          has(b, "if( n ) { Image *image = ( (Owner *) o )->image; image->clear(); }"))
    check("readlocal: a call's object in a block", has(b, "Image *image = owner->image; image->clear();"))
    check("readlocal: a call on a bare pointer is not renamed", not has(b, "Image *pic = pic;"))
    check("readlocal: a call's object with a call among the arguments refused",
          not has(b, "image = o->owner->image;") and refused(s, "readlocal", "a call's object: another call"))
    b, s = gen("""
struct Node { Int32 k; };
Node *findChild( Node *n );
Node *other( Node *a, Node *b );
Node *next( Node *n, Int32 k );
void f( Node *target, Node *q, Int32 k )
{
   if( k )
      target = (Node *) findChild( target );
   q = findChild( q );
   q = other( q, findChild( target ) );
   q = next( target, k );
}
""", ["resultlocal"])
    check("resultlocal: a call's result through a cast, assigned to its argument, braced in an arm",
          has(b, "if( k ) { Node *child = (Node *) findChild( target ); target = child; }"))
    check("resultlocal: no cast, in a block", has(b, "Node *child = findChild( q ); q = child;"))
    check("resultlocal: another call in the statement refused",
          not has(b, "child = other(") and refused(s, "resultlocal", "another call"))
    check("resultlocal: the variable not among the arguments: nothing", not has(b, "= next( target, k ); q ="))
    b, s = gen(classes + """
void Obj::f( Obj *o, Int32 n )
{
   owner->flags.active = ( n == 0 );
   owner->flags.on = !n;
   owner->flags.count = n > 2 ? 1 : 0;
   owner->flags.active = ( g( n ) == 0 );
   owner->flags.count = n + 1;
}
""", ["fieldlocal"])
    check("fieldlocal: a comparison stored to a UInt8 field: UInt8 and bool locals",
          has(b, "UInt8 active = ( n == 0 ); owner->flags.active = active;")
          and has(b, "bool active = ( n == 0 ); owner->flags.active = active;"))
    check("fieldlocal: a negation stored to a bool field", has(b, "bool on = !n; owner->flags.on = on;")
          and has(b, "UInt8 on = !n;"))
    check("fieldlocal: ?: of 1 and 0 to an Int32 field: Int32 only",
          has(b, "Int32 count = n > 2 ? 1 : 0; owner->flags.count = count;") and not has(b, "UInt8 count"))
    check("fieldlocal: a call in the value refused; arithmetic not taken",
          refused(s, "fieldlocal", "a call") and not has(b, "count = n + 1; owner"))
    from ssm import config
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for rev, path, name, kind, want in (
            ("d6e22d9^", "src/game/code/ssWeaponArray.cpp", "WeaponArray::applyWeaponLoadout", "readlocal",
             "{ VehicleRenderImage *clientRenderImage = ( (Vehicle *) o2 )->clientRenderImage; "
             "clientRenderImage->clearMaterialOverrideActive();"),
            ("1cdddd8^", "src/game/code/ssVehicleModule.cpp", "Vehicle::setTrackedTarget", "resultlocal",
             "{ SimObject *child = (SimObject *) ssFindHighestPriorityChild( target ); target = child;"),
            ("ece5a97^", "src/game/code/ssSquadCommand.cpp", "Vehicle::OrderGuard::execute", "fieldlocal",
             "UInt8 active = ( group == 0 ); owner->taskController->flags.active = active;")):
        try:
            old = subprocess.run(["git", "show", "%s:%s" % (rev, path)], cwd=root, capture_output=True, text=True,
                                 check=True).stdout
        except (subprocess.CalledProcessError, OSError):
            print("skip: no git history for %s" % rev)
            continue
        it = [i for i in units.items(old) if i.kind == "func" and i.name and i.name.endswith(name.split("::")[-1])
              and name.split("::")[-2] in i.name][0]
        vs, skip, dup = shapes.generate(old, it.core[0], it.core[1], [kind], 1, config.Config())
        check("%s: %s's pre-fix text (%s) gives the form it matched from" % (kind, name, rev),
              any(" ".join(want.split()) in " ".join(shapes.apply_edits(old, v[3]).split()) for v in vs))


def section_folding_kinds():
    """calllocal, floatrecip, floatassoc, decrcmpunsafe and structcopy's corners and set() stores (the folding research,
    reference/BCC32-ALLOCATOR.md "Expression folding"): positives, refusals, and the pre-fix texts they matched from."""
    classes = """
class Font { public: Int32 getStrWidth( const char *s ); Int32 &getRef(); };
template <class T> class Resource { public: T *operator->(); };
class Obj { public: Font *font; Resource<Font> handle; Int32 n; void f( char *buf, Int32 k ); };
"""
    b, s = gen(classes + """
void Obj::f( char *buf, Int32 k )
{
   Int32 i;
   for( i = strlen( buf ) - 1; i >= 0; i-- )
      g( buf[ i ] );
   n += ( k - font->getStrWidth( buf ) ) >> 1;
   n = handle->getStrWidth( buf ) + 2;
   n = font->getStrWidth( buf ) - g( k );
   n = font->getRef() + 1;
   n = other( buf ) + 1;
   k = font->getStrWidth( buf );
}
""", ["calllocal"])
    check("calllocal: a for's start from strlen, named length, typed Int32",
          has(b, "Int32 i; Int32 length = strlen( buf ); for( i = length - 1; i >= 0; i-- )"))
    check("calllocal: and with the bare declaration taken into the for (drawHeaderCell's form)",
          has(b, "Int32 length = strlen( buf ); for( Int32 i = length - 1; i >= 0; i-- )"))
    check("calllocal: a member call inside a compound assignment, typed from its declaration (drawWrappedText's form)",
          has(b, "Int32 width = font->getStrWidth( buf ); n += ( k - width ) >> 1;"))
    check("calllocal: through a Resource<T> handle", has(b, "Int32 width = handle->getStrWidth( buf ); n = width + 2;"))
    check("calllocal: another call in the statement refused",
          not has(b, "n = width - g( k );") and refused(s, "calllocal", "another call"))
    check("calllocal: a reference result refused", refused(s, "calllocal", "reference"))
    check("calllocal: a callee not in view refused", refused(s, "calllocal", "not in view"))
    check("calllocal: a call not in arithmetic untouched", not has(b, "k = width;"))
    b, s = gen(classes + """
void Obj::f( char *buf, Int32 k )
{
   Int32 length = 0;
   n = strlen( buf ) - 1;
}
""", ["calllocal"])
    check("calllocal: the name taken refused", not b and refused(s, "calllocal", "clash"))

    b, s = gen("""
void f( float x, Int32 n, float *p, Int32 m )
{
   float a = x / 180.0f;
   float b = x / 180.0;
   float c = x * ( 1.0f / 180.0f );
   float d = x * 3.14159f * 2.0f;
   float e = x * ( 3.14159f * 2.0f );
   float h = p[ m++ ] / 3.0f;
   float u = x / 2.0f;
   Int32 k = n / 4;
}
""", ["floatrecip", "floatassoc"])
    check("floatrecip: x / K -> x * ( 1.0f / K ), and ( 1.0 / K ) for a double K",
          has(b, "float a = x * ( 1.0f / 180.0f );") and has(b, "float b = x * ( 1.0 / 180.0 );"))
    check("floatrecip: and back", has(b, "float c = x / 180.0f;"))
    check("floatrecip: a power of two (exact reciprocal), a side effect, an integer: nothing",
          not has(b, "float u = x * (") and not has(b, "p[ m++ ] * (") and not has(b, "Int32 k = n *")
          and refused(s, "floatrecip", "power of two") and refused(s, "floatrecip", "side effect"))
    check("floatassoc: x * a * b -> x * ( a * b ), and back",
          has(b, "float d = x * ( 3.14159f * 2.0f );") and has(b, "float e = x * 3.14159f * 2.0f;"))
    b, s = gen("""
void f( Int32 n, float x, Int32 *p, Int32 m )
{
   if( n < 1 )
      g();
   if( n > 0 )
      g();
   if( n - 1 < 0 )
      g();
   if( p[ m++ ] < 1 )
      g();
   if( x < 1 )
      g();
}
""", ["decrcmpunsafe"])
    check("decrcmpunsafe: n < 1 -> n - 1 < 0; n > 0 -> n - 1 >= 0; and back",
          has(b, "if( n - 1 < 0 )") and has(b, "if( n - 1 >= 0 )") and has(b, "if( n < 1 )"))
    check("decrcmpunsafe: a side effect or a float refused", not has(b, "m++ ] - 1") and not has(b, "x - 1")
          and refused(s, "decrcmpunsafe", "not a pure integer"))
    check("decrcmpunsafe: in UNSAFE, not in DEFAULT", "decrcmpunsafe" in shapes.UNSAFE and "decrcmpunsafe" not in shapes.DEFAULT)

    b, s = gen("""
class Point2I { public: Int32 x; Int32 y; void set( Int32 a, Int32 b ); };
class RectI { public: Point2I upperL; Point2I lowerR; Int32 &left(); Int32 &top(); Int32 &right(); Int32 &bottom(); };
void f( RectI &r, Point2I &q, Int32 w )
{
   q.set( r.right(), r.bottom() );
   q.set( r.left(), r.top() );
   q = r.lowerR;
   q.set( w + 1, w );
   q.y = r.top();
   q.x = r.right() - w;
   q.set( r.right(), r.top() );
}
""", ["structcopy"])
    check("structcopy: q.set( r.right(), r.bottom() ) -> q = r.lowerR; .left(), .top() -> r.upperL",
          has(b, "q = r.lowerR; q.set( r.left(), r.top() );") and has(b, "q.set( r.right(), r.bottom() ); q = r.upperL;"))
    check("structcopy: q = r.lowerR -> q.set( r.right(), r.bottom() )",
          has(b, "q.set( r.left(), r.top() ); q.set( r.right(), r.bottom() ); q.set( w + 1, w );"))
    check("structcopy: p.set( a, b ) -> both orders of the two stores",
          has(b, "q.x = w + 1; q.y = w;") and has(b, "q.y = w; q.x = w + 1;"))
    check("structcopy: p.y = A; p.x = B; (calls in the values) -> p.set( B, A ) (onRender's form)",
          has(b, "q.set( r.right() - w, r.top() );"))
    check("structcopy: a mixed corner is no corner; set() with calls not split",
          not has(b, "= r.lowerR; q = r.lowerR;") and refused(s, "structcopy", "an argument has side effects"))
    b, s = gen("""
class Point2I { public: Int32 x; Int32 y; void set( Int32 a, Int32 b ); };
void f( Point2I &q, Int32 w )
{
   q.x = g( w );
   q.y = h( w );
}
""", ["structcopy"])
    check("structcopy: x-then-y stores with calls not joined (set() evaluates right to left)",
          not has(b, "q.set(") and refused(s, "structcopy", "a value has side effects"))

    from ssm import config
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for rev, path, name, kind, want in (
            ("d242bcc^", "src/engine/SimGui/code/simGuiFancyList.cpp", "GuiFancyList::drawHeaderCell", "calllocal",
             "Int32 length = strlen(buf); for (Int32 i = length - 1; i >= 0; i--)"),
            ("ce664d0^", "src/engine/SimGui/code/ssGuiButton.cpp", "GuiButton::drawWrappedText", "calllocal",
             "Int32 width = m_wrappedTextFont->getStrWidth(line); textAt.x += (extent.x - width) >> 1;"),
            ("1836004^", "src/engine/SimGui/code/ssGuiComboBox.cpp", "GuiComboPopUp::onRender", "structcopy",
             "q3 = r.lowerR;"),
            ("1836004^", "src/engine/SimGui/code/ssGuiComboBox.cpp", "GuiComboPopUp::onRender", "structcopy",
             "p1.set( r.right() - m_bitmap->width + 1, r.top() );")):
        try:
            old = subprocess.run(["git", "show", "%s:%s" % (rev, path)], cwd=root, capture_output=True, text=True,
                                 check=True).stdout
        except (subprocess.CalledProcessError, OSError):
            print("skip: no git history for %s" % rev)
            continue
        it = [i for i in units.items(old) if i.kind == "func" and i.name and i.name.endswith(name.split("::")[-1])
              and name.split("::")[-2] in i.name][0]
        vs, skip, dup = shapes.generate(old, it.core[0], it.core[1], [kind], 1, config.Config())
        check("%s: %s's pre-fix text (%s) gives `%s`" % (kind, name, rev, want[:40]),
              any(" ".join(want.split()) in " ".join(shapes.apply_edits(old, v[3]).split()) for v in vs))


def section_cut_round_kinds():
    """splitcounter (WaitRoomDelegate::load 1006 -> 1011), structcopy with a cast inside an argument (all four value
    classes), and the walking pointer's dereference parenthesised before a postfix operator."""
    b, s = gen("""
struct Obj { void setFont( Int32 ); };
void f( Obj **m_text, Int32 *a, Int32 n )
{
   if( n == 0 )
      return;

   int i;
   g( 0 );
   for( i = 0; i < 9; i++ )
   {
      m_text[ i ]->setFont( 0 );
   }

   h( 1 );
   for( i = 0; i < n; i++ )
      a[ i ] = i;
   for( i = 0; i < n; i++ )
      a[ i ] += i;
}
""", ["splitcounter"])
    check("splitcounter: the first loop's own counter, `int i;` moved to just after it",
          has(b, "g( 0 ); for( int i = 0; i < 9; i++ ) { m_text[ i ]->setFont( 0 ); } int i; h( 1 ); for( i = 0; i < n; i++ )"))
    check("splitcounter: a later loop's own counter, the declaration kept",
          has(b, "int i; g( 0 ); for( i = 0; i < 9; i++ )", "h( 1 ); for( int i = 0; i < n; i++ ) a[ i ] = i; for( i = 0;"))
    check("splitcounter: the last loop too", has(b, "a[ i ] = i; for( int i = 0; i < n; i++ ) a[ i ] += i;"))
    b, s = gen("""
void f( Int32 *a, Int32 n )
{
   int i;
   for( i = 0; i < n; i++ )
      a[ i ] = i;
   g( i );
   for( i = 0; i < n; i++ )
      a[ i ] = 0;
}
""", ["splitcounter"])
    check("splitcounter: refused where the counter is read after the loop before it is assigned",
          not has(b, "for( int i = 0; i < n; i++ ) a[ i ] = i;") and refused(s, "splitcounter", "read after the loop"))
    b, s = gen("""
void f( Int32 *a, Int32 n )
{
   int i;
   i = n;
   for( i = 0; i < n; i++ )
      a[ i ] = i;
   for( i = 0; i < n; i++ )
      a[ i ] = 0;
}
""", ["splitcounter"])
    check("splitcounter: refused where the counter is used before the first loop",
          not has(b, "for( int i = 0; i < n; i++ ) a[ i ] = i; int i;") and refused(s, "splitcounter", "between its declaration"))
    b, s = gen("""
void f( Int32 *a, Int32 n )
{
   int i;
   while( n-- )
   {
      for( i = 0; i < n; i++ )
         a[ i ] = i;
      g( i );
      i = 0;
   }
}
""", ["splitcounter"])
    check("splitcounter: refused inside a loop that uses the counter", not b)
    # structcopy: `d = T( args )` with a cast and a call inside the arguments, for each value class
    b, s = gen("""
class Point2I { public: Int32 x, y; Point2I(); Point2I( Int32, Int32 ); Point2I &set( Int32, Int32 ); };
class Point2F { public: float x, y; Point2F(); Point2F( float, float ); Point2F &set( float, float ); };
class Point3F { public: float x, y, z; Point3F(); Point3F( float, float, float ); Point3F &set( float, float, float ); };
class RectI { public: Point2I upperL, lowerR; RectI(); RectI( Int32, Int32, Int32, Int32 ); void set( Int32, Int32, Int32, Int32 ); };
struct Ctl { Point2I extent; Int32 getHeight(); };
struct Fmt : Ctl { Int32 h; };
void f( Ctl *ctl, float a, float b )
{
   Point2I e;
   Point2F p;
   Point3F q;
   RectI r;
   e = Point2I( ctl->extent.x, ( (Fmt *) ctl )->getHeight() );
   p = Point2F( a * 2.0f, ( (Fmt *) ctl )->h + b );
   q = Point3F( a, b, (float) ( (Fmt *) ctl )->h );
   r = RectI( ctl->extent.x, 0, ( (Fmt *) ctl )->getHeight(), g( a, b ) );
   use( e, p, q, r );
}
""", ["structcopy"])
    check("structcopy: `newExtent = Point2I( a, ( (T *) c )->getHeight() )` -> `.set( .. )` (GuiPilotSummaryCtrl::load)",
          has(b, "e.set( ctl->extent.x, ( (Fmt *) ctl )->getHeight() );"))
    check("structcopy: Point2F, Point3F and RectI's four arguments with casts and calls inside",
          has(b, "p.set( a * 2.0f, ( (Fmt *) ctl )->h + b );") and has(b, "q.set( a, b, (float) ( (Fmt *) ctl )->h );")
          and has(b, "r.set( ctl->extent.x, 0, ( (Fmt *) ctl )->getHeight(), g( a, b ) );"))
    # indexwalk and pointerwalk: an element followed by -> . [ ( is the pointer's dereference in parentheses
    b, s = gen("""
struct Obj { Int32 v; void setFont( Int32 ); };
void f( Obj **m_text, Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
   {
      m_text[ i ]->setFont( 0 );
      m_text[ i ]->v = 1;
   }
}
""", ["indexwalk", "pointerwalk"])
    check("indexwalk: `( *m_textPtr )->setFont( .. )`, never `*m_textPtr->setFont( .. )` (WaitRoomDelegate::load)",
          has(b, "i++, m_textPtr++", "( *m_textPtr )->setFont( 0 ); ( *m_textPtr )->v = 1;")
          and not has(b, "*m_textPtr->"))
    check("pointerwalk: the same", has(b, "( *m_textPtr )->setFont( 0 ); ( *m_textPtr )->v = 1; m_textPtr++;"))
    # readlocal of an element of a const array of pointers keeps the const (buildMapObjectList's failed compile)
    b, s = gen("""
struct Obj;
struct Mgr { Obj *findObject( const char * ); };
void f( Mgr *mgr, Int32 i )
{
   static const char *sNames[ 4 ] = { "a", "b", "c", "d" };
   Obj *found = mgr->findObject( sNames[ i ] );
   g( found );
}
""", ["readlocal"])
    check("readlocal: an element of `static const char *names[ 4 ]` is named `const char *`",
          has(b, "const char *names = sNames[ i ];") and not any("   char *names" in x for x in b))


def section_namedtemp_group():
    """namedtemp over a whole call: every by-value argument the statements before it build, made temporaries together
    (GuiPilotSummaryCtrl::load on 0ebea6c^), and every constructor temporary of one call named together."""
    cls = """
class Control
{
public:
   Point2I position;
   Point2I extent;
   virtual void resize( const Point2I &newPosition, const Point2I &newExtent );
};
class TextWrap : public Control
{
public:
   Int32 getMinYExtent();
};
"""
    b, s = gen(cls + """
void f( TextWrap *wrap, Int32 y )
{
   Point2I newExtent;
   newExtent = Point2I( wrap->extent.x, wrap->getMinYExtent() + 5 );
   Point2I newPosition( wrap->position.x, y );
   wrap->resize( newPosition, newExtent );
   y = wrap->getMinYExtent() + wrap->position.y + 5;
   newExtent = Point2I( 1, y );
   wrap->resize( wrap->position, newExtent );
}
""", ["namedtemp"])
    check("namedtemp group: an assigned local dead after the call and a once-used local, both built in the call",
          has(b, "Point2I newExtent; wrap->resize( Point2I( wrap->position.x, y ), Point2I( wrap->extent.x, "
                 "wrap->getMinYExtent() + 5 ) ); y = wrap->getMinYExtent()"))
    b, s = gen(cls + """
void f( TextWrap *wrap, Int32 y )
{
   Point2I newExtent;
   Point2I newPosition( wrap->position.x, y );
   newExtent = Point2I( wrap->extent.x, wrap->getMinYExtent() + 5 );
   wrap->resize( newPosition, newExtent );
   newExtent.set( 1, y );
}
""", ["namedtemp"])
    check("namedtemp group: refused when in place the call would run before a read it followed",
          not any("Point2I( wrap->position.x, y ), Point2I(" in " ".join(x.split()) for x in b)
          and refused(s, "namedtemp", "another order around a call"))
    b, s = gen(cls + """
void f( TextWrap *wrap, Int32 y )
{
   Point2I newExtent;
   newExtent = Point2I( wrap->extent.x, 5 );
   Point2I newPosition( wrap->position.x, y );
   wrap->resize( newPosition, newExtent );
   g( newExtent.x );
}
""", ["namedtemp"])
    check("namedtemp group: not when the assigned local is read again after the call",
          not any("Point2I( wrap->position.x, y ), Point2I(" in " ".join(x.split()) for x in b))
    b, s = gen(cls + """
void f( TextWrap *wrap, Int32 y )
{
   wrap->resize( Point2I( wrap->position.x, y ), Point2I( wrap->extent.x, 5 ) );
   g( 1 );
}
""", ["namedtemp"])
    check("namedtemp group: every constructor temporary of a call named together",
          has(b, "Point2I newPosition( wrap->position.x, y ); Point2I newExtent( wrap->extent.x, 5 ); "
                 "wrap->resize( newPosition, newExtent );"))


def section_scope_kinds():
    """forscope: the for-init declaration hoisted out of the header (no scope labels), with a fresh name when the
    counter's name is declared again (WaitRoomDelegate::load matched so), and back."""
    b, s = gen("""
void f( Obj *o )
{
   for( int i = 0; i < 9; i++ )
      o->t[ i ] = g( i );
   int i;
   for( i = 0; i < 3; i++ )
      g( i );
}
""", ["forscope"])
    check("forscope: the counter hoisted under a fresh name when the function declares it again",
          has(b, "int j; for( j = 0; j < 9; j++ ) o->t[ j ] = g( j ); int i;"))
    b, s = gen("""
void f( Obj *o )
{
   for( Int32 k = 0; k < 9; k++ )
      g( k );
}
""", ["forscope"])
    check("forscope: the counter hoisted under its own name", has(b, "Int32 k; for( k = 0; k < 9; k++ ) g( k );"))
    b, s = gen("""
void f( Obj *o )
{
   g( 1 );
   Int32 k;
   for( k = 0; k < 9; k++ )
      g( k );
}
""", ["forscope"])
    check("forscope: and back", has(b, "g( 1 ); for( Int32 k = 0; k < 9; k++ ) g( k );"))
    b, s = gen("""
void f( Obj *o )
{
   Int32 k;
   for( k = 0; k < 9; k++ )
      g( k );
   g( k );
}
""", ["forscope"])
    check("forscope: not back when the counter is read after the loop", refused(s, "forscope", "outside the loop"))


ITER = """
class SimObject;
template <class T> class Vector
{
public:
   typedef T* iterator;
   ~Vector();
};
template <class T> class VectorPtr : public Vector<void *>
{
public:
   typedef T* iterator;
};
class SimObjectList : public VectorPtr<SimObject *>
{
};
class SimSet
{
public:
   typedef SimObjectList::iterator iterator;
   SimObjectList objectList;
   iterator begin();
   iterator end();
};
class MHashMap
{
public:
   class iterator { public: iterator(); };
   iterator begin();
};
struct Plain { Int32 a; float b; };
class Owner { public: Vector<Int32> list; };
"""


def _function_text(text, name):
    it = [i for i in units.items(text) if i.kind == "func" and i.name == name][0]
    lines = text.split("\n")[it.core[0] - 1:it.core[1]]
    return " ".join("\n".join(l.split("//")[0] for l in lines).split())


def section_scope_label_kinds():
    """unwrapblock, wrapblock, bodydecl, forscope's lists and iterators, movetouse's declaring form: the scope labels
    of a declaring block (reference/BCC32-ALLOCATOR.md, "Scope labels"); and the two functions that matched by hand
    from it, generated from their texts before (25d7316f)."""
    b, s = gen("""
void f( GFXSurface *sfc, RectI &box )
{
   g( 1 );
   {
      Point2I from( box.upperL.x, box.upperL.y );
      Point2I to( box.lowerR.x, box.upperL.y );
      sfc->drawLine2d( &from, &to, 2 );
   }
   g( 2 );
   {
      Point2I from( box.upperL.x, box.lowerR.y );
      Point2I to( box.lowerR.x, box.lowerR.y );
      sfc->drawLine2d( &from, &to, 2 );
   }
}
""", ["unwrapblock"])
    check("unwrapblock: one block into the enclosing scope",
          has(b, "g( 1 ); Point2I from( box.upperL.x, box.upperL.y ); Point2I to( box.lowerR.x, box.upperL.y ); "
                 "sfc->drawLine2d( &from, &to, 2 ); g( 2 ); {"))
    check("unwrapblock: every block, the later pair renamed (the tool's names)",
          has(b, "sfc->drawLine2d( &from, &to, 2 ); g( 2 ); Point2I from2( box.upperL.x, box.lowerR.y ); "
                 "Point2I to2( box.lowerR.x, box.lowerR.y ); sfc->drawLine2d( &from2, &to2, 2 ); }"))
    b, s = gen("""
void f( Int32 x )
{
   {
      Int32 y = x + 1;
      g( y );
   }
   Int32 y = 4;
   g( y );
}
""", ["unwrapblock"])
    check("unwrapblock: a later declaration of the name in the enclosing scope renamed instead",
          has(b, "Int32 y = x + 1; g( y ); Int32 y2 = 4; g( y2 ); }"))
    b, s = gen("""
void f( Int32 x )
{
   {
      Int32 extent = x + 1;
      g( extent );
   }
   g( extent );
}
""", ["unwrapblock"])
    check("unwrapblock: a name a later statement uses for something else (a member): the block's renamed",
          has(b, "Int32 extent2 = x + 1; g( extent2 ); g( extent ); }"))
    b, s = gen(ITER + """
void f( Int32 x )
{
   {
      Owner o;
      g( o );
   }
   {
      Plain p;
      g( p );
   }
   switch( x )
   {
      case 1:
      {
         Int32 y = 2;
         g( y );
      }
   }
}
""", ["unwrapblock"])
    check("unwrapblock: refused for a class with a destructor (a member's: Vector)",
          refused(s, "unwrapblock", "has a destructor") and has(b, "Plain p; g( p ); switch"))
    check("unwrapblock: refused directly in a switch", refused(s, "unwrapblock", "directly in a switch"))

    b, s = gen("""
void f( GFXSurface *sfc, RectI &box )
{
   g( 1 );
   Point2I from( box.upperL.x, box.upperL.y );
   Point2I to( box.lowerR.x, box.upperL.y );
   sfc->drawLine2d( &from, &to, 2 );
   g( 2 );
   Int32 n = 3;
   g( n );
   g( from.x );
}
""", ["wrapblock"])
    check("wrapblock: declarations and the statements to their last use in a bare block",
          has(b, "g( 2 ); { Int32 n = 3; g( n ); } g( from.x ); }") and
          not has(b, "{ Point2I from( box.upperL.x, box.upperL.y ); Point2I to( box.lowerR.x, box.upperL.y ); "
                     "sfc->drawLine2d( &from, &to, 2 ); } g( 2 );"))
    check("wrapblock: up to the last use (from read again at the end: to the end, the whole body: none)",
          has(b, "{ Point2I to( box.lowerR.x, box.upperL.y ); sfc->drawLine2d( &from, &to, 2 ); } g( 2 );"))

    b, s = gen("""
void f( Obj *o, Int32 n )
{
   Int32 k = 0;
   if( n > 2 )
   {
      Obj *p = o->next;
      Int32 w;
      w = p->w;
      g( p, w );
   }
   else
   {
      Obj *p = o->prev;
      g( p, k );
   }
}
""", ["bodydecl"])
    check("bodydecl: an if arm's declarations at the function's top, the initialiser in place (p renamed: the else arm "
          "declares it too)",
          has(b, "Int32 k = 0; Obj *p2; Int32 w; if( n > 2 ) { p2 = o->next; w = p2->w; g( p2, w ); } else { Obj *p = o->prev;"))
    check("bodydecl: the else arm's, renamed where the name is declared again",
          has(b, "Int32 k = 0; Obj *p2; if( n > 2 ) { Obj *p = o->next;", "else { p2 = o->prev; g( p2, k ); }"))
    check("bodydecl: every body at once (one keeps its name, the other renamed)",
          has(b, "Int32 k = 0; Obj *p; Int32 w; Obj *p2; if( n > 2 ) { p = o->next; w = p->w;", "else { p2 = o->prev;"))
    check("bodydecl: every body at once, a name of one type declared once for both bodies",
          has(b, "Int32 k = 0; Obj *p; Int32 w; if( n > 2 ) { p = o->next; w = p->w;", "else { p = o->prev; g( p, k ); }"))
    # GuiFancyList::columnAtPoint (f573dd8d): both loops' `toRight`, `toLeft` declared once at the top AND each pair's
    # assignments in the other order; neither alone changes the object, so the climb needed the two as one variant
    b, s = gen("""
bool f( Int32 *w, Int32 n, Int32 px, bool *near )
{
   Int32 x = 0;
   Int32 right;
   for( Int32 c = 0; c < n; c++ )
   {
      right = w[ c ] + x;
      if( right > px )
      {
         Int32 toRight = right - px;
         Int32 toLeft = px - x;
         if( toLeft < 4 || toRight < 4 )
            *near = true;
         return true;
      }
      x = right;
   }
   for( Int32 c = 0; c < n; c++ )
   {
      right = w[ c ] + x;
      if( right > px )
      {
         Int32 toRight = right - px;
         Int32 toLeft = px - x;
         Int32 mid = toLeft + toRight;
         if( toLeft < 4 || mid < 4 )
            *near = true;
         return true;
      }
      x = right;
   }
   return false;
}
""", ["bodydecl"])
    check("bodydecl: shared and swapped (columnAtPoint): one declaration per name, each pair's assignments swapped",
          has(b, "Int32 right; Int32 toRight; Int32 toLeft; Int32 mid; for(",
              "{ toLeft = px - x; toRight = right - px; if( toLeft < 4 || toRight < 4 )",
              "{ toLeft = px - x; toRight = right - px; mid = toLeft + toRight; if( toLeft < 4 || mid < 4 )"))
    check("bodydecl: swapped: a pair whose second reads the first is kept in order (mid after toLeft)",
          not has(b, "mid = toLeft + toRight; toLeft = px - x;"))
    b, s = gen("""
void f( Obj *o, Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
   {
      Point2I q( i, n );
      g( q );
   }
}
""", ["bodydecl"])
    check("bodydecl: refused for a class-typed declaration", refused(s, "bodydecl", "no scalar or pointer") and not b)
    b, s = gen("""
void f( Obj *o, Int32 n )
{
   Obj *p;
   g( n );
   if( n > 2 )
   {
      g( 1 );
      p = o->next;
      g( p );
   }
}
""", ["movetouse"])
    check("movetouse: `T x;` used only in one body, assigned first there -> declared at that assignment",
          has(b, "g( n ); if( n > 2 ) { g( 1 ); Obj *p = o->next; g( p ); }"))
    b, s = gen("""
void f( Obj *o, Int32 n )
{
   Obj *p;
   if( n > 2 )
   {
      g( p );
      p = o->next;
   }
}
""", ["bodydecl"])
    check("bodydecl reverse: not where the body reads before it assigns",
          refused(s, "bodydecl", "not `x = e;`") and not has(b, "Obj *p = o->next;"))

    b, s = gen(ITER + """
void f( SimSet *set, MHashMap *m, Obj *a, Obj *b )
{
   for( SimSet::iterator itr = set->begin(); itr != set->end(); itr++ )
      g( *itr );
   for( Obj *p = a, *q = b; p != q; p = p->next )
      g( p );
   for( MHashMap::iterator j = m->begin(); j; j++ )
      g( 1 );
}
""", ["forscope"])
    check("forscope: a SimSet iterator (a pointer through SimObjectList's VectorPtr) hoisted",
          has(b, "SimSet::iterator itr; for( itr = set->begin(); itr != set->end(); itr++ )"))
    check("forscope: two declarators -> one declaration and a comma expression",
          has(b, "Obj *p, *q; for( p = a, q = b; p != q; p = p->next )"))
    check("forscope: a nested iterator class is refused", refused(s, "forscope", "a class type in the for header"))

    # the two functions that matched by hand, from their texts before (the edits of 0b13641a and 872e3ef4)
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    for path, name, after, renames in (
            ("src/game/code/ssMissionLoco.cpp", "Herc::locoTestImage", "0b13641a", {}),
            ("src/game/code/ssGuiEncyEntry.cpp", "GuiEncyEntry::drawControlBorderBox", "872e3ef4",
             {"bottomFrom": "from2", "bottomTo": "to2"})):
        r0 = subprocess.run(["git", "show", "25d7316f:" + path], cwd=root, capture_output=True, text=True)
        r1 = subprocess.run(["git", "show", "%s:%s" % (after, path)], cwd=root, capture_output=True, text=True)
        if r0.returncode or r1.returncode:
            print("skip %s: %s" % (name, (r0.stderr or r1.stderr).strip()))
            continue
        want = _function_text(r1.stdout, name)
        for x, y in renames.items():
            want = want.replace(x, y)
        text = r0.stdout
        it = [i for i in units.items(text) if i.kind == "func" and i.name == name][0]
        # the headers (ssm.json's src) show CollisionSurface: no destructor
        vs, skip, dup = shapes.generate(text, it.core[0], it.core[1], ["unwrapblock"], cfg=Config(os.path.join(root, "ssm.json")))
        got = [_function_text(shapes.apply_edits(text, v[3]), name) for v in vs]
        check("real: %s on 25d7316f: unwrapblock writes the text that matched (%s)" % (name, after), want in got)


def section_declmove():
    """declmove (2026-12-02): one declaration of a run moved to each other place; a list split into its declarators;
    the refusals; the bound past 8; and GuiCompList::loadPlaceholderSlotBitmaps' declarations before ac5d9d09 composed
    by three single moves into the order that matched (generated text, no compile)."""
    b, s = gen("""
void f( Int32 n )
{
   const char *a = 0, *b = 0;   // pair
   Int32 c = 0;
   Int32 d = g( n );
   Int32 e = d + 1;
   Int32 h = k( n );
   g( a, b, c, d, e, h );
   {
      Int32 x = 1, y = 2;
      Int32 z = 3;
      g( x, y, z );
   }
}
""", ["declmove"])
    check("declmove: one declarator of a list moved, the others kept as written",
          has(b, "const char *b = 0; // pair Int32 c = 0; const char *a = 0; Int32 d = g( n );"))
    check("declmove: a list moved whole keeps its line and comment",
          has(b, "Int32 c = 0; const char *a = 0, *b = 0; // pair Int32 d = g( n );"))
    check("declmove: a nested block's run of three declarators", has(b, "Int32 y = 2; Int32 z = 3; Int32 x = 1; g( x, y, z );"))
    check("declmove: not across a declaration whose initialiser reads it",
          not has(b, "Int32 e = d + 1; Int32 d = g( n );") and refused(s, "declmove", "reads the other"))
    check("declmove: two calls keep their order",
          not has(b, "Int32 h = k( n ); Int32 d = g( n );") and refused(s, "declmove", "both initialisers call"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 a = 0;
   Point3F p( 1.0f, 2.0f, 3.0f );
   Int32 c = 0;
   g( a, p, c );
}
""", ["declmove"])
    check("declmove: not across an object with a constructor",
          not has(b, "Int32 c = 0; Int32 a = 0;") and not has(b, "Point3F p( 1.0f, 2.0f, 3.0f ); Int32 a = 0;")
          and refused(s, "declmove", "constructor"))
    big = "void f( Int32 n )\n{\n" + "".join("   Int32 v%d = %d;\n" % (k, k) for k in range(12)) + \
        "   g( " + ", ".join("v%d" % k for k in range(12)) + " );\n}\n"
    text = big.strip("\n") + "\n"
    it = [i for i in units.items(text) if i.kind == "func"][-1]
    vs, _, _ = shapes.generate(text, it.core[0], it.core[1], ["declmove"])
    labels = [v[2] for v in vs]
    check("declmove: a run of 12: by up to 4 places, to the ends, beside one of its type (all Int32 here: every place)",
          "move declaration v0 after v4 (+4)" in labels and "move declaration v0 to the run's end (+11)" in labels
          and "move declaration v11 to the run's start (-11)" in labels)
    vs2, _, _ = shapes.generate(text.replace("Int32 v6 ", "float v6 ").replace("Int32 v7 ", "float v7 "),
                                it.core[0], it.core[1], ["declmove"])
    l2 = [v[2] for v in vs2]
    check("declmove: past 8 a float is moved beside the other float, not 7 places among the Int32s",
          "move declaration v6 after v7 (+1)" in l2 and "move declaration v6 after v1 (-4)" in l2
          and not any(x.startswith("move declaration v6 after v0 ") for x in l2)
          and "move declaration v6 to the run's start (-6)" in l2)


def section_getteruse():
    """getteruse (2026-12-15): a getter local's first use, opening the next statement, through the getter again
    (LightMapHACKDL, 1.004); the refusals."""
    cls = """
class Cache { public: void refresh( Int32 ); bool set( Int32 ); };
class Surface
{
   Cache *cache;
public:
   Cache *getCache() { return cache; }
   Cache *findCache();
};
"""
    b, s = gen(cls + """
void f( Surface *surface, Int32 unit )
{
   Cache *c = surface->getCache();

   c->refresh( unit );
   if( c->set( unit ) == false )
      g();
}
""", ["getteruse"])
    check("getteruse: the first use through the getter again, the local kept",
          len(b) == 1 and has(b, "Cache *c = surface->getCache(); surface->getCache()->refresh( unit ); "
                                 "if( c->set( unit ) == false )"))
    b, s = gen(cls + """
void f( Surface *surface, Int32 unit )
{
   Cache *c = surface->getCache();
   if( c->set( unit ) == false )
      c->refresh( unit );
}
""", ["getteruse"])
    check("getteruse: the first use opening an if's condition",
          has(b, "if( surface->getCache()->set( unit ) == false ) c->refresh( unit );"))
    b, s = gen(cls + """
void f( Surface *surface, Int32 unit )
{
   Cache *c = surface->findCache();
   c->refresh( unit );
   c->set( unit );
}
""", ["getteruse"])
    check("getteruse: a getter that is no plain inline member read: refused",
          not b and refused(s, "getteruse", "not a plain inline"))
    b, s = gen(cls + """
void f( Surface *surface, Int32 unit )
{
   Cache *c = surface->getCache();
   g( unit );
   c->refresh( unit );
   c->set( unit );
}
""", ["getteruse"])
    check("getteruse: a statement between the declaration and the first use: refused",
          not b and refused(s, "getteruse", "does not open the next statement"))
    b, s = gen(cls + """
void f( Surface *surface, Int32 unit )
{
   Cache *c = surface->getCache();
   c->refresh( unit );
}
""", ["getteruse"])
    check("getteruse: a local used once is onceuse's: nothing", not b)


def section_deaddef():
    """deaddef (2026-12-15): a parameter read once more by a definition nothing reads, before each of the
    statements after its last read (ITRLightMapManager::repack, 1.004); the refusal."""
    b, s = gen("""
void f( Int32 first, Int32 last, Node *list )
{
   for( Int32 i = first; i <= last; i++ )
      g( i );
   h( list );
   g( 0 );
   g( 1 );
   g( 2 );
}
""", ["deaddef"])
    check("deaddef: the definition before the statement after the last read",
          has(b, "g( i ); Int32 unused = first; h( list ); g( 0 );"))
    check("deaddef: and before the two after that, no further",
          has(b, "h( list ); Int32 unused = first; g( 0 );") and has(b, "g( 0 ); Int32 unused = first; g( 1 );")
          and not has(b, "g( 1 ); Int32 unused = first;"))
    check("deaddef: a pointer parameter", has(b, "h( list ); Node *unused = list; g( 0 );"))
    b, s = gen("""
void f( Int32 first, Int32 unused )
{
   g( unused );
   g( first );
}
""", ["deaddef"])
    check("deaddef: a taken name gives the next one", has(b, "g( unused ); Int32 unused2 = unused; g( first );"))
    check("deaddef: a last read in the function's last statement: refused",
          len(b) == 1 and refused(s, "deaddef", "last statement"))


def section_boolcmp():
    """boolcmp (2026-12-15): `!e` <-> `e == false`, a bool's `e` <-> `e == true`, per operand of the condition
    (TerrainRender::renderFullMip, HazeTriCache::emitFan, 1.004); what is left alone."""
    b, s = gen("""
typedef int Bool;
struct Cache { bool setTexture( int k ); Bool loaded(); int count(); };
void f( Cache *c, bool flag, int n )
{
   if( !c->setTexture( n ) )
      g( 1 );
   if( flag && n )
      g( 2 );
   if( flag == true )
      g( 3 );
   if( c->loaded() == false || !flag )
      g( 4 );
   if( n )
      g( 5 );
   if( c->loaded() )
      g( 6 );
   if( c->count() == true )
      g( 7 );
}
""", ["boolcmp"])
    check("boolcmp: a negated bool call as a comparison with false", has(b, "if( c->setTexture( n ) == false ) g( 1 );"))
    check("boolcmp: a bool operand of && compared with true", has(b, "if( flag == true && n ) g( 2 );"))
    check("boolcmp: `== true` on a bool taken off", has(b, "if( flag ) g( 3 );"))
    check("boolcmp: `== false` as a negation, one operand at a time",
          has(b, "if( !c->loaded() || !flag ) g( 4 );") and has(b, "if( c->loaded() == false || flag == false ) g( 4 );"))
    check("boolcmp: an int and a Bool are not compared with true",
          not has(b, "if( n == true )") and not has(b, "c->loaded() == true") and not has(b, "if( c->count() )"))
    check("boolcmp: the operand that is no bool is refused", refused(s, "boolcmp", "not a bool in view"))


def section_reread():
    """reread (2026-12-02): a local holding a member read -> the member read again at each use (Reactor::capacity,
    e96896eb); the refusals and the unsafe label; the capacity text before e96896eb generated into the match."""
    cls = """
struct Row { float base; Int32 n; };
class Owner
{
public:
   Row *type;
   Row *list[ 4 ];
   Int32 count;
   float f();
   float g( Int32 );
   void h();
};
"""
    b, s = gen(cls + """
float Owner::f()
{
   const Row *t;
   if( ( t = type ) != 0 )
   {
      Int32 k = t->n;
      return k + t->base;
   }
   return 0.0f;
}
""", ["reread", "rereadunsafe"])
    check("reread: the condition's local -> the member, the test kept both ways",
          has(b, "if( type != 0 ) { Int32 k = type->n; return k + type->base; }")
          and has(b, "if( type ) { Int32 k = type->n; return k + type->base; }")
          and not has(b, "const Row *t;"))
    check("reread: the read first in a +", has(b, "return type->base + k;"))
    b, s = gen(cls + """
float Owner::g( Int32 x )
{
   Row *r = list[ 2 ];
   Int32 c = r->n;
   g( c );
   return r->base * x;
}
""", ["reread", "rereadunsafe"])
    check("reread: a call between -> rereadunsafe only, labelled with the call",
          has(b, "Int32 c = list[ 2 ]->n; g( c ); return list[ 2 ]->base * x;"))
    def vsof(src, kinds):
        text = src.strip("\n") + "\n"
        it = [i for i in units.items(text) if i.kind == "func"][-1]
        return shapes.generate(text, it.core[0], it.core[1], kinds)[0]

    callsrc = cls + """
float Owner::g( Int32 x )
{
   Row *r = list[ 2 ];
   Int32 c = r->n;
   g( c );
   return r->base * x;
}
"""
    vs = vsof(callsrc, ["reread", "rereadunsafe"])
    check("reread: the unsafe variant's kind and label", vs and all(v[0] == "rereadunsafe" for v in vs)
          and all("[between: the call g( .. ) at L" in v[2] for v in vs))
    check("reread: not generated under the safe kind with a call between", not vsof(callsrc, ["reread"]))
    storesrc = cls + """
void Owner::h()
{
   Int32 n;
   n = count;
   type->n = n;
   list[ 0 ]->n = n;
}
"""
    b, s = gen(storesrc, ["reread", "rereadunsafe"])
    check("reread: a store through memory between -> unsafe (the plain assignment form)",
          has(b, "void Owner::h() { type->n = count; list[ 0 ]->n = count; }"))
    vs = vsof(storesrc, ["reread", "rereadunsafe"])
    check("reread: the store is named", vs and all(v[0] == "rereadunsafe" and "the store type->n =" in v[2] for v in vs))
    b, s = gen(cls + """
void Owner::h()
{
   Row *t = type;
   g( t->n );
}
""", ["reread", "rereadunsafe"])
    check("reread: a local used once is onceuse's", not b)
    b, s = gen(cls + """
void Owner::h()
{
   Row *t = type;
   t->n = 1;
   t = list[ 1 ];
   t->n = 2;
}
""", ["reread", "rereadunsafe"])
    check("reread: a local assigned again is refused", not b and refused(s, "reread", "assigned again"))
    b, s = gen(cls + """
void Owner::h()
{
   float v = type->n;
   g( v );
   g( v );
}
""", ["reread", "rereadunsafe"])
    check("reread: a conversion (float from Int32) is refused", not b and refused(s, "reread", "conversion"))


def section_dead_definitions():
    """zeroinit's spellings and the hoist, elsereturn's `continue; else` (2026-12-03, after readObjectFields 6ba53ff3 and
    playingAnimationsChanged 0abcc791 matched from a dead definition): each function's text before its match generates
    the matched text."""
    # the spellings: NULL where the file writes it, false for a bool and a byte flag, 0.0f for a float
    b, s = gen("""
void g( Int32 );
void f( Node *n, Int32 k )
{
   Node *p;
   bool on;
   UInt8 flag;
   float y;
   p = NULL;
   on = k > 2;
   flag = ( k & 4 ) != 0;
   y = 1.0f;
   g( p != 0 ); g( on ); g( flag ); g( y );
}
""", ["zeroinit"])
    check("zeroinit: `= NULL` for a pointer where the file writes NULL", has(b, "Node *p = NULL;"))
    check("zeroinit: `= false` for a bool and a byte flag", has(b, "bool on = false;") and has(b, "UInt8 flag = false;"))
    check("zeroinit: `= 0.0f` for a float", has(b, "float y = 0.0f;"))
    # the hoist: a body's `T x = e;` -> `T x = 0;` before the loop or at the top, `x = e;` in place, const dropped
    b, s = gen("""
void g( Int32 );
void f( Node *n, Int32 k )
{
   Int32 t = k;
   for( Int32 i = 0; i < k; i++ )
   {
      const Int32 v = n->get( i );
      if( v > t )
      {
         const UInt8 on = ( v & 4 ) != 0;
         g( on );
      }
   }
}
""", ["zeroinit"])
    check("zeroinit: hoisted before the loop, const dropped",
          has(b, "UInt8 on = false; for( Int32 i = 0; i < k; i++ )", "on = ( v & 4 ) != 0;"))
    check("zeroinit: hoisted to the function's top", has(b, "{ Int32 v = 0; Int32 t = k;", "v = n->get( i );"))
    check("zeroinit: with the loop's last if as `if( !a ) continue; else { .. }`",
          has(b, "UInt8 on = false; for", "if( v <= t ) continue; else { on = ( v & 4 ) != 0;"))
    # elsereturn in a loop body: `if( c ) continue; rest` <-> `.. else { rest }`, and `if( a ) { body }` at its end
    b, s = gen("""
void g( Int32 );
void f( Node *n, Int32 k )
{
   for( Int32 i = 0; i < k; i++ )
   {
      if( n->get( i ) == 0 )
         continue;
      g( i );
      g( k );
   }
   for( Int32 j = 0; j < k; j++ )
   {
      g( j );
      if( n->get( j ) > 2 )
      {
         g( k );
      }
   }
}
""", ["elsereturn"])
    check("elsereturn: `if( c ) continue; rest` -> `.. else { rest }`",
          has(b, "continue; else { g( i ); g( k ); }"))
    check("elsereturn: `if( a ) { body }` ending a loop body -> `if( !a ) continue; else { body }`",
          has(b, "if( n->get( j ) <= 2 ) continue; else { g( k ); }"))
    b2, s = gen("""
void g( Int32 );
void f( Node *n, Int32 k )
{
   for( Int32 j = 0; j < k; j++ )
   {
      g( j );
      if( n->get( j ) <= 2 )
         continue;
      else
      {
         g( k );
      }
   }
}
""", ["elsereturn"])
    check("elsereturn: and back: `if( c ) continue; else { body }` -> `if( !c ) { body }`, and the else dropped",
          has(b2, "if( n->get( j ) > 2 ) { g( k ); }") and has(b2, "continue; g( k );"))



def section_samereg():
    """samereg and sharedcounter's prefixes (2026-12-08, the one-local-fewer round: four functions matched with two
    locals of ours as one variable, which mergevar and sharedcounter refused): synthetic sites and refusals, then each
    function's text before its match generates the committed merge (the merged name is the first local's)."""
    b, s = gen(NODE + """
void f( Vehicle *v, Int32 n )
{
   Int32 half = n >> 1;
   Node *a = v->first();
   a->v = half;
   if( n )
   {
      Int32 radius = n;
      g( radius, radius );
   }
   else
      g( half, 0 );
   Node *b = v->second();
   b->w = 1;
}
""", ["samereg"])
    check("samereg: an if's then-arm local joins a local the else-arm uses (one Int32)",
          has(b, "if( n ) { half = n; g( half, half ); } else g( half, 0 );"))
    check("samereg: a later pointer local of one class, any name, is the first's", has(b, "a = v->second(); a->w = 1;"))
    b, s = gen(NODE + """
void f( Node *list, Int32 k )
{
   {
      Node &first = list[ 0 ];
      first.v = k;
   }
   Node *p = &list[ 1 ];
   p->w = first2( *p );
   {
      Node &last = list[ k ];
      g( last, last.v );
   }
}
""", ["samereg"])
    check("samereg: a reference in one block and a pointer later: one pointer declared before the block, `&` added",
          has(b, "Node *first; { first = &list[ 0 ]; first->v = k; } first = &list[ 1 ]; first->w = first2( *first );"))
    check("samereg: two references in sibling blocks: one pointer; a reference passed whole is `*p`",
          has(b, "last = &list[ k ];".replace("last =", "first ="), "g( *first, first->v );"))
    b, s = gen(NODE + """
void f( Node *list, Int32 k )
{
   Node *a = list->next;
   Node *b = list;
   g( a, b );
   Int32 x = k;
   float y = 1.0f;
   Int32 z = x;
   Int32 *at = &z;
   Int32 w = 2;
   g( at, w );
}
""", ["samereg"])
    check("samereg: refused when the lives overlap (a read while the other is live)",
          refused(s, "samereg", "the lives overlap") and not has(b, "a = list; g( a, a );"))
    check("samereg: refused for an address taken; never across types",
          refused(s, "samereg", "address is taken") and not has(b, "x = 1.0f"))
    b, s = gen(NODE + """
void f( Node *list, Int32 k )
{
   Node *a = list->next;
   for( Int32 i = 0; i < k; i++ )
   {
      g( a );
      Node *b = list;
      g( b );
   }
}
""", ["samereg"])
    check("samereg: refused when the first is read around a loop that holds the second's definition",
          refused(s, "samereg", "carried around a loop") and not b)
    b, s = gen(NODE + """
void f( Node *list )
{
   Node *a = list->next;
   g( a );
   Node *b = a->next;
   g( b );
}
""", ["samereg"])
    check("samereg: the first read in the second's initialiser only (`a = a->next;`)", has(b, "a = a->next; g( a );"))
    # sharedcounter: the first two of three loops, one in a sibling block, the third keeps its own counter
    b, s = gen("""
void f( Int32 n )
{
   {
      for( Int32 i = 0; i < n; i++ )
         g( i );
   }
   {
      for( Int32 i = 0; i < n; i++ )
         h( i );
   }
   if( n )
   {
      for( Int32 i = 0; i < n; i++ )
         k( i );
   }
}
""", ["sharedcounter"])
    check("sharedcounter: two loops in sibling blocks share a counter while a third keeps its own",
          has(b, "Int32 i; { for( i = 0; i < n; i++ ) g( i ); } { for( i = 0; i < n; i++ ) h( i ); } if( n ) { for( Int32 i = 0;"))
    section_samereg_groups()
    section_samereg_counters()


def section_samereg_counters():
    """samereg's two bare counters judged by their loops (2026-12-09): ESCSDelegate::onConnectionAccepted's `Int32 i;
    int k;`, whose six loops count k, i, k, i, i, i, is one counter in the original (3dbcdb3a 547 -> 689 of 689); a
    nested pair is refused; splitcounter gives the reverse.  A fixture cut down from 3dbcdb3a, then the text itself."""
    src = """
void f( Vector<Def *> *defs, Vector<Def *> *comps, Perm *perm, Int32 count )
{
   Int32 i;
   Entry entry;
   int k;
   for(k = 0; k < defs->size(); k++)
      g( (*defs)[k]->id );
   for(i = 0; i < count; i++)
      h( perm[i].id );
   for(k = 0; k < comps->size(); k++)
      g( (*comps)[k]->key );
   i = 0;
   while(i < count)
      h( perm[i++].id );
}
"""
    b, s = gen(src, ["samereg"])
    check("samereg: two bare counters whose loops interleave (k, i, k, i) -> one, `int k;` dropped",
          has(b, "Int32 i; Entry entry; for(i = 0; i < defs->size(); i++) g( (*defs)[i]->id ); "
                 "for(i = 0; i < count; i++) h( perm[i].id ); for(i = 0; i < comps->size(); i++) g( (*comps)[i]->key ); "
                 "i = 0; while(i < count)"))
    b, s = gen("""
void f( Perm *perm, Int32 count )
{
   Int32 i;
   int k;
   for(i = 0; i < count; i++)
      for(k = 0; k < count; k++)
         h( perm[i].id, k );
   for(k = 0; k < count; k++)
      g( k );
}
""", ["samereg"])
    check("samereg: a nested pair of counters is refused", not b and refused(s, "samereg", "loops nest"))
    b, s = gen("""
void f( Perm *perm, Int32 count )
{
   Int32 i;
   int k;
   for(k = 0; k < count; k++)
      g( k );
   for(i = 0; i < count; i++)
      h( perm[i].id );
   g( k );
}
""", ["samereg"])
    check("samereg: a counter read after its loop is no counter (the line rule refuses the pair)", not b)
    b, s = gen("""
void f( Vector<Def *> *defs, Perm *perm, Int32 count )
{
   Int32 i;
   for(i = 0; i < defs->size(); i++)
      g( (*defs)[i]->id );
   for(i = 0; i < count; i++)
      h( perm[i].id );
   for(i = 0; i < count; i++)
      g( perm[i].id );
}
""", ["splitcounter"])
    check("splitcounter: the reverse, one counter of three loops as two (`Int32 i; Int32 k;`, k counting loop 2)",
          has(b, "Int32 i; Int32 k; for(i = 0; i < defs->size(); i++) g( (*defs)[i]->id ); "
                 "for(k = 0; k < count; k++) h( perm[k].id ); for(i = 0;"))


def section_samereg_groups():
    """samereg's N-way merge and the integer class (2026-12-08): three locals of one type whose lives are apart as one
    variable in ONE variant; `int` and `Int32` merge; then loadTeamDisableSettings' four one-use `ActiveCtrl *` control
    pointers (e562e730^: combatLimit, massLimit, udpField, ipxField) as the committed `ctrl` (e562e730, MATCH)."""
    b, s = gen(NODE + """
void f( Vehicle *v, Int32 n )
{
   Node *a = v->first();
   a->v = n;
   Node *b = v->second();
   b->w = n;
   Node *c = v->first();
   if( c )
      c->v = 0;
}
""", ["samereg"])
    check("samereg: three pointers of one type whose lives are apart: one variable in one variant",
          has(b, "Node *a = v->first(); a->v = n; a = v->second(); a->w = n; a = v->first(); if( a ) a->v = 0;"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 i = n + 1;
   g( i );
   int k = n * 2;
   h( k );
   long m = n * 3;
   h( m );
}
""", ["samereg"])
    check("samereg: an `int` and a `long` merge into an `Int32` (one 32-bit integer class), in pairs and all three",
          has(b, "Int32 i = n + 1; g( i ); i = n * 2; h( i ); long m = n * 3;") and
          has(b, "Int32 i = n + 1; g( i ); i = n * 2; h( i ); i = n * 3; h( i );"))


def section_loop_identity_kinds():
    """forwhile's loop forms, mergevar's hoist, sharedcounter's join, splitcounter's nested loops, incuse, elsereturn's
    `else if` (2026-12-03, after buildScoreboardColumns ecb75233, drawSensorRangeRings 694e7707, ssPostLoadoutActionEvents
    fd99152e, buildNavigationGrid 221bc2d8, setCanvasMeetsMinimumResolution 80094779 and Damage::repair ed941907):
    synthetic cases and each function's text before its change generating the changed text."""
    # forwhile: every form of one loop, constant bounds (the do and tail forms safe)
    b, s = gen("""
void f( Node *n )
{
   Int32 i;
   for( i = 0; i < 8; i++ )
   {
      g( i );
      g( n->v );
   }
}
""", ["forwhile"])
    check("forwhile: for -> init; while( c ) { B step; }", has(b, "i = 0; while( i < 8 ) { g( i ); g( n->v ); i++; }"))
    check("forwhile: for -> init; do { B step; } while( c ); (constant bounds: safe)",
          has(b, "i = 0; do { g( i ); g( n->v ); i++; } while( i < 8 );"))
    check("forwhile: for -> for( init; ; ) { B step; if( !c ) break; }",
          has(b, "for( i = 0; ; ) { g( i ); g( n->v ); i++; if( i >= 8 ) break; }"))
    check("forwhile: for -> for( init; ; step ) { if( !c ) break; B }",
          has(b, "for( i = 0; ; i++ ) { if( i >= 8 ) break; g( i ); g( n->v ); }"))
    check("forwhile: the for( ;; ) and while( true ) spellings",
          has(b, "i = 0; for( ;; ) { if( i >= 8 ) break; g( i ); g( n->v ); i++; }") and
          has(b, "i = 0; while( true ) { g( i ); g( n->v ); i++; if( i >= 8 ) break; }"))
    # an unknown bound: the last-tested forms only as forwhileunsafe, labelled
    text = """
void f( Node *n, Int32 k )
{
   Int32 i;
   for( i = 0; i < k; i++ )
      g( i );
}
"""
    b, s = gen(text, ["forwhile"])
    check("forwhile: an unknown bound: no do form in the safe kind", not has(b, "do {"))
    it = [i for i in units.items(text.strip("\n") + "\n") if i.kind == "func"][-1]
    vs, _, _ = shapes.generate(text.strip("\n") + "\n", it.core[0], it.core[1], ["forwhileunsafe"])
    check("forwhileunsafe: the do form, labelled with what it assumes",
          any("do {" in v[2] and "assumes the loop runs at least once" in v[2] for v in vs))
    # a continue: only the forms that run the step and the test as the for does
    b, s = gen("""
void f( Node *n )
{
   for( Int32 i = 0; i < 8; i++ )
   {
      if( n->v == i )
         continue;
      g( i );
   }
}
""", ["forwhile"])
    check("forwhile: a continue keeps for( init; ; step ) { if( !c ) break; B }",
          has(b, "for( Int32 i = 0; ; i++ ) { if( i >= 8 ) break; if( n->v == i ) continue; g( i ); }"))
    check("forwhile: a continue refuses the forms that would skip the step", not has(b, "while( i < 8 )") and
          refused(s, "forwhile", "continue"))
    # nested brace-less loops: the result braced (buildNavigationGrid's `Undefined symbol 'gx'`)
    b, s = gen("""
void f( Node *n )
{
   for( Int32 gy = 0; gy < 4; gy++ )
      for( Int32 gx = 0; gx < 4; gx++ )
         g( gx + gy );
}
""", ["forwhile"])
    check("forwhile: an inner brace-less loop's init stays in the outer body (braced)",
          has(b, "for( Int32 gy = 0; gy < 4; gy++ ) { Int32 gx = 0; while( gx < 4 ) { g( gx + gy ); gx++; } }"))
    check("forwhile: nothing put between a brace-less loop and its body",
          not any(" ".join(x.split()).count("for( Int32 gy = 0; gy < 4; gy++ ) Int32") for x in b))
    b, s = gen("""
void f( Node *n )
{
   g( 1 );
   {
      int k = 1;
      g( k );
   }
   if( n )
   {
      int k = 2;
      g( k + 1 );
   }
}
""", ["mergevar"])
    check("mergevar: two block-local `int k` -> one at the top (the function has no leading declarations: refused)",
          refused(s, "mergevar", "leading declarations"))
    b, s = gen("""
void f( Node *n )
{
   Int32 t = 0;
   {
      int k;
      for( k = 1; ; )
      {
         g( k++ );
         if( n->v > 3 )
            break;
      }
   }
   if( n )
   {
      int k;
      for( k = 1; ; )
      {
         g( k++ );
         if( n->w > 3 )
            break;
      }
   }
}
""", ["mergevar"])
    check("mergevar: two sibling blocks' `int k;` -> one `int k;` after the leading declarations",
          has(b, "Int32 t = 0; int k; { for( k = 1; ; )", "if( n ) { for( k = 1; ; )"))
    b, s = gen("""
void f( Node *n )
{
   Int32 a;
   for( a = 0; a < 4; a++ )
      g( a );
   for( a = 0; a < 5; a++ )
      g( a + 1 );
   for( a = 0; a < 6; a++ )
      g( a + 2 );
   a = 7;
   g( a );
}
""", ["splitcounter"])
    check("splitcounter: a counter of three loops: each later loop in turn its own",
          has(b, "for( Int32 a = 0; a < 5; a++ )") and has(b, "for( Int32 a = 0; a < 6; a++ )"))
    b, s = gen("""
void f( Node *n, Int32 k )
{
   Int32 m = k;
   g( n->v * ( m + 1 ) );
   g( m );
}
""", ["incuse"])
    check("incuse: refused when n is read afterwards", not has(b, "m++;"))


def section_reread_addr():
    """reread of a member's ADDRESS and of a reference local, the join of two tests that read it, and calllocal's
    compared call and argument call (2026-12-02, after ssAreaRunPartDestructionWalk 15af4de3 and
    Vehicle::updateArtilleryState dad9c1ad matched); --within for the shapes."""
    cls = """
struct Rec { Int32 n; bool mapped( Int32 ); };
struct Box { Rec rec; Int32 k; };
class Owner
{
public:
   Rec rec;
   Box *box;
   void f( Box *p, Int32 c );
   void g( Box *p );
   void h( Box *p );
   Int32 r( Box *p );
};
Int32 find( Rec *, Int32 );
"""
    b, s = gen(cls + """
void Owner::f( Box *p, Int32 c )
{
   for( ; c < 8; c++ )
   {
      Rec *d = &p->rec;
      if( !d->mapped( c ) )
         continue;
      // a comment between
      if( find( d, c ) == 0 )
         h( p );
   }
}
""", ["reread", "rereadunsafe"])
    check("reread: a member's address -> `p->rec.mapped( c )`, `&p->rec` at the bare use, a call between is safe",
          has(b, "if( !p->rec.mapped( c ) ) continue; // a comment between if( find( &p->rec, c ) == 0 ) h( p );")
          and not has(b, "Rec *d"))
    check("reread: the two tests joined as one && (ssAreaRunPartDestructionWalk's form)",
          has(b, "{ if( p->rec.mapped( c ) && find( &p->rec, c ) == 0 ) h( p ); }"))
    def vsof(src, kinds):
        text = src.strip("\n") + "\n"
        it = [i for i in units.items(text) if i.kind == "func"][-1]
        return shapes.generate(text, it.core[0], it.core[1], kinds)[0]

    vs = vsof(cls + """
void Owner::f( Box *p, Int32 c )
{
   for( ; c < 8; c++ )
   {
      Rec *d = &p->rec;
      if( !d->mapped( c ) )
         continue;
      if( find( d, c ) == 0 )
         h( p );
   }
}
""", ["reread", "rereadunsafe"])
    check("reread: the address forms are safe (kind reread) and labelled", vs and all(v[0] == "reread" and
                                                                                    "(the member's address)" in v[2] for v in vs))
    b, s = gen(cls + """
void Owner::g( Box *p )
{
   Rec *d = &p->rec;
   d->n = 1;
   p = box;
   find( d, 2 );
}
""", ["reread"])
    check("reread: the base assigned between an address's uses -> not under reread", not b)
    b, s = gen(cls + """
void Owner::g( Box *p )
{
   Rec *d = &p->rec;
   d->n = 1;
   p = box;
   find( d, 2 );
}
""", ["rereadunsafe"])
    check("reread: ... rereadunsafe, the base named", has(b, "p->rec.n = 1; p = box; find( &p->rec, 2 );"))
    vs = vsof(cls + """
void Owner::g( Box *p )
{
   Rec *d = &p->rec;
   d->n = 1;
   p = box;
   find( d, 2 );
}
""", ["rereadunsafe"])
    check("reread: the unsafe label names the base's assignment", vs and all("the base p assigned at L" in v[2] for v in vs))
    b, s = gen(cls + """
void Owner::g( Box *p )
{
   Rec *d = &rec;
   d->n = 1;
   Int32 x = ( *d ).n + d[ 0 ].n;
   find( d, x );
}
""", ["reread"])
    check("reread: `&m` of the class, `*d` -> the member, `d[ 0 ]` parenthesised",
          has(b, "rec.n = 1; Int32 x = ( rec ).n + ( &rec )[ 0 ].n; find( &rec, x );"))
    b, s = gen(cls + """
void Owner::h( Box *p )
{
   Rec &d = p->rec;
   d.n = 2;
   g( p );
   find( &d, d.n );
}
""", ["reread"])
    check("reread: a reference local -> the member at each use, `&d` -> `&p->rec`, a call between safe",
          has(b, "p->rec.n = 2; g( p ); find( &p->rec, p->rec.n );") and not has(b, "Rec &d"))
    b, s = gen(cls + """
void Owner::h( Box *p )
{
   Rec *d = &p->rec;
   if( d->mapped( 1 ) )
   {
      if( d->n > 2 )
      {
         h( p );
         g( p );
      }
   }
}
""", ["reread"])
    check("reread: nested tests joined, the body moved out one level",
          has(b, "if( p->rec.mapped( 1 ) && p->rec.n > 2 ) { h( p ); g( p ); }"))
    b, s = gen(cls + """
void Owner::h( Box *p )
{
   Rec *d = &p->rec;
   if( !d->mapped( 1 ) )
      return;
   if( d->n > 2 )
      g( p );
   h( p );
}
""", ["reread"])
    check("reread: no join where something follows the second test",
          not has(b, "&& p->rec.n > 2") and refused(s, "reread", "the jump does not equal"))
    # calllocal: a compared call, in place, at the top, one local for two ifs (updateArtilleryState's server)
    ccls = """
class Mgr;
class Game { public: static Game *get(); Mgr *getManager( Int32 ); };
class Obj
{
public:
   Mgr *manager;
   Mgr *getManager();
   bool isLocal();
   void run( Int32 );
};
void play( Mgr *, Int32 );
"""
    b, s = gen(ccls + """
void Obj::run( Int32 k )
{
   Int32 n;
   switch( k )
   {
      case 1:
         if( Game::get()->getManager( Game::SERVER ) != getManager() && isLocal() )
            return;
         break;
      case 2:
         if( Game::get()->getManager( Game::SERVER ) != getManager() )
            run( 1 );
         break;
      case 3:
         play( getManager(), 7 );
         break;
   }
}
""", ["calllocal"])
    check("calllocal: a compared call named in place (split in a case arm), named from its constant argument",
          has(b, "case 1: Mgr *server; server = Game::get()->getManager( Game::SERVER ); if( server != getManager() && isLocal() )"))
    check("calllocal: ... declared at the function's top, assigned before the if",
          has(b, "Int32 n; Mgr *server; switch", "case 1: if( Game::get()", "case 2: server = Game::get()->getManager( Game::SERVER ); if( server != getManager() )"))
    check("calllocal: ... one function-level local for both ifs (updateArtilleryState's form)",
          has(b, "Int32 n; Mgr *server; switch", "case 1: server = Game::get()->getManager( Game::SERVER ); if( server != getManager() && isLocal() )",
              "case 2: server = Game::get()->getManager( Game::SERVER ); if( server != getManager() )"))
    check("calllocal: the other side's call named, a member's name avoided (manager2)",
          has(b, "manager2 = getManager(); if( Game::get()->getManager( Game::SERVER ) != manager2"))
    check("calllocal: a call as an argument, in braces of its own in the case arm (case 7's form)",
          has(b, "case 3: { Mgr *manager2 = getManager(); play( manager2, 7 ); } break;"))
    b, s = gen(ccls + """
void Obj::run( Int32 k )
{
   if( isLocal() && Game::get()->getManager( Game::SERVER ) != getManager() )
      play( getManager(), k + getManager() );
}
""", ["calllocal"])
    check("calllocal: a compared call after && is not hoisted; two argument calls refused",
          not b and refused(s, "calllocal", "another argument calls"))
    b, s = gen(ccls.replace("static Game *get();", "static Game *get(); static const char *text( Int32 );") + """
template <class T> class Vec { public: T *address(); };
void Obj::run( Int32 k )
{
   Vec<Int32> v;
   show( Game::text( 3 ), k );
   bump( v.address() );
}
""", ["calllocal"])
    check("calllocal: a const pointer result keeps its const (getString's; the sweep's compile failures)",
          has(b, "const char *text2 = Game::text( 3 );") or has(b, "const char *text = Game::text( 3 );"))
    check("calllocal: a template parameter's result refused", refused(s, "calllocal", "template parameter"))


def section_address_params():
    """--probe-address: a `(void) &p;` at the top for each pointer or scalar parameter, labelled a locator; a
    reference parameter gets no variant, only the note naming the pointer form.  --combine: a block that
    compiles only with another is reported as `needs another block`, not as an error (trial.needs_another)."""
    from ssm import trial
    text = """struct Control;
struct Point3F;
void f( Control *oldGui, Control *newGui, const Point3F &point, int n )
{
   g( oldGui, n );
}
"""
    it = [i for i in units.items(text) if i.kind == "func"][-1]
    got = trial.address_probes(text, it.core[0], it.core[1])
    names = [n for n, b in got]
    check("address params: one probe per pointer/scalar parameter",
          [n.split(";")[0] for n in names] == ["(void) &oldGui", "(void) &newGui", "(void) &n"])
    check("address params: labelled a locator", all("locator, never applied" in n for n in names))
    check("address params: the probe is the body's first statement",
          got[1][1].split("\n")[4].strip() == "(void) &newGui;")
    one = "struct Control;\nint h( Control *gui, int n ) { return n; }\n"
    it1 = [i for i in units.items(one) if i.kind == "func"][-1]
    got1 = trial.address_probes(one, it1.core[0], it1.core[1])
    check("address params: a body that goes on after its `{` on the same line is probed too",
          [b.split("\n")[1] for n, b in got1] == ["int h( Control *gui, int n ) { (void) &gui; return n; }",
                                                 "int h( Control *gui, int n ) { (void) &n; return n; }"])
    refs = trial.reference_params(text, it.core[0], it.core[1])
    check("address params: the reference parameter", [r[0] for r in refs] == ["point"])
    note = trial.reference_note(*refs[0])
    check("address params: the note names the pointer form", "`const Point3F *point`" in note)
    # rows: (name, status, exact, ...): 1 and 2 alone fail, 3 alone compiles; `a + b` compiles, `a + c` does not
    rows = [("as it is", "DIFF", 5), ("a", "DIFF", -1), ("b", "DIFF", -1), ("c", "DIFF", 4), ("d", "DIFF", -1),
            ("a + b", "MATCH", 9), ("a + c", "DIFF", -1), ("d + c", "DIFF", -1)]
    bodies = [(r[0], "x", "") for r in rows]
    check("combine: blocks needing another", trial.needs_another(rows, bodies, 4, 7) == [1, 2])
    bodies[2] = ("b", None, "not found")
    check("combine: a block whose text is not there is no such block", trial.needs_another(rows, bodies, 4, 7) == [1])


def main():
    section_address_params()
    section_round_g_kinds()
    section_samereg()
    section_loop_identity_kinds()
    section_dead_definitions()
    section_reread()
    section_getteruse()
    section_deaddef()
    section_boolcmp()
    section_reread_addr()
    section_declmove()
    section_scope_label_kinds()
    section_scope_kinds()
    section_cut_round_kinds()
    section_namedtemp_group()
    section_folding_kinds()
    section_match_round_kinds()
    section_week_kinds()
    section_history_kinds()
    section_accessor_probe()
    section_accessor_call_probe()
    section_scratch_kinds()
    # ifchain: a continue run, joins and gates, and the reverse
    b, s = gen("""
void f( Int32 n, Int32 *a )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( a[ i ] == 0 )
         continue;
      if( a[ i ] > 5 )
         continue;
      g( a[ i ] );
   }
}
""", ["ifchain"])
    check("ifchain: join with ||", has(b, "if( a[ i ] == 0 || a[ i ] > 5 )", "continue;"))
    check("ifchain: gate, flipped", has(b, "if( a[ i ] != 0 && a[ i ] <= 5 )", "g( a[ i ] );"))
    check("ifchain: gate, !( )", has(b, "if( !( a[ i ] == 0 ) && !( a[ i ] > 5 ) )"))
    check("ifchain: gate, negated or", has(b, "if( !( a[ i ] == 0 || a[ i ] > 5 ) )"))
    check("ifchain: gate, zero spelling", has(b, "if( a[ i ] && a[ i ] <= 5 )"))
    b, s = gen("""
void f( Int32 n, Int32 *a )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( a[ i ] != 0 && a[ i ] <= 5 )
      {
         g( a[ i ] );
      }
   }
}
""", ["ifchain"])
    check("ifchain: && into a continue chain", has(b, "if( a[ i ] == 0 ) continue; if( a[ i ] > 5 ) continue; g( a[ i ] );"))
    check("ifchain: && into nested ifs", has(b, "if( a[ i ] != 0 ) if( a[ i ] <= 5 ) {"))
    check("ifchain: && into !( || )", has(b, "if( !( a[ i ] == 0 || a[ i ] > 5 ) )"))
    b, s = gen("""
void f( Int32 *p )
{
   if( p )
      if( *p )
      {
         g( *p );
      }
}
""", ["ifchain"])
    check("ifchain: nested ifs into &&", has(b, "if( p && *p )"))
    check("ifchain: nested ifs into !( || )", has(b, "if( !( !p || !*p ) )"))
    # a break does not equal falling off a loop body: no gate
    b, s = gen("""
void f( Int32 n, Int32 *a )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( a[ i ] == 0 )
         break;
      if( a[ i ] > 5 )
         break;
      g( a[ i ] );
   }
}
""", ["ifchain"])
    check("ifchain: break run is joined", has(b, "a[ i ] == 0 || a[ i ] > 5"))
    check("ifchain: break run is not gated", not has(b, "a[ i ] != 0 &&") and refused(s, "ifchain", "falling off"))

    # earlyret
    b, s = gen("""
void f( Int32 *p )
{
   if( p )
   {
      g( *p );
   }
}
""", ["earlyret"])
    check("earlyret: if( c ) { body } -> if( !c ) return;", has(b, "if( !p ) return; g( *p );"))
    b, s = gen("""
Int32 f( Int32 a )
{
   if( a > 3 )
      return 1;
   return 2;
}
""", ["earlyret"])
    check("earlyret: return pair -> else", has(b, "return 1; else return 2;"))
    check("earlyret: return pair -> ?:", has(b, "return a > 3 ? 1 : 2;"))
    b, s = gen("""
Int32 f( Int32 a )
{
   g();
   if( a > 3 )
   {
      h();
   }
   return 0;
}
""", ["earlyret"])
    check("earlyret: only `return 0;` follows: the inversion returns the same literal",
          has(b, "if( a <= 3 ) return 0; h(); return 0;"))
    b, s = gen("""
Int32 f( Int32 a )
{
   g();
   if( a > 3 )
   {
      h();
   }
   return a;
}
""", ["earlyret"])
    check("earlyret: `return a;` follows (a value, not a literal): no inversion",
          not has(b, "if( a <= 3 ) return"))
    # nested in the function's last arm, K&R braces (HudMtrCommand::onRender, 856b43e)
    b, s = gen("""
void f( Int32 a, Int32 c )
{
   g();
   if (a) {
      h();
      if (c) {
         k();
         m();
      }
   }
}
""", ["earlyret"])
    check("earlyret: an if ending the function's last arm (K&R braces) -> if( !c ) return; inside the arm",
          has(b, "if (a) { h(); if (!c) return; k(); m(); }"))
    b, s = gen("""
void f( Int32 a, Int32 c )
{
   if (a) {
      h();
      if (c) {
         k();
      }
      n();
   }
}
""", ["earlyret"])
    check("earlyret: a statement after the inner if: no inversion there", not has(b, "if (!c) return;"))
    b, s = gen("""
Int32 f( Int32 a, Int32 c )
{
   if( a )
   {
      h();
      if( c )
      {
         k();
      }
   }
   return -1;
}
""", ["earlyret"])
    check("earlyret: nested, `return -1;` after the outer if -> if( !c ) return -1;",
          has(b, "h(); if( !c ) return -1; k(); } return -1;"))

    # ternary
    b, s = gen("""
void f( Int32 c, Int32 a, Int32 b )
{
   Int32 x = c ? a : b;
   g( x );
}
""", ["ternary"])
    check("ternary: -> if/else", has(b, "Int32 x; if( c ) x = a; else x = b;"))
    check("ternary: -> default then if", has(b, "Int32 x = b; if( c ) x = a;"))
    b, s = gen("""
void f( Int32 a, Int32 b )
{
   Int32 x = h( b );
   if( k() )
      x = a;
   g( x );
}
""", ["ternary"])
    check("ternary: b with a call is not hoisted into ?:", not has(b, "? a : h( b )") and refused(s, "ternary", "b is evaluated"))
    b, s = gen("""
void f( Int32 c, Int32 a, Int32 b )
{
   Int32 x;
   if( c )
      x = a;
   else
      x = b;
   g( x );
}
""", ["ternary"])
    check("ternary: if/else -> ?:", has(b, "Int32 x = c ? a : b;"))

    # compound
    b, s = gen("""
void f( float x, float e, float k )
{
   x = x * e;
   x -= e + k;
   x = x * e + k;
   g( x );
}
""", ["compound"])
    check("compound: x = x * e -> x *= e", has(b, "x *= e;"))
    check("compound: x -= e + k -> x = x - ( e + k )", has(b, "x = x - ( e + k );"))
    check("compound: x = x * e + k is left alone", not has(b, "x *= e + k"))

    # loopvar
    b, s = gen("""
void f( Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
      g( i );
   for( Int32 i = 0; i < n; i++ )
      h( i );
}
""", ["loopvar"])
    check("loopvar: one declaration", has(b, "Int32 i; for( i = 0; i < n; i++ ) g( i ); for( i = 0;"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 i;
   for( i = 0; i < n; i++ )
      g( i );
   for( i = 0; i < n; i++ )
      h( i );
}
""", ["loopvar"])
    check("loopvar: the reverse", has(b, "for( Int32 i = 0; i < n; i++ ) g( i ); for( Int32 i = 0;"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 i;
   for( i = 0; i < n; i++ )
      g( i );
   for( i = 0; i < n; i++ )
      h( i );
   g( i );
}
""", ["loopvar"])
    check("loopvar: a use after the loops is refused", not b and refused(s, "loopvar", "outside"))

    # decl
    b, s = gen("""
void f( Int32 n )
{
   Int32 a = 1;
   Int32 b = 2;
   g( a, b );
   Int32 c = n + 1;
   g( c );
}
""", ["decl"])
    check("decl: to the top", has(b, "Int32 b = 2; Int32 c; g( a, b ); c = n + 1;"))
    check("decl: swap", has(b, "Int32 b = 2; Int32 a = 1;"))
    b, s = gen("""
void f( Int32 n )
{
   Int32 a = h();
   Int32 b = k();
   g( a, b );
}
""", ["decl"])
    check("decl: initialisers with calls are not swapped", not has(b, "Int32 b = k(); Int32 a = h();"))

    # structcopy, compound on points, cache: these need the class, given in the text
    pt = """
class Point3F
{
public:
   float x, y, z;
   Point3F &set( float, float, float );
};
"""
    b, s = gen(pt + """
void f( Point3F &d, const Point3F &s, float k )
{
   d.x = s.x;
   d.y = s.y;
   d.z = s.z;
   d.x = k * d.x;
   d.y = k * d.y;
   d.z = k * d.z;
   Point3F e;
   e.x = 0.0f;
   e.y = 0.0f;
   e.z = 1.0f;
   g( e );
}
""", ["structcopy", "compound"])
    check("structcopy: components -> d = s", has(b, "d = s;"))
    check("compound: d.x = k * d.x .. -> d *= k", has(b, "d *= k;"))
    check("structcopy: components -> set( .. )", has(b, "e.set( 0.0f, 0.0f, 1.0f );"))
    b, s = gen(pt + """
void f( Point3F &d, float k )
{
   d.x = k;
   d.y = d.x;
   d.z = k;
}
""", ["structcopy"])
    check("structcopy: a value that reads the destination is refused", not b)

    b, s = gen("""
struct Node { Node *next; Int32 v; };
void f( Node *n )
{
   Node *p = n->next;
   Int32 a = p->v;
   Int32 b = p->v + 1;
   g( a, b );
}
""", ["cache"])
    check("cache: a pointer local inlined at its uses", has(b, "Int32 a = n->next->v; Int32 b = n->next->v + 1;"))
    b, s = gen("""
struct Node { Node *next; Int32 v; };
void f( Node *n )
{
   Node *p = n->next;
   Int32 a = p->v;
   h();
   Int32 b = p->v + 1;
   g( a, b );
}
""", ["cache"])
    check("cache: a call between the uses is refused", not has(b, "n->next->v + 1") and refused(s, "cache", "a call"))

    # markers and OPEN lines are never touched; preprocessor lines inside a body stop a rewrite
    b, s = gen("""
void f( Int32 n, Int32 *a )
{
   for( Int32 i = 0; i < n; i++ )
   {
      if( a[ i ] == 0 )
         continue;
#ifdef X
      x();
#endif
      g( a[ i ] );
   }
}
""", ["earlyret"])
    check("a preprocessor line in the way stops the gate", not b and any("preprocessor" in w for (_, w) in s))

    # inttype
    b, s = gen("""
void f( Vector<int> &out, Int32 n )
{
   for( Int32 i = 0; i < n; i++ )
   {
      Int32 code = g( i );
      unsigned mask = 1;
      out.push_back( code & mask );
   }
}
""", ["inttype"])
    check("inttype: Int32 -> int", has(b, "int code = g( i );"))
    check("inttype: a loop variable", has(b, "for( int i = 0;"))
    check("inttype: unsigned -> UInt32", has(b, "UInt32 mask = 1;"))

    # decl, more: C style, a point split in place, one declaration for sibling scopes
    b, s = gen(pt_class() + """
void f( Q *q )
{
   C *c = q->c;
   L *l = c->lights();
   g();
   const Point3F p = c->pos();
   L *first = 0;
   h( l, p, first );
}
""", ["decl"])
    check("decl: C style, in source order", has(b, "C *c; L *l; L *first = 0; c = q->c; l = c->lights(); g();"))
    check("decl: C style, reversed", has(b, "L *first = 0; L *l; C *c; c = q->c;"))
    check("decl: a point split in place, const dropped", has(b, "Point3F p; p = c->pos();"))
    b, s = gen("""
PoolBlock::~PoolBlock()
{
   while( headLive )
   {
      PoolEntry *pEntry = headLive;
      headLive = pEntry->next;
      delete pEntry;
   }
   while( headReaped )
   {
      PoolEntry *pEntry = headReaped;
      headReaped = pEntry->next;
      delete pEntry;
   }
}
""", ["decl"])
    check("decl: one declaration for a name in sibling scopes", has(b, "PoolEntry *pEntry; while( headLive ) { pEntry = headLive;",
                                                                     "{ pEntry = headReaped;"))

    # retternary
    b, s = gen("""
Int32 f( Int32 a, Int32 b )
{
   if( a == 0 )
      return 1;
   if( b == 0 )
      return 2;
   return 3;
}
""", ["retternary"])
    check("retternary: three returns -> nested ?:", has(b, "return a == 0 ? 1 : ( b == 0 ? 2 : 3 );"))
    b, s = gen("""
Int32 f( Int32 cmp, bool inc, Int32 x )
{
   return cmp == 0 ? ( inc ? 0 - x : x ) : ( inc ? 0 - cmp : cmp );
}
""", ["retternary"])
    check("retternary: nested ?: -> two returns", has(b, "if( cmp == 0 ) return inc ? 0 - x : x; return inc ? 0 - cmp : cmp;"))

    # loopform
    b, s = gen("""
void f( Node *e )
{
   while( e->next )
   {
      e = e->next;
   }
   for( ;; )
   {
      if( !e->prev )
         break;
      e = e->prev;
   }
}
""", ["loopform"])
    check("loopform: while -> for( ;; )", has(b, "for( ;; ) { if( !e->next ) break; e = e->next; }"))
    check("loopform: for( ;; ) -> while", has(b, "while( e->prev ) { e = e->prev; }"))
    b, s = gen("""
void f( Int32 n, E **v, E **all, Int32 key )
{
   for( Int32 j = 0; j < n; j++ )
   {
      E *e = v[ j ];
      while( e->queued != 0 && e->linked != -1 )
         e = all[ e->linked ];
      if( e->queued != 0 )
         continue;
      Int32 count = g( e );
      apply( e, count );
   }
}
""", ["loopform"])
    check("loopform: the walk as for( ;; ) with if/else and breaks",
          has(b, "for( ;; ) { if( e->queued != 0 ) { if( e->linked == -1 ) break; e = all[ e->linked ]; } else "
                 "{ Int32 count = g( e ); apply( e, count ); break; } }"))
    bb, s2 = gen(b[[k for k, x in enumerate(b) if "for( ;; )" in x][0]], ["loopform"]) if any("for( ;; )" in x for x in b) else ([], None)
    check("loopform: and back", has(bb, "while( e->queued != 0 && e->linked != -1 )", "if( e->queued != 0 ) continue;"))
    b, s = gen("""
void f( Int32 n, Int32 *a )
{
   for( Int32 j = 0; j < n; j++ )
   {
      if( a[ j ] )
      {
         g( j );
      }
      else
      {
         h( j );
         break;
      }
   }
}
""", ["loopform"])
    check("loopform: else-break hoisted", has(b, "if( !a[ j ] ) { h( j ); break; } g( j );"))

    # emptysize
    vec = """
template <class T> class Vector
{
public:
   int size() const;
   bool empty() const;
   T &operator[]( int );
};
"""
    b, s = gen(vec + """
void f( Vector<int> &v, Vector<int> *w )
{
   if( v.size() == 0 )
      g();
   if( !w->empty() )
      h();
}
""", ["emptysize"])
    check("emptysize: size() == 0 -> empty()", has(b, "if( v.empty() )"))
    check("emptysize: !empty() -> size() != 0", has(b, "if( w->size() != 0 )"))

    # indexwalk
    b, s = gen("""
void f( Int32 n, Int32 *marks )
{
   Int32 *mark = marks;
   for( Int32 j = 0; j < n; j++, mark++ )
   {
      if( *mark != 0 )
         continue;
      *mark = 1;
   }
}
""", ["indexwalk"])
    check("indexwalk: walking pointer -> marks[ j ]", has(b, "for( Int32 j = 0; j < n; j++ ) { if( marks[ j ] != 0 ) continue; marks[ j ] = 1;"))
    b, s = gen("""
void f( Int32 n, Int32 *marks )
{
   for( Int32 j = 0; j < n; j++ )
      marks[ j ] = 0;
}
""", ["indexwalk"])
    check("indexwalk: marks[ j ] -> a walking pointer", has(b, "Int32 *mark = marks; for( Int32 j = 0; j < n; j++, mark++ ) *mark = 0;"))

    # cacheunsafe
    b, s = gen("""
class Weapon;
void WeaponArray::onRemove()
{
   for( Int32 i = 0; i < objectList.size(); i++ )
      ssRemove( (Weapon *) objectList[ i ], 0 );
}
""", ["cacheunsafe"])
    check("cacheunsafe: a cast element into a local, braces added", has(b, "{ Weapon *weapon = (Weapon *) objectList[ i ]; ssRemove( weapon, 0 ); }"))
    b, s = gen("""
struct E { Int32 pairIndex; Int32 partId; };
void f( E *e, S *slots )
{
   const Int32 pair = e->pairIndex;
   if( pair != -1 )
      e->partId = slots[ pair ].partId;
}
""", ["cacheunsafe"])
    check("cacheunsafe: a local substituted back", has(b, "if( e->pairIndex != -1 ) e->partId = slots[ e->pairIndex ].partId;"))
    check("cacheunsafe: off by default", not gen("""
void f( E **v, Int32 i )
{
   g( v[ i ] );
   h( v[ i ] );
}
""", list(shapes.DEFAULT))[0] or "cacheunsafe" not in shapes.DEFAULT)
    b, s = gen("""
PoolBlock::~PoolBlock()
{
   while( headLive )
   {
      PoolEntry *pEntry = headLive;
      headLive = pEntry->next;
      delete pEntry;
   }
}
""", ["cacheunsafe"])
    check("cacheunsafe: copy propagated at the next use", has(b, "headLive = headLive->next; delete pEntry;"))

    # asgncond
    b, s = gen("""
Int32 f( const char *ka, const char *kb, bool inc )
{
   int cmp = stricmp( ka, kb );
   return cmp == 0 ? 1 : ( inc ? 0 - cmp : cmp );
}
""", ["asgncond"])
    check("asgncond: into a return's ?:", has(b, "int cmp; return ( cmp = stricmp( ka, kb ) ) == 0 ? 1 :"))
    b, s = gen("""
void f( Q *q )
{
   Obj *o;
   o = q->find( 3 );
   if( !o )
      return;
   if( ( o = q->find( 4 ) ) != 0 )
      g( o );
}
""", ["asgncond"])
    check("asgncond: x = e; if( !x ) -> if( ( x = e ) == 0 )", has(b, "Obj *o; if( ( o = q->find( 3 ) ) == 0 ) return;"))
    check("asgncond: and back, merged into the declaration", has(b, "Obj *o = q->find( 4 ); if( o )") or
          has(b, "o = q->find( 4 ); if( o )"))

    # andnest: ifchain's nested form, without the doubled parentheses
    b, s = gen("""
void f( Int32 a, Int32 b, Int32 c )
{
   if( ( a == 4 || b != 0 ) && c >= 2 )
   {
      g();
   }
}
""", ["ifchain"])
    check("andnest: ( a || b ) && c -> if( a || b ) { if( c ) }", has(b, "if( a == 4 || b != 0 ) { if( c >= 2 ) { g(); } }"))

    # a macro standing as a statement without `;` (FL_WRITE_ANGLE16( bs, x ) and a newline) parses
    b, s = gen("""
void f( Int32 n, Int32 *a )
{
   for( Int32 i = 0; i < n; i++ )
   {
      FL_WRITE( bs, a[ i ] )
      if( a[ i ] == 0 )
         continue;
      g( a[ i ] );
   }
}
""", ["ifchain", "earlyret"])
    check("a macro statement without ; parses (and the rest is rewritten)", has(b, "FL_WRITE( bs, a[ i ] ) if( a[ i ] != 0 )"))

    section_a()
    section_fixes()
    section_new_kinds()
    section_round_kinds()
    section_evening_kinds()
    section_night_kinds()
    section_late_kinds()
    section_elsebreak()

    # a real function: Herc::processCollision as it was before it matched (a04b974~1)
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    r = subprocess.run(["git", "show", "a04b974~1:src/game/code/hercRegions.cpp"], cwd=root, capture_output=True, text=True)
    if r.returncode == 0:
        text = r.stdout
        it = [i for i in units.items(text) if i.kind == "func" and i.name == "Herc::processCollision"][0]
        vs, skip, dup = shapes.generate(text, it.core[0], it.core[1])
        bodies = [shapes.apply_edits(text, v[3]) for v in vs]
        check("real: Herc::processCollision gives 40 or more variants (%d)" % len(vs), len(vs) >= 40)
        check("real: the form that matched is among them",
              has(bodies, "if( mountState.mountedTypeBytes[ 2 ] & 0x40 ) continue; if( surfaceContactSeen == 0 ) continue;"
                          " if( !areaDone ) {"))
        for v in vs:
            body = shapes.apply_edits(text, v[3])
            nl = body.count("\n") - text.count("\n")
            if not shapes.reparses(body, it.core[0], it.core[1] + nl):
                FAILS.append("real: does not parse back: %s" % shapes.label(v))
    else:
        print("skip the real function: %s" % r.stderr.strip())
    print("%d failures" % len(FAILS))
    for f in FAILS:
        print("  " + f)
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
