// A pointer vector over V<void*> whose member definitions name V<T> (tVector.h's `#else` branch of
// VectorPtr): does a class deriving from P<X*> make V<X*>'s record, and its block?  `blocks.py tpl4.cpp`,
// `-DELSE` (the definitions name V<T>::iterator), `-DNEED` (Q::XL constructed).
template<class T> class V {
   int n;
   T *a;
 public:
   typedef T *iterator;
   V();
   ~V();
   void resize( int );
   iterator begin() { return a; }
   int size() const { return n; }
};
template<class T> V<T>::V() { n = 0; a = 0; }
template<class T> V<T>::~V() { delete [] a; }
template<class T> void V<T>::resize( int k ) { delete [] a; a = new T[ k ]; n = k; }

template<class T> class P : public V<void*> {
 public:
   typedef T *iterator;
   iterator begin();
};
#ifdef ELSE
template<class T> inline V<T>::iterator P<T>::begin() { return (iterator) V<void*>::begin(); }
#else
template<class T> inline P<T>::iterator P<T>::begin() { return (iterator) V<void*>::begin(); }
#endif

struct A { int x; };
struct Q {
   class X;
   class XL : public P<X*> { public: int count(); };
   XL list;
};
struct B { V<A> a; B(); };
B::B() { }
#ifdef NEED
void need() { Q q; }
#endif
#ifdef USE
int use( Q *q ) { return q->list.begin() != 0; }
#endif
#ifdef LATE
struct C { V<Q::X*> t; C(); };
C::C() { }
#endif
