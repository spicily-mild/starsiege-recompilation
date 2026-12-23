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

#if STARSIEGE_VERSION >= 1004

#include <stdlib.h>
#include <string.h>
#include <ml.h>
#include "itrlightmapmanager.h"

const UInt32 ITRLightMapManager::csm_pageSize = 128;

ITRLightMapManager* ITRLightMapManager::sm_pManager = NULL;

//------------------------------------------------------------------------------
// The textures go when the surface flushes its cache or is deleted; the pages
//  stay, and are downloaded again when next asked for.
//
//@1004 0x006192c4
void
ITRLightMapManager::surfaceEventCallback(const OpenGL::Surface::Event event,
                                         OpenGL::Surface*,
                                         const unsigned long)
{
   if (event == OpenGL::Surface::FlushCache)
      get()->flushTextures();
   else if (event == OpenGL::Surface::DeleteSurface)
      get()->flushTextures();
}

//@1004 0x006192e4
ITRLightMapManager::ITRLightMapManager()
{
   m_currentKey  = 0;
   m_currentPage = -1;
   m_currentX    = 0;
   m_currentY    = 0;
   m_maxY        = 0;

   OpenGL::Surface::registerInterestFunction(surfaceEventCallback, 0);
}

//@1004 0x0061932c
ITRLightMapManager::~ITRLightMapManager()
{
   for (int i = 0; i < m_pages.size(); i++) {
      delete [] m_pages[i].data;
      m_pages[i].data = NULL;
   }

   m_currentKey  = 0;
   m_currentPage = -1;
   m_currentX    = 0;
   m_currentY    = 0;
   m_maxY        = 0;
}

//@1004 0x006193a8
ITRLightMapManager*
ITRLightMapManager::get()
{
   if (sm_pManager == NULL)
      sm_pManager = new ITRLightMapManager;
   return sm_pManager;
}

//@1004 0x006193d8
void
ITRLightMapManager::flushTextures()
{
   for (int i = 0; i < m_pages.size(); i++) {
      if (m_pages[i].glName != 0) {
         glDeleteTextures(1, &m_pages[i].glName);
         m_pages[i].glName = 0;
      }
   }
}

//@1004 0x00619410
UInt32
ITRLightMapManager::getCurrentKey()
{
   return m_currentKey;
}

//------------------------------------------------------------------------------
// The current key's lightmaps are all in: pack them tighter, and start the
//  next key on a fresh page.
//
//@1004 0x00619414
void
ITRLightMapManager::finishKey()
{
   compact(m_currentKey);
   m_currentKey++;
   m_currentY = m_maxY = csm_pageSize + 1;
   m_currentPage = -1;
}

//@1004 0x00619438
void
ITRLightMapManager::releaseKey(UInt32 key)
{
   for (Page* itr = m_pages.begin(); itr != m_pages.end(); ) {
      if (itr->key != key)
         itr++;
      else {
         if (itr->glName != 0)
            glDeleteTextures(1, &itr->glName);
         delete [] itr->data;
         m_pages.erase(itr);
      }
   }

   if (m_pages.size() == 0)
      m_lightMaps.clear();
}

//------------------------------------------------------------------------------
// Copy a lightmap into the current page, row by row; returns its index.
//
//@1004 0x006194cc
UInt32
ITRLightMapManager::addLightMap(UInt32 width, UInt32 height, const UInt16* data)
{
   if (m_currentPage < 0)
      newPage();

   if (m_currentX + width >= csm_pageSize) {
      m_currentX = 0;
      m_currentY = m_maxY;
   }
   if (m_currentY + height >= csm_pageSize)
      newPage();

   m_lightMaps.increment();
   m_lightMaps.last().page   = m_currentPage;
   m_lightMaps.last().key    = m_currentKey;
   m_lightMaps.last().x      = m_currentX;
   m_lightMaps.last().y      = m_currentY;
   m_lightMaps.last().width  = width;
   m_lightMaps.last().height = height;

   for (UInt32 i = 0; i < height; i++) {
      UInt16*       pDest = &m_pages[m_currentPage].data[(m_currentY + i) * csm_pageSize + m_currentX];
      const UInt16* pSrc  = &data[i * width];
      memcpy(pDest, pSrc, width * sizeof(UInt16));
   }

   m_currentX += width;
   if (m_currentY + height > m_maxY)
      m_maxY = m_currentY + height;

   return m_lightMaps.size() - 1;
}

//@1004 0x006195f4
ITRLightMapManager::LightMap*
ITRLightMapManager::getLightMap(UInt32 index)
{
   return &m_lightMaps[index];
}

//@1004 0x00619600
ITRLightMapManager::LightMap*
ITRLightMapManager::getLightMapInfo(UInt32 index)
{
   return &m_lightMaps[index];
}

//------------------------------------------------------------------------------
// A page's texture, downloaded with every other page that has none when it is
//  first asked for.
//
//@1004 0x0061960c
GLuint
ITRLightMapManager::getPageGLName(UInt32 page)
{
   if (m_pages[page].glName == 0) {
      UInt8* pBuffer = new UInt8[csm_pageSize * csm_pageSize * 3];

      for (int i = 0; i < m_pages.size(); i++) {
         if (m_pages[i].glName != 0)
            continue;

         for (UInt32 y = 0; y < m_pages[i].dim; y++) {
            UInt8*        pDest = pBuffer + (y * m_pages[i].dim * 3);
            const UInt16* pSrc  = m_pages[i].data + (y * m_pages[i].dim);

            for (UInt32 x = 0; x < m_pages[i].dim; x++) {
               UInt16 color = pSrc[x];

               *(pDest++) = (((color >> 4) & 0xf0) | 0xf) & 0xff;
               *(pDest++) = (((color >> 0) & 0xf0) | 0xf) & 0xff;
               *(pDest++) = (((color << 4) & 0xf0) | 0xf) & 0xff;
            }
         }

         glGenTextures(1, &m_pages[i].glName);
         glBindTexture(GL_TEXTURE_2D, m_pages[i].glName);
         glTexImage2D(GL_TEXTURE_2D,
                      0,
                      GL_RGB,
                      m_pages[i].dim, m_pages[i].dim,
                      0,
                      GL_RGB,
                      GL_UNSIGNED_BYTE,
                      pBuffer);
         glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
         glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      }

      delete [] pBuffer;
   }

   return m_pages[page].glName;
}

//@1004 0x006197b8
UInt32
ITRLightMapManager::getPageDim(UInt32 page)
{
   return m_pages[page].dim;
}

//@1004 0x006197c4
void
ITRLightMapManager::newPage()
{
   m_pages.increment();
   m_currentPage = m_pages.size() - 1;

   m_pages.last().glName = 0;
   m_pages.last().key    = m_currentKey;
   m_pages.last().data   = new UInt16[csm_pageSize * csm_pageSize];
   m_pages.last().dim    = csm_pageSize;

   m_currentX = 0;
   m_currentY = 0;
   m_maxY     = 0;
}

//------------------------------------------------------------------------------
// Repack a key's lightmaps into the smallest pages that hold them, and free
//  the pages they were added to.
//
//@1004 0x00619858
void
ITRLightMapManager::compact(UInt32 key)
{
   UInt32 first = 0xffffffff;
   UInt32 last  = m_lightMaps.size() - 1;
   for (LightMap* itr = m_lightMaps.begin(); itr != m_lightMaps.end(); itr++) {
      if (itr->key == key) {
         first = itr - m_lightMaps.begin();
         break;
      }
   }

   while (first < last) {
      if (fits(first, last, 32) == true) {
         repack(first, last, 32);
         first = last;
      } else if (fits(first, last, 64) == true) {
         repack(first, last, 64);
         first = last;
      } else if (fits(first, last, 128) == true) {
         repack(first, last, 128);
         first = last;
      } else {
         // the most that still fit in one full page
         UInt32 low  = first;
         UInt32 high = last - 1;
         while (low != high) {
            UInt32 mid = (low + high) >> 1;
            if (fits(first, mid, 128) == true) {
               if (low != mid)
                  low = mid;
               else
                  high = low;
            } else {
               if (high != mid)
                  high = mid;
               else
                  high = low;
            }
         }
         repack(first, low, 128);
         first = low + 1;
      }
   }

   Int32  firstPage = -1;
   UInt32 numPages  = 0;
   int i;
   for (i = 0; i < m_pages.size(); i++) {
      if (m_pages[i].key == key) {
         if (firstPage == -1)
            firstPage = i;
         numPages++;
      }
   }

   for (i = 0; i < m_lightMaps.size(); i++) {
      if (m_lightMaps[i].page >= firstPage + numPages)
         m_lightMaps[i].page -= numPages;
   }

   for (i = numPages; i != 0; i--) {
      Page& page = m_pages[firstPage];
      if (page.glName != 0)
         glDeleteTextures(1, &page.glName);
      delete [] page.data;
      page.data = NULL;
      m_pages.erase(firstPage);
   }

   for (i = 0; i < m_pages.size(); i++)
      m_pages[i].key &= ~0x80000000;

   computeUsage();
}

//@1004 0x00619a9c
static int _USERENTRY
compareSizes(const void* a, const void* b)
{
   const Point2I* pA = (const Point2I*) a;
   const Point2I* pB = (const Point2I*) b;

   if (pA->y != pB->y)
      return pB->y - pA->y;
   return pB->x - pA->x;
}

//@1004 0x00619ac4
static int _USERENTRY
compareLightMaps(const void* a, const void* b)
{
   const Int32* pIndexA = (const Int32*) a;
   const Int32* pIndexB = (const Int32*) b;

   ITRLightMapManager* pManager = ITRLightMapManager::get();
   ITRLightMapManager::LightMap* pA = pManager->getLightMap(*pIndexA);
   ITRLightMapManager::LightMap* pB = pManager->getLightMap(*pIndexB);

   if (pA->height != pB->height)
      return pB->height - pA->height;
   return pB->width - pA->width;
}

//------------------------------------------------------------------------------
// Lightmaps first..last into a new page of dim x dim, in rows, the tallest
//  first.  The new page carries the key with its high bit set until compact()
//  has freed the old ones.
//
//@1004 0x00619b14
void
ITRLightMapManager::repack(Int32 first, Int32 last, UInt32 dim)
{
   Vector<Int32> order;
   for (Int32 i = first; i <= last; i++)
      order.push_back(i);
   Int32 count = last - first + 1;     // never read, as computeUsage()'s sums
   qsort(order.address(), order.size(), sizeof(Int32), compareLightMaps);

   m_pages.increment();
   m_pages.last().glName = 0;
   m_pages.last().key    = m_currentKey | 0x80000000;
   m_pages.last().data   = new UInt16[dim * dim];
   m_pages.last().dim    = dim;

   UInt32 x    = 0;
   UInt32 y    = 0;
   UInt32 maxY = 0;
   while (order.size() != 0) {
      LightMap* pFirst = getLightMapInfo(order[0]);

      Int32 lastSame = 0;
      Int32 j;
      for (j = 1; j < order.size(); j++) {
         if (getLightMapInfo(order[j])->height != pFirst->height)
            break;
         lastSame = j;
      }

      Int32 pick = -1;
      for (j = 0; j <= lastSame; j++) {
         if (getLightMapInfo(order[j])->width + x < dim) {
            pick = j;
            break;
         }
      }
      if (pick == -1) {
         y    = maxY;
         x    = 0;
         pick = 0;
      }

      LightMap* pLightMap = getLightMapInfo(order[pick]);
      for (int row = 0; row < pLightMap->height; row++) {
         UInt16* pSrc  = m_pages[pLightMap->page].data +
                         (pLightMap->y + row) * m_pages[pLightMap->page].dim + pLightMap->x;
         UInt16* pDest = m_pages.last().data + (y + row) * dim + x;
         memcpy(pDest, pSrc, pLightMap->width * sizeof(UInt16));
      }

      pLightMap->page = m_pages.size() - 1;
      pLightMap->x    = x;
      pLightMap->y    = y;

      x += pLightMap->width;
      if (pLightMap->height + y > maxY)
         maxY = pLightMap->height + y;

      order.erase(pick);
   }
}

//@1004 0x00619d98
void
ITRLightMapManager::computeUsage()
{
   UInt32 used = 0;
   int i;
   for (i = 0; i < m_lightMaps.size(); i++)
      used += m_lightMaps[i].width * m_lightMaps[i].height;
   UInt32 total = 0;
   for (i = 0; i < m_pages.size(); i++)
      total += m_pages[i].dim * m_pages[i].dim;
}

//------------------------------------------------------------------------------
// Would lightmaps first..last go into one page of dim x dim?  The same rows
//  as repack(), on their sizes only.
//
//@1004 0x00619dc8
bool
ITRLightMapManager::fits(Int32 first, Int32 last, UInt32 dim)
{
   Vector<Point2I> sizes;
   sizes.setSize(last - first + 1);
   for (Int32 i = first; i <= last; i++) {
      sizes[i - first].x = m_lightMaps[i].width;
      sizes[i - first].y = m_lightMaps[i].height;
   }
   qsort(sizes.address(), sizes.size(), sizeof(Point2I), compareSizes);

   UInt32 x    = 0;
   UInt32 y    = 0;
   UInt32 maxY = 0;
   while (sizes.size() != 0) {
      Int32 lastSame = 0;
      for (Int32 j = 1; j < sizes.size(); j++) {
         if (sizes[j].y != sizes[0].y)
            break;
         lastSame = j;
      }

      Int32 pick = -1;
      for (Int32 j = 0; j <= lastSame; j++) {
         if (sizes[j].x + x < dim) {
            pick = j;
            break;
         }
      }
      if (pick == -1) {
         x    = 0;
         y    = maxY;
         pick = 0;
      }

      if (sizes[pick].y + y >= dim)
         return false;

      x += sizes[pick].x;
      if (sizes[pick].y + y > maxY)
         maxY = sizes[pick].y + y;

      sizes.erase(pick);
   }

   return true;
}

#endif // STARSIEGE_VERSION >= 1004
