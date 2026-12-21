// Typedefs: which make an instance block (blocks.py tpl2.cpp).
template<class T> class V {
   int n;
   T *a;
 public:
   V();
   ~V();
   void resize( int );
   int size() const { return n; }
};
template<class T> V<T>::V() { n = 0; a = 0; }
template<class T> V<T>::~V() { delete [] a; }
template<class T> void V<T>::resize( int k ) { delete [] a; a = new T[ k ]; n = k; }

struct G { int x; };
struct H { int y; };
struct K { int y; };
struct L { int y; };

struct S5 { typedef V<G> GV; GV g; };                 // a typedef, then a member of it; S5 never made
struct S6 { struct N { int a; }; typedef V<N> NV; };  // a typedef of a nested struct
struct S7 { private: typedef V<H> HV; };              // a private typedef
struct S8 { V<K> k; typedef V<K> KV; };               // a member, then a typedef of the same class
typedef V<L*> LV;                                     // a pointer element
