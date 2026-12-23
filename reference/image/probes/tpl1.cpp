// Which mention of a class template makes its instance block, and where (blocks.py tpl1.cpp).
template<class T> class V {
   int n;
   T *a;
 public:
   V();
   ~V();
   void resize( int );
   int size() const { return n; }
   T &operator[]( int i ) { return a[ i ]; }
};
template<class T> V<T>::V() { n = 0; a = 0; }
template<class T> V<T>::~V() { delete [] a; }
template<class T> void V<T>::resize( int k ) { delete [] a; a = new T[ k ]; n = k; }

struct A { int x; };
struct B { int y; };
struct C { int z; };
struct D { int w; };
struct E { int v; };
struct F { int u; };

struct S1 { typedef V<A> AV; };          // a typedef only
struct S2 { V<B> b; };                   // a member; S2 never made
struct S3 { V<E*> e; S3(); };            // a member; S3's constructor defined below
typedef V<F> FV;                         // a file-scope typedef

int g( V<D> *p ) { return p->size(); }   // a member call through a pointer
void f() { V<C> c; c.resize( 2 ); }      // a local
S3::S3() { }
