// port_rtti_name.cpp - Borland-style class names from clang's RTTI.  See borland_rtl.h and
// port/notes/RUNTIME_DIFFERENCES.md (item "typeid(T).name()").  Built only for the clang/MinGW port.
#include "borland_rtl.h"
#include <cxxabi.h>
#include <stdlib.h>
#include <string.h>

// Borland's spelling of a demangled name (measured on the 1.004 exe's RTTI strings): no space after the comma of a
// template argument list (`Map<String,SimToolWindow::TWButton>`), none between closing brackets (`Vector<Resource<GFXBitmap>>`),
// a space before a pointer star (`Vector<void *>`), and `const` first (`Vector<const char *>`; the demangler writes
// `char const*`).
static size_t borland_spelling(const char *src, char *out, size_t outSize)
{
   size_t o = 0;
   for (const char *s = src; *s && o + 1 < outSize; s++) {
      if (*s == ' ' && o && (out[o - 1] == ',' || (out[o - 1] == '>' && s[1] == '>')))
         continue;                                            // ", " -> ","   "> >" -> ">>"
      if (*s == ' ' && !strncmp(s, " const", 6) && (s[6] == '*' || s[6] == '&' || s[6] == '>' || s[6] == ',' || s[6] == ' ')) {
         // "T const" -> "const T": T starts after the last '<' or ',' at this nesting level
         size_t b = o;
         int depth = 0;
         while (b > 0) {
            char c = out[b - 1];
            if (c == '>') depth++;
            else if (c == '<') { if (!depth) break; depth--; }
            else if (c == ',' && !depth) break;
            b--;
         }
         if (o + 6 < outSize) {
            memmove(out + b + 6, out + b, o - b);
            memcpy(out + b, "const ", 6);
            o += 6;
         }
         s += 5;                                              // skip " const"
         continue;
      }
      if ((*s == '*' || *s == '&') && o && out[o - 1] != ' ' && out[o - 1] != '*' && out[o - 1] != '&' && o + 2 < outSize)
         out[o++] = ' ';                                      // "void*" -> "void *"
      out[o++] = *s;
   }
   if (outSize)
      out[o] = 0;
   return o;
}

const char *port_rtti_name(const char *rawName, char *out, size_t outSize)
{
   int status = -1;
   // MinGW's typeinfo name may start with '*' (a local, non-unique type); the demangler wants it without.
   const char *mangled = (rawName && rawName[0] == '*') ? rawName + 1 : rawName;
   // __cxa_demangle allocates with malloc (in the game MDFmem.cpp's replacement once libc++abi is linked statically),
   // and the free() below goes to the same allocator.
   char *plain = mangled ? abi::__cxa_demangle(mangled, 0, 0, &status) : 0;
   const char *src = (status == 0 && plain) ? plain : (mangled ? mangled : "");
   borland_spelling(src, out, outSize);
   free(plain);
   return out;
}

// True when NAME is an Itanium type name as typeid(T).name() gives it under clang/MinGW: a class ("6Player"), a nested
// or namespaced class ("N6SimGui7ControlE"), or a local type ('*' first).  A plain class name a script passes
// ("Player", "SimGui::Control") is not one: an identifier never starts with a digit, and "N" + digit is no identifier
// the game registers.
static int port_is_mangled(const char *n)
{
   return n && (n[0] == '*' || (n[0] >= '0' && n[0] <= '9') || (n[0] == 'N' && n[1] >= '1' && n[1] <= '9'));
}

// The Borland class name for a typeid(T).name() of clang, as a pointer that stays valid for the whole run (each
// distinct raw name is converted once and kept; the game holds such pointers, e.g. Persistent::Base::getClassName).
// Any other text (already a plain name) comes back unchanged.
const char *port_rtti_class_name(const char *rawName)
{
   struct Entry { const char *raw; Entry *next; char name[1]; };
   static Entry *head = 0;
   if (!port_is_mangled(rawName))
      return rawName;
   for (Entry *e = head; e; e = e->next)
      if (e->raw == rawName || !strcmp(e->raw, rawName))
         return e->name;
   char buf[512];
   port_rtti_name(rawName, buf, sizeof buf);
   Entry *e = (Entry *)malloc(sizeof(Entry) + strlen(buf));
   if (!e)
      return rawName;
   e->raw = rawName;
   strcpy(e->name, buf);
   e->next = head;
   head = e;
   return e->name;
}
