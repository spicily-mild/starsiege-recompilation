// rtti_test.cpp - gate for port_rtti_name / port_rtti_class_name (port/compat/port_rtti_name.cpp): the class-name forms
// of the 1.004 registrations and of its RTTI strings.  Built by Borland C++ 5.02 (prints typeid(T).name()) and by clang
// (prints the converted name); run_rtti_test.sh diffs the two outputs.
#include <stdio.h>
#include <typeinfo.h>
#ifdef __clang__
#include "borland_rtl.h"
static const char *nm(const char *raw) { return port_rtti_class_name(raw); }
#else
static const char *nm(const char *raw) { return raw; }
#endif
struct Player { virtual ~Player() {} };
namespace SimGui { class Control { public: virtual ~Control() {} }; class GuiCanvas : public Control {}; }
namespace TS { struct Shape { struct Node { int a; }; }; struct Poly { int a; }; }
struct Outer { struct Inner { virtual ~Inner() {} }; };
struct String { int a; };
struct HWND__ { int unused; };
template <class T> struct Vector { T t; };
template <class T> struct VectorPtr { T t; };
template <class K, class V> struct Map { struct Element { K k; V v; }; K k; V v; };
namespace Persistent { template <class T> class TaggedClass { public: T t; }; }
int main()
{
   SimGui::Control *c = new SimGui::GuiCanvas;
   printf("[%s]\n", nm(typeid(Player).name()));
   printf("[%s]\n", nm(typeid(SimGui::Control).name()));
   printf("[%s]\n", nm(typeid(*c).name()));
   printf("[%s]\n", nm(typeid(Outer::Inner).name()));
   printf("[%s]\n", nm(typeid(TS::Shape::Node).name()));
   printf("[%s]\n", nm(typeid(Vector<int>).name()));
   printf("[%s]\n", nm(typeid(Vector<bool>).name()));
   printf("[%s]\n", nm(typeid(Vector<long>).name()));
   printf("[%s]\n", nm(typeid(Vector<unsigned char>).name()));
   printf("[%s]\n", nm(typeid(Vector<unsigned long>).name()));
   printf("[%s]\n", nm(typeid(Vector<void *>).name()));
   printf("[%s]\n", nm(typeid(Vector<char *>).name()));
   printf("[%s]\n", nm(typeid(Vector<const char *>).name()));
   printf("[%s]\n", nm(typeid(VectorPtr<const char *>).name()));
   printf("[%s]\n", nm(typeid(Vector<HWND__ *>).name()));
   printf("[%s]\n", nm(typeid(Vector<TS::Poly *>).name()));
   printf("[%s]\n", nm(typeid(Vector<Vector<int> >).name()));
   printf("[%s]\n", nm(typeid(Map<String,TS::Poly>).name()));
   printf("[%s]\n", nm(typeid(Map<int,SimGui::Control>::Element).name()));
   printf("[%s]\n", nm(typeid(Vector<Map<String,TS::Poly>::Element>).name()));
   printf("[%s]\n", nm(typeid(Persistent::TaggedClass<SimGui::Control>).name()));
   printf("[%s]\n", nm(typeid(Persistent::TaggedClass<Player>).name()));
   printf("[%s]\n", nm("Player"));
   printf("[%s]\n", nm("SimGui::Control"));
   return 0;
}
