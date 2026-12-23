// Complete against incomplete, and what a complete class needs to get a block (blocks.py tpl5.cpp).
template<class T> class V {
   int n;
   T *a;
 public:
   V();
   ~V();
   void resize( int );
   void clear();
   int size() const { return n; }
};
template<class T> V<T>::V() { n = 0; a = 0; }
template<class T> V<T>::~V() { delete [] a; }
template<class T> void V<T>::resize( int k ) { delete [] a; a = new T[ k ]; n = k; }
template<class T> void V<T>::clear() { n = 0; }

struct T1 { int x; }; struct T2 { int x; }; struct T3 { int x; }; struct T4 { int x; };
struct T5 { int x; }; struct T6 { int x; };

int g1( V<T1> *p ) { return p != 0; }          // a pointer in a definition, never dereferenced
void g2( V<T2> *p ) { p->resize( 3 ); }        // complete; an out-of-line member called, no constructor
typedef V<T3> X3;
int g3( X3 *p ) { return p->size(); }          // a typedef, then completed by an inline member's use
void g4( V<T4> *p ) { delete p; }              // the destructor only
V<T5> *g5() { return new V<T5>; }              // the constructor only
struct M6 { V<T6> *p; int k() { return p->size(); } };   // a pointer member, completed inside an inline body
