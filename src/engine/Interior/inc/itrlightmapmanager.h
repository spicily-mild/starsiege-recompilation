//------------------------------------------------------------------------------
// Description
//    1.004: the Interior lightmaps for OpenGL, kept in shared texture pages.
//
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#ifndef _ITRLIGHTMAPMANAGER_H_
#define _ITRLIGHTMAPMANAGER_H_

#if STARSIEGE_VERSION >= 1004

//Includes
#include <base.h>
#include <tvector.h>
#include "gOGLSfc.h"

#ifdef __BORLANDC__
#pragma option -a4
#endif
#ifdef _MSC_VER
#pragma pack(push,4)
#endif

//------------------------------------------------------------------------------
// One manager for every interior: each instance adds its lightmaps under a key
//  (getCurrentKey() .. finishKey()), the manager packs them into square pages
//  that are downloaded to OpenGL as one texture each, and releaseKey() frees
//  an instance's pages again.
//
class ITRLightMapManager
{
  public:
   // Where one lightmap sits: its page and its rectangle in it
   //
   struct LightMap {
      UInt32 page;
      UInt32 key;
      UInt16 x;
      UInt16 y;
      UInt16 width;
      UInt16 height;
   };

   // A page: a square of 4444 texels, and its texture once downloaded
   //
   struct Page {
      GLuint  glName;
      UInt32  key;
      UInt16* data;
      UInt32  dim;
   };

   static const UInt32 csm_pageSize;

  private:
   Vector<LightMap> m_lightMaps;
   Vector<Page>     m_pages;

   UInt32 m_currentKey;
   Int32  m_currentPage;
   UInt32 m_currentX;
   UInt32 m_currentY;
   UInt32 m_maxY;

   static ITRLightMapManager* sm_pManager;

   static void surfaceEventCallback(const OpenGL::Surface::Event event,
                                    OpenGL::Surface*             pSurface,
                                    const unsigned long          data);

   ITRLightMapManager();

   void newPage();
   void compact(UInt32 key);
   void repack(Int32 first, Int32 last, UInt32 dim);
   void computeUsage();
   bool fits(Int32 first, Int32 last, UInt32 dim);

   LightMap* getLightMapInfo(UInt32 index);

  public:
   ~ITRLightMapManager();

   static ITRLightMapManager* get();

   void   flushTextures();

   UInt32 getCurrentKey();
   void   finishKey();
   void   releaseKey(UInt32 key);

   UInt32    addLightMap(UInt32 width, UInt32 height, const UInt16* data);
   LightMap* getLightMap(UInt32 index);

   GLuint getPageGLName(UInt32 page);
   UInt32 getPageDim(UInt32 page);
};

#ifdef __BORLANDC__
#pragma option -a.
#endif
#ifdef _MSC_VER
#pragma pack(pop)
#endif

#endif // STARSIEGE_VERSION >= 1004

#endif //_ITRLIGHTMAPMANAGER_H_
