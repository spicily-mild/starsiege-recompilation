// A global's constructor against a function's need, and a record made by an incomplete mention that a later
// constructor call completes (blocks.py tpl6.cpp).
template<class T> class V {
   int n;
   T *a;
 public:
   V();
   ~V();
   void resize( int );
};
template<class T> V<T>::V() { n = 0; a = 0; }
template<class T> V<T>::~V() { delete [] a; }
template<class T> void V<T>::resize( int k ) { delete [] a; a = new T[ k ]; n = k; }

struct G1 { int x; }; struct G2 { int x; }; struct G3 { int x; }; struct G4 { int x; };

V<G1> g1;                                   // a global: only _STCON0_/_STDES0_ need its constructor
void early( V<G3> *p );                     // an incomplete mention first ..
void f2() { V<G2> a; a.resize( 1 ); }       // a function's local
void f4() { V<G4> a; }
void f3() { V<G3> a; }                      // .. completed and constructed last
