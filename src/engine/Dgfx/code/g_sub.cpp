//================================================================
//	
// Initial Author: Mark Frohnmayer 
//	
// Description: Surface class for subsurfaces 
//	
// $Workfile:   g_sub.cpp  $
// $Revision:   1.3  $
// $Author  $
// $Modtime $
//
//================================================================

#include "g_sub.h"
#include "g_pal.h"


void GFXSubSurface::update(const RectI *)
{
   AssertFatal(TRUE, "GFXSubSurface::update: update is not a valid operation on a subsurface.");
}

void GFXSubSurface::flip()
{
   AssertFatal(TRUE, "GFXSubSurface::flip: flip is not a valid operation on a subsurface.");
}

//void GFXSubSurface::_setPalette(GFXPalette *in_pPal, Int32 in_start, Int32 in_count, Bool in_rsvPal)
Bool GFXSubSurface::_setPalette(GFXPalette *in_pPal, Int32 in_start, Int32 in_count, bool )
{
   AssertFatal(in_start >= 0 && in_start < 256, 
      "GFXSubSurface::setPalette: start out of range.");
   AssertFatal(in_count > 0 && in_count <= 256, 
      "GFXSubSurface::setPalette: count out of range.");
   AssertFatal( in_start+in_count <= 256, 
      "GFXSubSurface::setPalette: start+count out of range.");

   AssertFatal(in_pPal, "GFXSubSurface::setPalette: NULL argument for in_pPal is not allowed.");
	pPalette = in_pPal;
   extern void clearMultiPalette();
   clearMultiPalette();

	return TRUE;
}
