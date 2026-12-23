// Each kind of mention of a class template: does it make the class's record (the block's place), and does
// it alone make the block?  `blocks.py tpl3.cpp` (mentions only) and `blocks.py tpl3.cpp -DNEED` (then a
// function that needs every class, in the reverse order: a class whose record a mention made keeps the
// mention's place; one it did not make comes in the function's order).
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

struct T01 { int x; }; struct T02 { int x; }; struct T03 { int x; }; struct T04 { int x; };
struct T05 { int x; }; struct T06 { int x; }; struct T07 { int x; }; struct T08 { int x; };
struct T09 { int x; }; struct T10 { int x; }; struct T11 { int x; }; struct T12 { int x; };
struct T13 { int x; }; struct T14 { int x; };

struct M01 { V<T01> m; };                         // a data member
struct M02 { void f( V<T02> & ); };               // a member prototype, reference parameter
struct M03 { V<T03> *p; };                        // a pointer member
void f04( V<T04> & );                             // a free prototype, reference parameter
void f05( V<T05> * );                             // a free prototype, pointer parameter
struct M06 { V<T06> f(); };                       // returned by value (prototype)
extern V<T07> g07;                                // an extern declaration
struct M08 { static V<T08> s; };                  // a static member declaration
struct M09 { V<T09> &r; M09(); };                 // a reference member
struct M10 : V<T10> { };                          // a base class
struct M11 { void f( const V<T11> & ); };         // a member prototype, const reference
struct M12 { enum { k = sizeof( V<T12> ) }; };    // sizeof
struct M13 { V<T13> a[ 2 ]; };                    // an array member
struct M14 { void f( V<T14> ); };                 // a by-value parameter (prototype)

#ifdef NEED
void need()
{
   V<T14> a14; V<T13> a13; V<T12> a12; V<T11> a11; V<T10> a10; V<T09> a09; V<T08> a08;
   V<T07> a07; V<T06> a06; V<T05> a05; V<T04> a04; V<T03> a03; V<T02> a02; V<T01> a01;
}
#endif
