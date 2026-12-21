// port_dead_vtable.cpp - for the clang/MinGW port only; compiled with the tree's flags (build.py link).
//
// GFXSubSurface (engine/Dgfx/inc/g_sub.h) declares _lock, _unlock, drawSurface and getRGBFormat (overrides of
// GFXSurface virtuals) and a constructor and create(); none of these six is defined anywhere in the tree, so no
// GFXSubSurface object can exist.  g_sub.cpp defines update, flip and _setPalette.
// Borland (-V, smart virtual tables) emitted a class's vtable only where a constructor needs it: never, for this class,
// so ilink32 saw no reference to the four undefined functions.  clang (Itanium C++ ABI) emits the vtable in the module
// that defines the key function (_setPalette, in g_sub.cpp), and that vtable names the four.
// They are defined here so that the vtable resolves.  They cannot be reached (no object of the class can be made); if
// one ever were, it stops with an AssertISV instead of running something. This is the one place where the clang link
// has a definition 1.004 does not have; see port/notes/LINK.md.
#include "g_sub.h"

void GFXSubSurface::_lock(const GFXLockMode)
{
   AssertISV(0, "port: GFXSubSurface::_lock is not defined in 1.004 (dead vtable)");
}

void GFXSubSurface::_unlock()
{
   AssertISV(0, "port: GFXSubSurface::_unlock is not defined in 1.004 (dead vtable)");
}

void GFXSubSurface::drawSurface(GFXSurface *, const RectI *, const Point2I *)
{
   AssertISV(0, "port: GFXSubSurface::drawSurface is not defined in 1.004 (dead vtable)");
}

Bool GFXSubSurface::getRGBFormat(RGBFormat *)
{
   AssertISV(0, "port: GFXSubSurface::getRGBFormat is not defined in 1.004 (dead vtable)");
   return FALSE;
}
