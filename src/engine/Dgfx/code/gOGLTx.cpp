//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------
#include "g_bitmap.h"
#include "g_pal.h"
#include "gfxMetrics.h"
#include "p_txcach.h"

#include "gOGLTx.h"
#include "gOGLSfc.h"
#include <gl/glu.h>

#ifdef DEBUG
#define OGL_ERROR_CHECK(line) while(checkOGLError(line));
#else
#define OGL_ERROR_CHECK(line) ;
#endif

UInt32 g_oglFrameKeyAccum   = 0;
UInt32 g_oglFrameKeyNum     = 0;
float  g_oglAverageFrameKey = 0.0f;

bool g_prefOGLAlwaysRGBA       = false;
bool g_prefOGLUse32BitTex      = false;
bool g_prefOGLNoPackedTex      = false;
bool g_prefOGLNoMipmapping     = false;

#if STARSIEGE_VERSION >= 1004
UInt32 g_totalNumBytes = 0;
#endif

UInt32 g_handleSearches  = 0;
UInt32 g_handleCompares  = 0;
float  g_handleSearchLen = 0.0f;



UInt32 g_texDownloadThisFrame = 0;
UInt32 g_lmDownloadThisFrame = 0;
UInt32 g_lmDownloadBytes     = 0;
UInt32 g_oglFrameKey = 1;
UInt32 g_oglEntriesTouched = 0;

namespace {

const GLuint SGIS_TEXTURE_0 = 0x835E;
const GLuint SGIS_TEXTURE_1 = 0x835F;

const GLenum GL_UNSIGNED_SHORT_5_5_5_1     = 0x8034;
const GLenum GL_UNSIGNED_SHORT_4_4_4_4     = 0x8033;
const GLenum GL_UNSIGNED_SHORT_1_5_5_5_REV = 0x8366;

const GLenum GL_BGRA                       = 0x80E1;

const GLenum GL_CLAMP_TO_EDGE              = 0x812F;

#ifndef COLOR_INDEX8_EXT
const GLuint COLOR_INDEX8_EXT = 0x80E5;
#endif


inline bool
checkOGLError(const int in_lineNo)
{
#ifdef DEBUG
   GLenum error = glGetError();
   if (error != GL_NO_ERROR) {
      AssertWarn(error == GL_NO_ERROR, avar("%s: real line: %d", OpenGL::translateOpenGLError(error), in_lineNo));
   }
   return error != GL_NO_ERROR;
#else
   return false;
#endif   
}

UInt32
getNextPow2(UInt32 size)
{
   int oneCount = 0;
   int shiftCount = -1;
   while(size) {
      if(size & 1)
         oneCount++;
      shiftCount++;
      size >>= 1;
   }
   if(oneCount > 1)
      shiftCount++;
   return (1 << shiftCount);
}

inline bool
isPow2(UInt32 size)
{
   return getNextPow2(size) == size;
}

#ifndef max
inline UInt32 
max(UInt32 one, UInt32 two)
{
   return one > two ? one : two;
}
#endif

} // namespace {}


namespace OpenGL {

UInt32            Surface::TextureCache::sm_currFlushNum        = 1;
#if STARSIEGE_VERSION >= 1004
char const* const Surface::TextureCache::sm_pMultiTextureExtStringARB = "GL_ARB_multitexture";
#else
char const* const Surface::TextureCache::sm_pMultiTextureExtStringARB = "GL_ARB_multitextureBOOGY";
char const* const Surface::TextureCache::sm_pMultiTextureExtStringSGI = "GL_SGIS_multitexture";
#endif
char const* const Surface::TextureCache::sm_pPackedPixelsExtString    = "GL_EXT_packed_pixels";
char const* const Surface::TextureCache::sm_pEdgeClampString          = "GL_EXT_texture_edge_clamp";

UInt32       Surface::TextureCache::sm_cacheMagic        = 0xDEAD;
const UInt32 Surface::TextureCache::csm_sizeIndices[6] = {    8,   16,   32,  64, 128, 256 };
#if STARSIEGE_VERSION >= 1004
// 1.004: one dynamic texture per arena
const UInt32 Surface::TextureCache::csm_cacheDSize[6]  = {    1,    1,    1,   1,   1,   1 };
#else
const UInt32 Surface::TextureCache::csm_cacheDSize[6]  = { 2048, 1024, 1024, 512,  32,   2 };
#endif


inline UInt32
Surface::TextureCache::getEntryArena(const GFXBitmap::CacheInfo& in_rCI)
{
   return (in_rCI.cacheDefined0 >> 16) & 0x000000FF;
}

inline Surface::TextureCache::DynamicCacheEntry*
Surface::TextureCache::getCacheEntry(const GFXBitmap::CacheInfo& in_rCI)
{
   DCEntryVector* pVector = &(m_dynamicEntries[getEntryArena(in_rCI)]);

   return &((*pVector)[in_rCI.cacheDefined0 & 0x0000FFFF]);
}

UInt32
Surface::TextureCache::getArena(const UInt32 in_dim) const
{
   for (int i = 0; i < sizeof(csm_sizeIndices) / sizeof(UInt32); i++) {
      if (in_dim <= csm_sizeIndices[i])
         return i;
   }
   AssertFatal(0, "Should never be here, texture dim too large");
   return 0xF00FF00F;
}


GLuint
Surface::TextureCache::getTexName(const GFXBitmap::CacheInfo& in_rCI) const
{
   // NOTE: Assumes that the cacheinfo is current.  MUST check before
   //  calling this function...
   //
   if ((in_rCI.bitmapSequenceNum & 0xfffffff0) == 0xfffffff0) {
      // Calback or lightmap.
      //
      DynamicCacheEntry* pEntry = const_cast<Surface::TextureCache *>(this)->getCacheEntry(in_rCI);
      return pEntry->texName;
   } else {
      // Normal.
      //
      return in_rCI.cacheDefined1;
   }
}

bool
Surface::TextureCache::isCurrentDynamic(const GFXBitmap::CacheInfo& in_rCI) const
{
   UInt32 cacheMagic = in_rCI.cacheDefined2 & 0x0000ffff;
   if (cacheMagic != sm_cacheMagic)
      return false;

   DynamicCacheEntry* pEntry = const_cast<Surface::TextureCache *>(this)->getCacheEntry(in_rCI);

   return (in_rCI.cacheDefined1 == pEntry->wrapNumber);
}

bool
Surface::TextureCache::isFromCurrentRound(const GFXBitmap::CacheInfo& in_rCI) const
{
   // Isn't callback?
   if (in_rCI.bitmapSequenceNum != 0xffffffff) {
      return in_rCI.cacheDefined0 == sm_currFlushNum;
   } else {
      return isCurrentDynamic(in_rCI);
   }
}

inline bool
Surface::TextureCache::isFromCurrentRoundLM(const GFXBitmap::CacheInfo& in_rCI) const
{
   return isCurrentDynamic(in_rCI);
}

//@WRITTEN 0x0063defc TextureCache::isCurrent
bool
Surface::TextureCache::isCurrent(GFXBitmap::CacheInfo& in_rCacheInfo)
{
   return isFromCurrentRound(in_rCacheInfo);
}

bool
Surface::TextureCache::isCurrentLM(GFXBitmap::CacheInfo& in_rCacheInfo)
{
   return isFromCurrentRoundLM(in_rCacheInfo);
}


//@WRITTEN 0x0063df1c TextureCache::TextureCache
Surface::TextureCache::TextureCache(Surface* io_pSurface)
 : m_pSurface(io_pSurface),
   m_currFrameKey(0),
   m_currNormalNames(128),
   m_gamma(1.0f),
   m_supportsPackedPixels(false),
   m_supportsEdgeClamp(false)
{
   sm_cacheMagic++; sm_pLive = this; GFXBitmap::sm_pDestroyHook = bitmapDestroyed;   // stable build: texture-name leak fix (end of file)
   m_missingTex    = false;   // stable build (missing textures): see gOGLTx.h
#line 234

   m_pPalette = NULL;
   clearState();

   m_pTranslationBuffer = new UInt8[256 * 256 * 4];

#if STARSIEGE_VERSION < 1004
   memset(&m_multiTexExtSGI, 0, sizeof(m_multiTexExtSGI));
#endif
   memset(&m_multiTexExtARB, 0, sizeof(m_multiTexExtARB));
   determineExtensions();

   // 1.003: no g_prefOGLNoPackedTex arm, the source format is always GL_RGBA, and the dummy texels are
   // zeroed, not 0xFF.  1.004 has the arm, the source format and the 0xFF.
   GLenum dstFmt;
   if (g_prefOGLUse32BitTex)
      dstFmt = GL_RGBA8;
#if STARSIEGE_VERSION >= 1004
   else {
      if (g_prefOGLNoPackedTex)
         dstFmt = GL_RGB;
      else
         dstFmt = GL_RGB5_A1;
   }

   GLenum srcFmt = GL_RGBA;
   if (g_prefOGLNoPackedTex)
      srcFmt = GL_RGB;
#else
   else
      dstFmt = GL_RGB5_A1;
#endif

   UInt8* pDummyData = new UInt8[256 * 256 * 4];
#if STARSIEGE_VERSION >= 1004
   memset(pDummyData, 0xFF, 256 * 256 * 2);
#else
   memset(pDummyData, 0, 256 * 256 * 2);
#endif

   for (int i = 0; i < sizeof(csm_sizeIndices) / sizeof(UInt32); i++) {
      DCEntryVector& rVector = m_dynamicEntries[i];

      rVector.setSize(csm_cacheDSize[i]);
      for (int j = 0; j < rVector.size(); j++) {
         DynamicCacheEntry& rCEntry = rVector[j];

         rCEntry.pNext = &(rVector[j + 1]);
         rCEntry.pPrev = &(rVector[j - 1]);
         rCEntry.wrapNumber = 1;

         glGenTextures(1, &rCEntry.texName);
         glBindTexture(GL_TEXTURE_2D, rCEntry.texName);
         glTexImage2D(GL_TEXTURE_2D,
                      0,
                      dstFmt,
                      csm_sizeIndices[i], csm_sizeIndices[i],
                      0,
#if STARSIEGE_VERSION >= 1004
                      srcFmt,
#else
                      GL_RGBA,
#endif
                      GL_UNSIGNED_BYTE,
                      pDummyData);

         rCEntry.frameKey   = 0xFFFFFFFF;
      }

#if STARSIEGE_VERSION >= 1004
      g_totalNumBytes += csm_sizeIndices[i] * csm_sizeIndices[i] * rVector.size() * 2;
#else
      // (no g_totalNumBytes tally here in the original body)
#endif

      rVector[rVector.size() - 1].pPrev = &(rVector[rVector.size() - 2]);
      rVector[rVector.size() - 1].pNext = NULL;
      rVector[0].pPrev = &m_freeListSentrys[i];

      m_freeListSentrys[i].pNext = &(rVector[0]);
      m_freeListSentrys[i].pPrev = (DynamicCacheEntry*)0xffffffff;

      m_inuseSentryHeads[i].pNext = &m_inuseSentryTails[i];
      m_inuseSentryHeads[i].pPrev = (DynamicCacheEntry*)0xffffffff;
      m_inuseSentryTails[i].pPrev = &m_inuseSentryHeads[i];
      m_inuseSentryTails[i].pNext = (DynamicCacheEntry*)0xffffffff;
   }
   delete [] pDummyData;
}

Surface::TextureCache::~TextureCache()
{
   AssertFatal(m_currNormalNames.size() == 0,
               "Cache hasn't been properly flushed!");

   delete [] m_pTranslationBuffer;
   m_pTranslationBuffer = 0;
   clearState();

   TextureNameVector tempNameVector;
   for (int i = 0; i < sizeof(csm_sizeIndices) / sizeof(UInt32); i++) {
      DCEntryVector& rVector = m_dynamicEntries[i];

      for (int j = 0; j < rVector.size(); j++) {
         tempNameVector.push_back(rVector[j].texName);
      }
   }
   glDeleteTextures(tempNameVector.size(),
                    tempNameVector.begin()); m_deadNames.clear(); if (sm_pLive == this) { sm_pLive = NULL; GFXBitmap::sm_pDestroyHook = NULL; }   // stable build: texture-name leak fix

   m_pSurface = NULL;
}

//@WRITTEN 0x0063e384 TextureCache::determineExtensions
void
Surface::TextureCache::determineExtensions()
{
   const char* pExtString = m_pSurface->m_pExtensionsString;

#if STARSIEGE_VERSION >= 1004
   // 1.004: ARB multitexture is the one bound
   if (strstr(pExtString, sm_pMultiTextureExtStringARB) != NULL) {
      m_multiTexExtARB.glMTexCoord2fv  = (void (__stdcall*)(GLenum, GLfloat*)) wglGetProcAddress("glMultiTexCoord2fvARB");
      m_multiTexExtARB.glMTexCoord4fv  = (void (__stdcall*)(GLenum, GLfloat*)) wglGetProcAddress("glMultiTexCoord4fvARB");
      m_multiTexExtARB.glActiveTexture = (void (__stdcall*)(GLenum))           wglGetProcAddress("glActiveTextureARB");
   }
#else
   // An ARB match loads nothing and skips the SGIS test; the ARB string is "GL_ARB_multitextureBOOGY", so
   // in practice only SGIS is ever bound.
   // No AssertISV follows the three lookups in the original body.
   if (strstr(pExtString, sm_pMultiTextureExtStringARB) != NULL) {
      // ARB Multitexture: not used
   } else if (strstr(pExtString, sm_pMultiTextureExtStringSGI) != NULL) {
      // SGIS Multitexture supported
      m_multiTexExtSGI.glMTexCoord2fv  = (void (__stdcall*)(GLenum, GLfloat*)) wglGetProcAddress("glMultiTexCoord2fvSGIS");
      m_multiTexExtSGI.glMTexCoord4fv  = (void (__stdcall*)(GLenum, GLfloat*)) wglGetProcAddress("glMultiTexCoord4fvSGIS");
      m_multiTexExtSGI.glSelectTexture = (void (__stdcall*)(GLenum))           wglGetProcAddress("glSelectTextureSGIS");
   }
#endif

   if (strstr(pExtString, sm_pPackedPixelsExtString) != NULL)
      m_supportsPackedPixels = true;
   else
      m_supportsPackedPixels = false;

   if (strstr(pExtString, sm_pEdgeClampString) != NULL)
      m_supportsEdgeClamp = true;
   else
      m_supportsEdgeClamp = false;
}

void
Surface::TextureCache::setTexMode(const GLenum in_mode0,
                                  const GLenum in_mode1)
{
   if (m_texUnitMode[0] != in_mode0) {
      setTexUnit(0);
      glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, in_mode0);
   }

   if (m_texUnitMode[1] != in_mode1) {
#if STARSIEGE_VERSION >= 1004
      if (supportsARBMultiTexture() == true) {
#else
      if (supportsSGIMultiTexture() == true) {
#endif
         setTexUnit(1);
         glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, in_mode1);
      }
   }

   m_texUnitMode[0] = in_mode0;
   m_texUnitMode[1] = in_mode1;
}

void
Surface::TextureCache::enableTexUnits(const bool in_texUnit0,
                                      const bool in_texUnit1)
{
   GeneralState desired0 = in_texUnit0 ? Enabled : Disabled;
   GeneralState desired1 = in_texUnit1 ? Enabled : Disabled;

   if (m_texUnitState[0] != desired0) {
      setTexUnit(0);
      if (in_texUnit0) {
         glEnable(GL_TEXTURE_2D);
      } else {
         glDisable(GL_TEXTURE_2D);
      }
   }

   if (m_texUnitState[1] != desired1) {
#if STARSIEGE_VERSION >= 1004
      if (supportsARBMultiTexture() == true) {
#else
      if (supportsSGIMultiTexture() == true) {
#endif
         setTexUnit(1);
         if (in_texUnit1) {
            glEnable(GL_TEXTURE_2D);
         } else {
            glDisable(GL_TEXTURE_2D);
         }
      }
   }
         
   m_texUnitState[0] = desired0;
   m_texUnitState[1] = desired1;
}

GLuint
Surface::TextureCache::chooseDynamicName(GFXBitmap::CacheInfo& in_rCacheInfo,
                                         const UInt32          in_arena)
{
   DynamicCacheEntry* pEntry;
   if (m_freeListSentrys[in_arena].pNext != NULL) {
      // Still a few textures left on the free list...
      //
      pEntry = m_freeListSentrys[in_arena].pNext;
      m_freeListSentrys[in_arena].pNext = pEntry->pNext;

      if (pEntry->pNext)
         pEntry->pNext->pPrev = &m_freeListSentrys[in_arena];

      pEntry->frameKey = m_currFrameKey;
   } else {
      // Reuse LRU
      //
      pEntry = m_inuseSentryTails[in_arena].pPrev;
      AssertFatal(pEntry != &m_inuseSentryHeads[in_arena], "Bogus!  Tail shouldn't point to head here");

      g_oglFrameKeyAccum += m_currFrameKey - pEntry->frameKey;
      g_oglFrameKeyNum++;

      pEntry->pPrev->pNext = pEntry->pNext;
      pEntry->pNext->pPrev = pEntry->pPrev;

      pEntry->wrapNumber++;
      pEntry->frameKey = m_currFrameKey;
   }
   AssertFatal(pEntry != NULL, "No Entry?");

   in_rCacheInfo.cacheDefined0 = ((in_arena << 16) & 0x00FF0000) |
                                 (pEntry - m_dynamicEntries[in_arena].begin()) & 0x0000FFFF;

   in_rCacheInfo.cacheDefined1 = pEntry->wrapNumber;
   in_rCacheInfo.cacheDefined2 = ((in_rCacheInfo.cacheDefined2 & 0xffff0000) |
                                  sm_cacheMagic);

   // Insert our entry at the head of the use list...
   //
   pEntry->pNext                      = m_inuseSentryHeads[in_arena].pNext;
   pEntry->pNext->pPrev               = pEntry;
   m_inuseSentryHeads[in_arena].pNext = pEntry;
   pEntry->pPrev                      = &m_inuseSentryHeads[in_arena];

   return pEntry->texName;
}

void
Surface::TextureCache::touchEntryIfNecessary(GFXBitmap::CacheInfo& in_rCacheInfo)
{
   if ((in_rCacheInfo.bitmapSequenceNum & 0xfffffff0) == 0xfffffff0) {
      // Necessary...
      if ((in_rCacheInfo.cacheDefined2 & 0x0000ffff) == sm_cacheMagic) {
         // Really necessary...
         DynamicCacheEntry* pEntry = getCacheEntry(in_rCacheInfo);
         UInt32         arenaIndex = getEntryArena(in_rCacheInfo);

         pEntry->pPrev->pNext = pEntry->pNext;
         pEntry->pNext->pPrev = pEntry->pPrev;

         pEntry->pNext                        = m_inuseSentryHeads[arenaIndex].pNext;
         pEntry->pPrev                        = &m_inuseSentryHeads[arenaIndex];
         pEntry->pNext->pPrev                 = pEntry;
         m_inuseSentryHeads[arenaIndex].pNext = pEntry;
      }
   }
}

void
Surface::TextureCache::cacheBitmap(const GFXBitmap*      in_pBitmap,
                                   GFXBitmap::CacheInfo& in_rCacheInfo,
                                   int                   in_texUnit,
                                   const bool            in_clampMode)
{
   AssertFatal(in_pBitmap != NULL, "Error, no bitmap");
   AssertFatal(in_pBitmap->getWidth() <= 256 && in_pBitmap->getHeight() <= 256,
               "Maximum width of bitmap is 256");

   GLenum magFilter, minFilter;

   if (isFromCurrentRound(in_rCacheInfo) == false) {
      setTexUnit(in_texUnit);
      if (in_rCacheInfo.bitmapSequenceNum != 0xffffffff) {
         // Bitmap has not been set in this cache round, download it
         m_currNormalNames.increment();
         GLuint& rName = m_currNormalNames.last();
         glGenTextures(1, &rName);

         in_rCacheInfo.cacheDefined0 = sm_currFlushNum;
         in_rCacheInfo.cacheDefined1 = rName;
         glBindTexture(GL_TEXTURE_2D, rName);
         m_currentTexName[in_texUnit] = rName;

         if ((in_pBitmap->attribute & BMA_TRANSPARENT) == 0) magFilter = GL_LINEAR;
         else                                                magFilter = GL_NEAREST;

         if (g_prefOGLNoMipmapping == false) {
            if (in_pBitmap->detailLevels != 1) minFilter = GL_LINEAR_MIPMAP_NEAREST;
            else                               minFilter = GL_LINEAR;
         } else {
            minFilter = GL_LINEAR;
         }

         if (supportsPackedPixels() == false || (g_prefOGLUse32BitTex || g_prefOGLNoPackedTex)) {
            if (in_pBitmap->attribute      & BMA_TRANSLUCENT) dumpOGLTextureAlpha(in_pBitmap, in_clampMode);
            else if (in_pBitmap->attribute & BMA_TRANSPARENT) dumpOGLTextureTransparent(in_pBitmap, in_clampMode);
            else                                              dumpOGLTextureNormal(in_pBitmap, in_clampMode);
         } else {
            dumpOGLTexturePacked(in_pBitmap,
                                 (in_pBitmap->attribute & BMA_TRANSPARENT) != 0,
                                 in_clampMode);
         }
      } else {
         // Ah, callback texture!
         //
         UInt32 arena = getArena(max(getNextPow2(in_pBitmap->getWidth()),
                                     getNextPow2(in_pBitmap->getHeight())));

         GLuint texName;
         texName = chooseDynamicName(in_rCacheInfo, arena);

         glBindTexture(GL_TEXTURE_2D, texName);
         m_currentTexName[in_texUnit] = texName;

         magFilter = GL_LINEAR;
         minFilter = GL_LINEAR;

         if (supportsPackedPixels() == false || (g_prefOGLUse32BitTex || g_prefOGLNoPackedTex)) {
            dumpOGLTextureNormalDyn(in_pBitmap, in_clampMode);
         } else {
            dumpOGLTexturePackedDyn(in_pBitmap, false, in_clampMode);
         }
      }
   }

   glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
   glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
}

#if STARSIEGE_VERSION >= 1004
// 1.004: a 16-bit bitmap, one level, always linear filtered
//@1004 0x0064da5c
void
Surface::TextureCache::cacheBitmap16(const GFXBitmap*      in_pBitmap,
                                     GFXBitmap::CacheInfo& in_rCacheInfo,
                                     int                   in_texUnit,
                                     const bool            in_clampMode)
{
   AssertFatal(in_pBitmap != NULL, "Error, no bitmap");

   GLenum magFilter, minFilter;

   if (isFromCurrentRound(in_rCacheInfo) == false) {
      setTexUnit(in_texUnit);

      m_currNormalNames.increment();
      GLuint& rName = m_currNormalNames.last();
      glGenTextures(1, &rName);

      in_rCacheInfo.cacheDefined0 = sm_currFlushNum;
      in_rCacheInfo.cacheDefined1 = rName;
      glBindTexture(GL_TEXTURE_2D, rName);
      m_currentTexName[in_texUnit] = rName;

      magFilter = GL_LINEAR;
      minFilter = GL_LINEAR;

      if (supportsPackedPixels() == false || (g_prefOGLUse32BitTex || g_prefOGLNoPackedTex))
         dumpOGLTextureNormal16(in_pBitmap, in_clampMode);
      else
         dumpOGLTexturePacked16(in_pBitmap, in_clampMode);
   }

   glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);
   glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
}
#endif

// Callbacks are never refreshed, we don't need to worry about them...
void
Surface::TextureCache::refreshBitmap(const GFXBitmap*      in_pBitmap,
                                     GFXBitmap::CacheInfo& in_rCacheInfo)
{
   AssertFatal(in_pBitmap != NULL, "Error, no bitmap");

   if (isFromCurrentRound(in_rCacheInfo) == false) {
      // Bitmap has not been set in this cache round, download it
      cacheBitmap(in_pBitmap, in_rCacheInfo, 0, true);
   } else {
      setTexUnit(0);
      glBindTexture(GL_TEXTURE_2D, getTexName(in_rCacheInfo));
      m_currentTexName[0] = getTexName(in_rCacheInfo);

      if (supportsPackedPixels() == false || (g_prefOGLUse32BitTex || g_prefOGLNoPackedTex)) {
         if (in_pBitmap->attribute      & BMA_TRANSLUCENT) refreshOGLTextureAlpha(in_pBitmap, true);
         else if (in_pBitmap->attribute & BMA_TRANSPARENT) refreshOGLTextureTransparent(in_pBitmap, true);
         else                                              refreshOGLTextureNormal(in_pBitmap, true);
      } else {
         refreshOGLTexturePacked(in_pBitmap,
                                 (in_pBitmap->attribute & BMA_TRANSPARENT) != 0,
                                 true);
      }
   }
}

#if STARSIEGE_VERSION >= 1004
//@1004 0x0064dc4c
void
Surface::TextureCache::refreshBitmap16(const GFXBitmap*      in_pBitmap,
                                       GFXBitmap::CacheInfo& in_rCacheInfo,
                                       const UInt32          texUnit)
{
   AssertFatal(in_pBitmap != NULL, "Error, no bitmap");

   if (isFromCurrentRound(in_rCacheInfo) == false) {
      cacheBitmap16(in_pBitmap, in_rCacheInfo, texUnit, false);
   } else {
      setTexUnit(texUnit);
      glBindTexture(GL_TEXTURE_2D, getTexName(in_rCacheInfo));
      m_currentTexName[texUnit] = getTexName(in_rCacheInfo);

      if (supportsPackedPixels() == false || (g_prefOGLUse32BitTex || g_prefOGLNoPackedTex))
         refreshOGLTextureNormal16(in_pBitmap, true);
      else
         refreshOGLTexturePacked16(in_pBitmap, true);
   }
}
#endif

bool
Surface::TextureCache::setTexture(GFXBitmap::CacheInfo& in_rCacheInfo, int in_texUnit)
{
   // stable build (missing textures): a null cache info (memstar 380ca8c, 1.004 0x64cf0c: edx == 0 "we are
   // missing a texture") keeps the texture bound before and flags the surface to draw untextured.
   if ((const void*)&in_rCacheInfo == NULL) {
      m_missingTex = true;
      return true;
   }
#line 678
   if (isFromCurrentRound(in_rCacheInfo) == false)
      return false;

   touchEntryIfNecessary(in_rCacheInfo);
   if (m_currentTexName[in_texUnit] == (int)getTexName(in_rCacheInfo))
      return true;

   // Bind the texture
   setTexUnit(in_texUnit);
   glBindTexture(GL_TEXTURE_2D, getTexName(in_rCacheInfo));
   m_currentTexName[in_texUnit] = getTexName(in_rCacheInfo);
   OGL_ERROR_CHECK(__LINE__);

   return true;
}

#if STARSIEGE_VERSION >= 1004
//@1004 0x0064dda0
bool
Surface::TextureCache::setTexture16(GFXBitmap::CacheInfo& in_rCacheInfo, int in_texUnit)
{
   if (isFromCurrentRound(in_rCacheInfo) == false)
      return false;

   touchEntryIfNecessary(in_rCacheInfo);
   if (m_currentTexName[in_texUnit] == (int)getTexName(in_rCacheInfo))
      return true;

   // Bind the texture
   setTexUnit(in_texUnit);
   glBindTexture(GL_TEXTURE_2D, getTexName(in_rCacheInfo));
   m_currentTexName[in_texUnit] = getTexName(in_rCacheInfo);
   OGL_ERROR_CHECK(__LINE__);

   return true;
}

// 1.004: bind a texture the caller named itself
//@1004 0x0064de30
bool
Surface::TextureCache::setTexture(const GLuint texName, int in_texUnit)
{
   if (m_currentTexName[in_texUnit] == texName)
      return true;

   setTexUnit(in_texUnit);
   glBindTexture(GL_TEXTURE_2D, texName);
   m_currentTexName[in_texUnit] = texName;
   OGL_ERROR_CHECK(__LINE__);

   return true;
}
#endif

bool
Surface::TextureCache::setLightmap(GFXBitmap::CacheInfo& in_rCacheInfo, int in_texUnit)
{
   if (isFromCurrentRoundLM(in_rCacheInfo) == false)
      return false;

   touchEntryIfNecessary(in_rCacheInfo);
   if (m_currentTexName[in_texUnit] == (int)getTexName(in_rCacheInfo))
      return true;

   // Bind the texture
   setTexUnit(in_texUnit);
   glBindTexture(GL_TEXTURE_2D, getTexName(in_rCacheInfo));
   m_currentTexName[in_texUnit] = getTexName(in_rCacheInfo);
   OGL_ERROR_CHECK(__LINE__);

   return true;
}

void
Surface::TextureCache::cacheLightmap(GFXLightMap*          io_pLightmap,
                                     GFXBitmap::CacheInfo& in_rCacheInfo,
                                     int                   in_texUnit)
{
   AssertFatal(io_pLightmap != NULL, "Error, no bitmap");

   if (isFromCurrentRoundLM(in_rCacheInfo) == false) {
      // Lightmap has not been set in this cache round, download it
      UInt32 realX = (io_pLightmap->size.x != 0) ? io_pLightmap->size.x : 256;
      UInt32 realY = (io_pLightmap->size.y != 0) ? io_pLightmap->size.y : 256;

      UInt32 arena = getArena(max(getNextPow2(realX),
                                  getNextPow2(realY)));
      GLuint name = chooseDynamicName(in_rCacheInfo, arena);

      setTexUnit(in_texUnit);
      glBindTexture(GL_TEXTURE_2D, name);
      m_currentTexName[in_texUnit] = getTexName(name);

      if (supportsPackedPixels() == false || (g_prefOGLUse32BitTex || g_prefOGLNoPackedTex))
         dumpOGLLightmap(io_pLightmap);
      else
         dumpOGLLightmapPacked(io_pLightmap);

      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      OGL_ERROR_CHECK(__LINE__);
   }
   OGL_ERROR_CHECK(__LINE__);
}

void
Surface::TextureCache::flushLightMap(GFXBitmap::CacheInfo& in_rCacheInfo)
{
   if (isFromCurrentRoundLM(in_rCacheInfo) == false)
      return;

   int name = getTexName(in_rCacheInfo);
   if (name == m_currentTexName[0]) m_currentTexName[0] = -1;
   if (name == m_currentTexName[1]) m_currentTexName[1] = -1;

   in_rCacheInfo.cacheDefined0 = 0xffffffff;
   in_rCacheInfo.cacheDefined1 = 0;
   in_rCacheInfo.cacheDefined2 = 0;
}

void
Surface::TextureCache::flushCache()
{
   sm_currFlushNum++;

   glDeleteTextures(m_currNormalNames.size(),
                    m_currNormalNames.begin());
   m_currNormalNames.clear(); m_deadNames.clear();   // stable build: texture-name leak fix: the queued names were among those just deleted
   OGL_ERROR_CHECK(__LINE__);

   for (int i = 0; i < sizeof(csm_sizeIndices) / sizeof(UInt32); i++) {
      while (m_inuseSentryHeads[i].pNext != &m_inuseSentryTails[i]) {
         DynamicCacheEntry* pEntry = m_inuseSentryHeads[i].pNext;

         pEntry->wrapNumber++;

         AssertFatal(pEntry->pPrev == &m_inuseSentryHeads[i], "Hrmph.");
         pEntry->pNext->pPrev        = pEntry->pPrev;
         m_inuseSentryHeads[i].pNext = pEntry->pNext;
         pEntry->pPrev               = &m_freeListSentrys[i];
         pEntry->pNext               = m_freeListSentrys[i].pNext;
         m_freeListSentrys[i].pNext  = pEntry;
         if (pEntry->pNext)
            pEntry->pNext->pPrev     = pEntry;
      }
   }

   clearState();
}

void
Surface::TextureCache::setGamma(const float in_gamma)
{
   AssertFatal(in_gamma != 0.0f, "bad gamma!");
   m_gamma = in_gamma;

   setPalette(m_pPalette);
}

void
Surface::TextureCache::setPalette(GFXPalette* in_pPalette)
{
   if (in_pPalette == NULL) {
      m_pPalette = NULL;
      return;
   }
   m_pPalette = in_pPalette;

   int i;
   GLubyte gammaMap[256];
   float oog = 1.0f / m_gamma;
   for (i = 0; i < 256; i++) {
#ifdef __clang__
      gammaMap[i] = GLubyte(pow((float(i) / 255.0f), oog) * 255.0f);
      port_fpu_ftol_1004();   // clang: 1.004 __ftol after pow (F87EXP left round-to-nearest) reloads 0x0F7F here
#else
      gammaMap[i] = GLubyte(pow((float(i) / 255.0f), oog) * 255.0f);
#endif
#line 851
   }

   for (i = 0; i < 16; i++) m_multiPalettes[i].paletteIndex = -3;

   for (i = 0; i < in_pPalette->numPalettes; i++) {
      m_multiPalettes[i].paletteIndex = m_pPalette->palette[i].paletteIndex;

      for (int j = 0; j < 256; j++) {
         PALETTEENTRY& rColor = m_pPalette->palette[i].color[j];

         m_multiPalettes[i].data[j * 4 + 0] = gammaMap[rColor.peRed];
         m_multiPalettes[i].data[j * 4 + 1] = gammaMap[rColor.peGreen];
         m_multiPalettes[i].data[j * 4 + 2] = gammaMap[rColor.peBlue];
         m_multiPalettes[i].data[j * 4 + 3] = rColor.peFlags;

         m_multiPalettes[i].dataTransparent[j * 4 + 0] = gammaMap[rColor.peRed];
         m_multiPalettes[i].dataTransparent[j * 4 + 1] = gammaMap[rColor.peGreen];
         m_multiPalettes[i].dataTransparent[j * 4 + 2] = gammaMap[rColor.peBlue];
         m_multiPalettes[i].dataTransparent[j * 4 + 3] = (j == 0 ? 0 : 255);

         if (m_pPalette->palette[i].paletteType == GFXPalette::ShadeHazePaletteType   ||
             m_pPalette->palette[i].paletteType == GFXPalette::AdditivePaletteType    ||
             m_pPalette->palette[i].paletteType == GFXPalette::SubtractivePaletteType ||
             m_pPalette->palette[i].paletteType == GFXPalette::NoRemapPaletteType) {
            // 5R - 5G - 5B - 1A
            //
            m_multiPalettes[i].dataPacked[j] = ((gammaMap[rColor.peRed]   << 8) & 0xF800) |
                                               ((gammaMap[rColor.peGreen] << 3) & 0x07C0) |
                                               ((gammaMap[rColor.peBlue]  >> 2) & 0x003E) |
                                               0x0001;
            m_multiPalettes[i].dataPackedTransparent[j] = ((gammaMap[rColor.peRed]   << 8) & 0xF800) |
                                                          ((gammaMap[rColor.peGreen] << 3) & 0x07C0) |
                                                          ((gammaMap[rColor.peBlue]  >> 2) & 0x003E) |
                                                          (j == 0 ? 0x0000 : 0x0001);
           
            m_multiPalettes[i].packedType            = GL_UNSIGNED_SHORT_5_5_5_1;
            m_multiPalettes[i].packedTransparentType = GL_UNSIGNED_SHORT_5_5_5_1;
         }
         else if (m_pPalette->palette[i].paletteType == GFXPalette::TranslucentPaletteType) {
            // 4R - 4G - 4B - 4A
            m_multiPalettes[i].dataPacked[j] = ((gammaMap[rColor.peRed]   << 8) & 0xF000) |
                                               ((gammaMap[rColor.peGreen] << 4) & 0x0F00) |
                                               ((gammaMap[rColor.peBlue]  >> 0) & 0x00F0) |
                                               ((rColor.peFlags >> 4)           & 0x000F);
            m_multiPalettes[i].dataPackedTransparent[j] = ((gammaMap[rColor.peRed]   << 8) & 0xF000) |
                                                          ((gammaMap[rColor.peGreen] << 4) & 0x0F00) |
                                                          ((gammaMap[rColor.peBlue]  >> 0) & 0x00F0) |
                                                          ((rColor.peFlags >> 4)           & 0x000F);

            m_multiPalettes[i].packedType            = GL_UNSIGNED_SHORT_4_4_4_4;
            m_multiPalettes[i].packedTransparentType = GL_UNSIGNED_SHORT_4_4_4_4;
         }
         else {
            AssertFatal(0, avar("Bad palette type: %d", m_pPalette->palette[i].paletteType));
         }
      }
   }
}


//------------------------------------------------------------------------------
//--------------------------------------
// Handle Cache Implementation
//--------------------------------------
//
HandleCacheEntry::HandleCacheEntry()
 : bitmapCacheInfo(0xffffffff)
{
   pLightmapCacheInfo = new GFXBitmap::CacheInfo(0xfffffffe);
   isTerrain = false;
   frameKey = 0;
}

HandleCacheEntry::~HandleCacheEntry()
{
   if (pLightmapCacheInfo && pLightmapCacheInfo->bitmapSequenceNum != 0xfffffffd)
      delete pLightmapCacheInfo;
   pLightmapCacheInfo = NULL;
}

inline UInt32
HandleCache::HashHandle(GFXTextureHandle in_tex)
{
   UInt32 k = (in_tex.key[0] >> 5) ^ ((in_tex.key[1] >> 11) ^ in_tex.key[1]);

   return k % m_entryTableSize;
}

inline bool
HandleCache::HandleEqual(const GFXTextureHandle& in_t1,
                         const GFXTextureHandle& in_t2)
{
   return (in_t1.key[0] == in_t2.key[0]) && (in_t1.key[1] == in_t2.key[1]);
}


void
HandleCache::touch(HandleCacheEntry* io_pEntry)
{
   io_pEntry->prev->next = io_pEntry->next;
   io_pEntry->next->prev = io_pEntry->prev;

   io_pEntry->next       = &m_freeListTail;
   io_pEntry->prev       = m_freeListTail.prev;
   io_pEntry->prev->next = io_pEntry;
   m_freeListTail.prev   = io_pEntry;

   if (io_pEntry->frameKey != g_oglFrameKey)
      g_oglEntriesTouched++;
   io_pEntry->frameKey = g_oglFrameKey;
}

HandleCacheEntry*
HandleCache::getFreeEntry(Surface::TextureCache* io_pTextureCache)
{
   HandleCacheEntry* ret = m_freeListHead.next;
   AssertFatal((ret->prev == &m_freeListHead) && (m_freeListHead.next == ret),
               "Error");
   touch(ret);

   if (ret->pLightmapCacheInfo->bitmapSequenceNum != 0xfffffffd) {
      io_pTextureCache->flushLightMap(*(ret->pLightmapCacheInfo));
      if(ret->pLMap!= NULL) {
         gfxLightMapCache.release(ret->pLMap);
         ret->pLMap = NULL;
      }

      delete ret->pLightmapCacheInfo;
   } else {
      // Terrain special lightmap
      ret->pLMap = NULL;
   }
   ret->pLightmapCacheInfo = new GFXBitmap::CacheInfo(0xfffffffe);
   ret->bitmapCacheInfo.clear();

   int index = HashHandle(ret->handle);
   HandleCacheEntry** walk = &m_entryTable[index];
   while (*walk)
   {
      if(*walk == ret)
      {
         *walk = ret->hashLink;
         break;
      }
      walk = &((*walk)->hashLink);
   }
   ret->hashLink = NULL;

   m_currentEntry = ret;
   return ret;
}

void HandleCache::HashInsert(HandleCacheEntry *tce)
{
   int index = HashHandle(tce->handle);
   tce->hashLink       = m_entryTable[index];
   m_entryTable[index] = tce;
}

Bool HandleCache::setTextureHandle(GFXTextureHandle handle)
{
   int index = HashHandle(handle);
   m_currentEntry = m_entryTable[index];

   int comp = 0;
   while (m_currentEntry) {
      comp++;
      if(HandleEqual(m_currentEntry->handle, handle))
         break;
      m_currentEntry = m_currentEntry->hashLink;
   }
   g_handleSearches++;
   g_handleCompares += comp;
   g_handleSearchLen = float(g_handleCompares) / float(g_handleSearches);

   if (m_currentEntry != NULL) {
      touch(m_currentEntry);
      return TRUE;
   }

   return FALSE;
}

HandleCache::HandleCache(int numHandles, int handleHashTableSize)
  : m_numHandles(numHandles)
{
   m_array = new HandleCacheEntry[m_numHandles];

   for(int i = 0; i < m_numHandles; i++) {
      m_array[i].next = m_array + i + 1;
      m_array[i].prev = m_array + i - 1;
      m_array[i].pLMap = NULL;
   }
   m_array[0].prev                = &m_freeListHead;
   m_array[m_numHandles - 1].next = &m_freeListTail;

   m_freeListHead.next = &m_array[0];
   m_freeListTail.prev = &m_array[m_numHandles - 1];

   m_freeListHead.prev = m_freeListTail.next = NULL;

   m_freeListHead.pLMap = (GFXLightMap*)0xffffffff;
   m_freeListTail.pLMap = (GFXLightMap*)0xffffffff;

   m_entryTableSize = handleHashTableSize;
   m_entryTable = new HandleCacheEntry*[m_entryTableSize];
   for(int j = 0; j < m_entryTableSize; j++)
      m_entryTable[j] = NULL;

   m_currentEntry = NULL;
}

HandleCache::~HandleCache()
{
   delete[] m_array;
   delete[] m_entryTable;
}

void HandleCache::flush()
{
   m_currentEntry = NULL;
   for(int i = 0; i < m_entryTableSize; i++)
      m_entryTable[i] = NULL;
   
   // Whip through and release all the lightmaps...
   //
   for (int j = 0; j < m_numHandles; j++) {
      HandleCacheEntry& rCEntry = m_array[j];
      AssertFatal(rCEntry.pLightmapCacheInfo != NULL, "No lmap cache info?");

      if (rCEntry.pLightmapCacheInfo->bitmapSequenceNum != 0xfffffffd) {
         // Not a terrain lightmap, we can flush this normally...
         //
         if (rCEntry.pLMap != NULL) {
            gfxLightMapCache.release(rCEntry.pLMap);
            rCEntry.pLMap = NULL;
         }

         rCEntry.pLightmapCacheInfo->clear();
      } else {
         // Terrain lightmap.  Don't release, replace CacheInfo with
         //  normal cacheinfo...
         //
         rCEntry.pLightmapCacheInfo = new GFXBitmap::CacheInfo(0xfffffffe);
         rCEntry.pLMap = NULL;
      }

      rCEntry.hashLink = NULL;
      rCEntry.bitmapCacheInfo.clear();
   }
}


//------------------------------------------------------------------------------
//-------------------------------------- Util dump functions...
//
//@WRITTEN 0x0063f6c4 TextureCache::dumpOGLTextureNormal
void
Surface::TextureCache::dumpOGLTextureNormal(const GFXBitmap* in_pBitmap,
                                            const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // We have to make sure that the widths are pow2s.
   int padWidth  = getNextPow2(in_pBitmap->getStride());
   int padHeight = getNextPow2(in_pBitmap->getHeight());

   // And dump.
   GLenum srcFmt = (g_prefOGLAlwaysRGBA ? GL_RGBA : GL_RGB);
   GLenum dstFmt;
   if (g_prefOGLAlwaysRGBA)
      if (g_prefOGLUse32BitTex)
         dstFmt = GL_RGBA8;
      else
         dstFmt = GL_RGBA4;
   else
      if (g_prefOGLUse32BitTex)
         dstFmt = GL_RGB8;
      else
#if STARSIEGE_VERSION >= 1004
         dstFmt = GL_RGB;
#else
         dstFmt = GL_RGB5;
#endif

   // Download the miplevels, translating as we go...
   //
   for (int i = 0; i < in_pBitmap->detailLevels; i++) {
      int padMipWidth  = (padWidth  >> i) == 0               ? 1 : (padWidth  >> i);
      int padMipHeight = (padHeight >> i) == 0               ? 1 : (padHeight >> i);
      int mipWidth     = (in_pBitmap->getStride() >> i) == 0 ? 1 : (in_pBitmap->getStride() >> i);
      int mipHeight    = (in_pBitmap->getHeight() >> i) == 0 ? 1 : (in_pBitmap->getHeight() >> i);

      // Translate
      int pixelMul = g_prefOGLAlwaysRGBA ? 4 : 3;

      for (Int32 y = 0; y < mipHeight; y++) {
         UInt8* pDest      = m_pTranslationBuffer + (y * padMipWidth * pixelMul);
         const UInt8* pSrc = in_pBitmap->pMipBits[i] + (y * mipWidth);

         for (Int32 x = 0; x < mipWidth; x++) {
            const UInt8* pSrcPal = &pMPCache->data[pSrc[x] * 4];

            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);

            if (g_prefOGLAlwaysRGBA == true)
               *(pDest++) = 255;
         }
      }

      glTexImage2D(GL_TEXTURE_2D,
                   i,
                   dstFmt,
                   padMipWidth, padMipHeight,
                   0,
                   srcFmt,
                   GL_UNSIGNED_BYTE,
                   m_pTranslationBuffer);
   }

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

#if STARSIEGE_VERSION >= 1004
// 1.004: a 16-bit (4444) bitmap expanded to 8 bits a channel, one level
//@1004 0x0064ef14
void
Surface::TextureCache::dumpOGLTextureNormal16(const GFXBitmap* in_pBitmap,
                                              const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   // And dump.
   GLenum srcFmt = GL_RGB;
   GLenum dstFmt;
   if (g_prefOGLAlwaysRGBA)
      if (g_prefOGLUse32BitTex)
         dstFmt = GL_RGBA8;
      else
         dstFmt = GL_RGBA4;
   else
      if (g_prefOGLUse32BitTex)
         dstFmt = GL_RGB8;
      else
         dstFmt = GL_RGB5;

   // Translate
   int pixelMul = g_prefOGLAlwaysRGBA ? 4 : 3;

   for (Int32 y = 0; y < in_pBitmap->getHeight(); y++) {
      UInt8* pDest        = m_pTranslationBuffer + (y * in_pBitmap->getWidth() * pixelMul);
      const UInt16* pSrc  = (const UInt16*)in_pBitmap->pMipBits[0] + (y * in_pBitmap->getWidth());

      for (Int32 x = 0; x < in_pBitmap->getWidth(); x++) {
         UInt16 color = pSrc[x];

         *(pDest++) = (((color >> 4) & 0xf0) | 0x0f) & 0xff;
         *(pDest++) = (((color >> 0) & 0xf0) | 0x0f) & 0xff;
         *(pDest++) = (((color << 4) & 0xf0) | 0x0f) & 0xff;

         if (g_prefOGLAlwaysRGBA == true)
            *(pDest++) = 255;
      }
   }

   glTexImage2D(GL_TEXTURE_2D,
                0,
                dstFmt,
                in_pBitmap->getWidth(), in_pBitmap->getHeight(),
                0,
                srcFmt,
                GL_UNSIGNED_BYTE,
                m_pTranslationBuffer);

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}
#endif

void
Surface::TextureCache::dumpOGLTextureNormalDyn(const GFXBitmap* in_pBitmap,
                                               const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // We have to make sure that the widths are pow2s.
   int padWidth  = in_pBitmap->getStride();
   int padHeight = in_pBitmap->getHeight();

   // And dump.
   GLenum srcFmt = (g_prefOGLAlwaysRGBA ? GL_RGBA : GL_RGB);

   // Download the miplevels, translating as we go...
   //
   int pixelMul = g_prefOGLAlwaysRGBA ? 4 : 3;

   for (Int32 y = 0; y < in_pBitmap->getHeight(); y++) {
      UInt8* pDest      = m_pTranslationBuffer + (y * padWidth * pixelMul);
      const UInt8* pSrc = in_pBitmap->pMipBits[0] + (y * in_pBitmap->getStride());

      for (Int32 x = 0; x < in_pBitmap->getWidth(); x++) {
         const UInt8* pSrcPal = &pMPCache->data[pSrc[x] * 4];

         *(pDest++) = *(pSrcPal++);
         *(pDest++) = *(pSrcPal++);
         *(pDest++) = *(pSrcPal++);

         if (g_prefOGLAlwaysRGBA == true)
            *(pDest++) = 255;
      }
   }

   glTexSubImage2D(GL_TEXTURE_2D,
                   0,
                   0, 0,
                   padWidth, padHeight,
                   srcFmt,
                   GL_UNSIGNED_BYTE,
                   m_pTranslationBuffer);

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

//@WRITTEN 0x0063fdd8 TextureCache::dumpOGLTextureAlpha
void
Surface::TextureCache::dumpOGLTextureAlpha(const GFXBitmap* in_pBitmap,
                                           const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // We have to make sure that the widths are pow2s.
   int padWidth  = getNextPow2(in_pBitmap->getStride());
   int padHeight = getNextPow2(in_pBitmap->getHeight());

   // Download the miplevels, translating as we go...
   //
   for (int i = 0; i < in_pBitmap->detailLevels; i++) {
      int padMipWidth  = (padWidth  >> i) == 0               ? 1 : (padWidth  >> i);
      int padMipHeight = (padHeight >> i) == 0               ? 1 : (padHeight >> i);
      int mipWidth     = (in_pBitmap->getStride() >> i) == 0 ? 1 : (in_pBitmap->getStride() >> i);
      int mipHeight    = (in_pBitmap->getHeight() >> i) == 0 ? 1 : (in_pBitmap->getHeight() >> i);

      // Translate
      for (Int32 y = 0; y < mipHeight; y++) {
         UInt8* pDest      = m_pTranslationBuffer + (y * padMipWidth * 4);
         const UInt8* pSrc = in_pBitmap->pMipBits[i] + (y * mipWidth);

         for (Int32 x = 0; x < mipWidth; x++) {
            const UInt8* pSrcPal = &pMPCache->data[pSrc[x] * 4];

            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
         }
      }

      // And dump.
      glTexImage2D(GL_TEXTURE_2D,
                   i,
#if STARSIEGE_VERSION >= 1004
                   (g_prefOGLUse32BitTex ? GL_RGBA8 : GL_RGBA),
#else
                   (g_prefOGLUse32BitTex ? GL_RGBA8 : GL_RGBA4),
#endif
                   padMipWidth, padMipHeight,
                   0,
                   GL_RGBA,
                   GL_UNSIGNED_BYTE,
                   m_pTranslationBuffer);
   }

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

//@WRITTEN 0x006401cc TextureCache::dumpOGLTextureTransparent
void
Surface::TextureCache::dumpOGLTextureTransparent(const GFXBitmap* in_pBitmap,
                                                 const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // We have to make sure that the widths are pow2s.
   int padWidth  = getNextPow2(in_pBitmap->getStride());
   int padHeight = getNextPow2(in_pBitmap->getHeight());

   // Download the miplevels, translating as we go...
   //
   for (int i = 0; i < in_pBitmap->detailLevels; i++) {
      int padMipWidth  = (padWidth  >> i) == 0               ? 1 : (padWidth  >> i);
      int padMipHeight = (padHeight >> i) == 0               ? 1 : (padHeight >> i);
      int mipWidth     = (in_pBitmap->getStride() >> i) == 0 ? 1 : (in_pBitmap->getStride() >> i);
      int mipHeight    = (in_pBitmap->getHeight() >> i) == 0 ? 1 : (in_pBitmap->getHeight() >> i);

      // Translate
      for (Int32 y = 0; y < mipHeight; y++) {
         UInt8* pDest      = m_pTranslationBuffer + (y * padMipWidth * 4);
         const UInt8* pSrc = in_pBitmap->pMipBits[i] + (y * mipWidth);

         for (Int32 x = 0; x < mipWidth; x++) {
            const UInt8* pSrcPal = &pMPCache->dataTransparent[pSrc[x] * 4];

            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
         }
      }

      // And dump.
      glTexImage2D(GL_TEXTURE_2D,
                   i,
#if STARSIEGE_VERSION >= 1004
                   (g_prefOGLUse32BitTex ? GL_RGBA8 : GL_RGBA),
#else
                   (g_prefOGLUse32BitTex ? GL_RGBA8 : GL_RGBA4),
#endif
                   padMipWidth, padMipHeight,
                   0,
                   GL_RGBA,
                   GL_UNSIGNED_BYTE,
                   m_pTranslationBuffer);
   }

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

void
Surface::TextureCache::dumpOGLLightmap(GFXLightMap* io_pLM)
{
   g_lmDownloadThisFrame++;
   AssertFatal(io_pLM != NULL, "No lightmap to dump");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   // Translate
   // And dump.
   int pixelMul = g_prefOGLAlwaysRGBA ? 4 : 3;

   GLenum srcFmt    = (g_prefOGLAlwaysRGBA ? GL_RGBA : GL_RGB);
   UInt32 realSizeX = (io_pLM->size.x ? io_pLM->size.x : 256);
   UInt32 realSizeY = (io_pLM->size.y ? io_pLM->size.y : 256);

   for (UInt32 y = 0; y < realSizeY; y++) {
      UInt8* pDest       = m_pTranslationBuffer + (y * realSizeX * pixelMul);
      const UInt16* pSrc = &(io_pLM->data) + (y * realSizeX);

      for (Int32 x = 0; x < (io_pLM->size.x ? io_pLM->size.x : 256); x++) {
         UInt16 color = pSrc[x];

         *(pDest++) = (((color >> 4) & 0xf0) | 0xf) & 0xff;
         *(pDest++) = (((color >> 0) & 0xf0) | 0xf) & 0xff;
         *(pDest++) = (((color << 4) & 0xf0) | 0xf) & 0xff;

         if (g_prefOGLAlwaysRGBA)
            *(pDest++) = 0xff;
      }
   }

   // And dump.
   glTexSubImage2D(GL_TEXTURE_2D,
                   0,
                   0, 0,
                   realSizeX, realSizeY,
                   srcFmt,
                   GL_UNSIGNED_BYTE,
                   m_pTranslationBuffer);

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
   }
}

void
Surface::TextureCache::refreshOGLTextureNormal(const GFXBitmap* in_pBitmap,
                                               const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // We have to make sure that the widths are pow2s.
   int padWidth  = getNextPow2(in_pBitmap->getStride());
   int padHeight = getNextPow2(in_pBitmap->getHeight());

   // And dump.
   GLenum srcFmt = (g_prefOGLAlwaysRGBA ? GL_RGBA : GL_RGB);

   // Download the miplevels, translating as we go...
   //
   for (int i = 0; i < in_pBitmap->detailLevels; i++) {
      int padMipWidth  = (padWidth  >> i) == 0               ? 1 : (padWidth  >> i);
      int padMipHeight = (padHeight >> i) == 0               ? 1 : (padHeight >> i);
      int mipWidth     = (in_pBitmap->getStride() >> i) == 0 ? 1 : (in_pBitmap->getStride() >> i);
      int mipHeight    = (in_pBitmap->getHeight() >> i) == 0 ? 1 : (in_pBitmap->getHeight() >> i);

      // Translate
      int pixelMul = g_prefOGLAlwaysRGBA ? 4 : 3;

      for (Int32 y = 0; y < mipHeight; y++) {
         UInt8* pDest      = m_pTranslationBuffer + (y * padMipWidth * pixelMul);
         const UInt8* pSrc = in_pBitmap->pMipBits[i] + (y * mipWidth);

         for (Int32 x = 0; x < mipWidth; x++) {
            const UInt8* pSrcPal = &pMPCache->data[pSrc[x] * 4];

            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);

            if (g_prefOGLAlwaysRGBA == true)
               *(pDest++) = 255;
         }
      }

      glTexSubImage2D(GL_TEXTURE_2D,
                      i,
                      0, 0,
                      padMipWidth, padMipHeight,
                      srcFmt,
                      GL_UNSIGNED_BYTE,
                      m_pTranslationBuffer);
   }

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

#if STARSIEGE_VERSION >= 1004
//@1004 0x00650140
void
Surface::TextureCache::refreshOGLTextureNormal16(const GFXBitmap* in_pBitmap,
                                                 const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   GLenum srcFmt = (g_prefOGLAlwaysRGBA ? GL_RGBA : GL_RGB);

   // Translate
   int pixelMul = g_prefOGLAlwaysRGBA ? 4 : 3;

   for (Int32 y = 0; y < in_pBitmap->getHeight(); y++) {
      UInt8* pDest        = m_pTranslationBuffer + (y * in_pBitmap->getHeight() * pixelMul);
      const UInt16* pSrc  = (const UInt16*)in_pBitmap->pMipBits[0] + (y * in_pBitmap->getWidth());

      for (Int32 x = 0; x < in_pBitmap->getWidth(); x++) {
         UInt16 color = pSrc[x];

         *(pDest++) = (((color >> 4) & 0xf0) | 0x0f) & 0xff;
         *(pDest++) = (((color >> 0) & 0xf0) | 0x0f) & 0xff;
         *(pDest++) = (((color << 4) & 0xf0) | 0x0f) & 0xff;

         if (g_prefOGLAlwaysRGBA == true)
            *(pDest++) = 255;
      }
   }

   glTexSubImage2D(GL_TEXTURE_2D,
                   0,
                   0, 0,
                   in_pBitmap->getWidth(), in_pBitmap->getHeight(),
                   srcFmt,
                   GL_UNSIGNED_BYTE,
                   m_pTranslationBuffer);

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}
#endif

void
Surface::TextureCache::refreshOGLTextureAlpha(const GFXBitmap* in_pBitmap,
                                              const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // We have to make sure that the widths are pow2s.
   int padWidth  = getNextPow2(in_pBitmap->getStride());
   int padHeight = getNextPow2(in_pBitmap->getHeight());

   // Download the miplevels, translating as we go...
   //
   for (int i = 0; i < in_pBitmap->detailLevels; i++) {
      int padMipWidth  = (padWidth  >> i) == 0               ? 1 : (padWidth  >> i);
      int padMipHeight = (padHeight >> i) == 0               ? 1 : (padHeight >> i);
      int mipWidth     = (in_pBitmap->getStride() >> i) == 0 ? 1 : (in_pBitmap->getStride() >> i);
      int mipHeight    = (in_pBitmap->getHeight() >> i) == 0 ? 1 : (in_pBitmap->getHeight() >> i);

      // Translate
      for (Int32 y = 0; y < mipHeight; y++) {
         UInt8* pDest      = m_pTranslationBuffer + (y * padMipWidth * 4);
         const UInt8* pSrc = in_pBitmap->pMipBits[i] + (y * mipWidth);

         for (Int32 x = 0; x < mipWidth; x++) {
            const UInt8* pSrcPal = &pMPCache->data[pSrc[x] * 4];

            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
         }
      }

      // And dump.
      glTexSubImage2D(GL_TEXTURE_2D,
                      i,
                      0, 0,
                      padMipWidth, padMipHeight,
                      GL_RGBA,
                      GL_UNSIGNED_BYTE,
                      m_pTranslationBuffer);
   }

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

void
Surface::TextureCache::refreshOGLTextureTransparent(const GFXBitmap* in_pBitmap,
                                                    const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // We have to make sure that the widths are pow2s.
   int padWidth  = getNextPow2(in_pBitmap->getStride());
   int padHeight = getNextPow2(in_pBitmap->getHeight());

   // Download the miplevels, translating as we go...
   //
   for (int i = 0; i < in_pBitmap->detailLevels; i++) {
      int padMipWidth  = (padWidth  >> i) == 0               ? 1 : (padWidth  >> i);
      int padMipHeight = (padHeight >> i) == 0               ? 1 : (padHeight >> i);
      int mipWidth     = (in_pBitmap->getStride() >> i) == 0 ? 1 : (in_pBitmap->getStride() >> i);
      int mipHeight    = (in_pBitmap->getHeight() >> i) == 0 ? 1 : (in_pBitmap->getHeight() >> i);

      // Translate
      for (Int32 y = 0; y < mipHeight; y++) {
         UInt8* pDest      = m_pTranslationBuffer + (y * padMipWidth * 4);
         const UInt8* pSrc = in_pBitmap->pMipBits[i] + (y * mipWidth);

         for (Int32 x = 0; x < mipWidth; x++) {
            const UInt8* pSrcPal = &pMPCache->dataTransparent[pSrc[x] * 4];

            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
            *(pDest++) = *(pSrcPal++);
         }
      }

      // And dump.
      glTexSubImage2D(GL_TEXTURE_2D,
                      i,
                      0, 0,
                      padMipWidth, padMipHeight,
                      GL_RGBA,
                      GL_UNSIGNED_BYTE,
                      m_pTranslationBuffer);
   }

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}


//------------------------------------------------------------------------------
//-------------------------------------- Packed Pixels ext.
//
void
Surface::TextureCache::dumpOGLTexturePacked(const GFXBitmap* in_pBitmap,
                                            bool             transparent,
                                            const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   // We have to make sure that the widths are pow2s.
   int padWidth  = getNextPow2(in_pBitmap->getStride());
   int padHeight = getNextPow2(in_pBitmap->getHeight());

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // And dump.
   GLenum srcFmt = transparent ? pMPCache->packedTransparentType : pMPCache->packedType;

   GLenum dstFmt;
   if (srcFmt == GL_UNSIGNED_SHORT_5_5_5_1)
      dstFmt = GL_RGB5_A1;
   else
      dstFmt = GL_RGBA4;

   // Download the miplevels, translating as we go...
   //
   for (int i = 0; i < in_pBitmap->detailLevels; i++) {
      int padMipWidth  = (padWidth  >> i) == 0               ? 1 : (padWidth  >> i);
      int padMipHeight = (padHeight >> i) == 0               ? 1 : (padHeight >> i);
      int mipWidth     = (in_pBitmap->getStride() >> i) == 0 ? 1 : (in_pBitmap->getStride() >> i);
      int mipHeight    = (in_pBitmap->getHeight() >> i) == 0 ? 1 : (in_pBitmap->getHeight() >> i);

      // Translate
      int pixelMul = 2;

      UInt16* pTable = transparent ? pMPCache->dataPackedTransparent : pMPCache->dataPacked;

      for (Int32 y = 0; y < mipHeight; y++) {
         UInt16* pDest     = (UInt16*)(m_pTranslationBuffer + (y * padMipWidth * pixelMul));
         const UInt8* pSrc = in_pBitmap->pMipBits[i] + (y * mipWidth);

         for (Int32 x = 0; x < mipWidth; x++) {
            *(pDest++) = pTable[pSrc[x]];
         }
      }

      glTexImage2D(GL_TEXTURE_2D,
                   i,
                   dstFmt,
                   padMipWidth, padMipHeight,
                   0,
                   GL_RGBA,
                   srcFmt,
                   m_pTranslationBuffer);
#if STARSIEGE_VERSION >= 1004
      g_totalNumBytes += padMipWidth * padMipHeight * 2;
#else
      // Starsiege 1.003's dumpOGLTexturePacked does not accumulate this counter.  The original
      // bytes run straight from the loop body into the increment, where the rebuild had
      //     load the padMipWidth ; multiply by padMipHeight ; double ; add to the global
      // first.  Same class of difference as the sendEvent(CreateSurface) line in
      // OpenGL::Surface::create: a statement 1.004 has and 1.003 does not.
#endif
   }

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

#if STARSIEGE_VERSION >= 1004
// 1.004: a 16-bit bitmap's 4444 texels, alpha moved from the top nibble to the bottom
//@1004 0x00650ebc
void
Surface::TextureCache::dumpOGLTexturePacked16(const GFXBitmap* in_pBitmap,
                                              const bool       in_clamp)
{
   g_texDownloadThisFrame++;

   memcpy(m_pTranslationBuffer, in_pBitmap->pMipBits[0],
          in_pBitmap->getWidth() * in_pBitmap->getHeight() * 2);

   UInt16* pTrans = (UInt16*)m_pTranslationBuffer;
   for (UInt32 i = 0; i < in_pBitmap->getWidth() * in_pBitmap->getHeight(); i++) {
      UInt16 color = *pTrans;
      *(pTrans++) = (color << 4) | (color >> 12);
   }

   GLenum srcFmt = GL_UNSIGNED_SHORT_4_4_4_4;
   GLenum dstFmt = GL_RGBA4;
   glTexImage2D(GL_TEXTURE_2D,
                0,
                dstFmt,
                in_pBitmap->getWidth(), in_pBitmap->getHeight(),
                0,
                GL_RGBA,
                srcFmt,
                m_pTranslationBuffer);

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}
#endif

void
Surface::TextureCache::dumpOGLTexturePackedDyn(const GFXBitmap* in_pBitmap,
                                               bool             transparent,
                                               const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   // We have to make sure that the widths are pow2s.
   int padWidth  = in_pBitmap->getWidth();
   int padHeight = in_pBitmap->getHeight();

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // And dump.
   GLenum srcFmt = transparent ? pMPCache->packedTransparentType : pMPCache->packedType;

   // Download the miplevels, translating as we go...
   // Translate
   //
   int pixelMul   = 2;
   UInt16* pTable = pMPCache->dataPacked;

   for (Int32 y = 0; y < in_pBitmap->getHeight(); y++) {
      UInt16* pDest     = (UInt16*)(m_pTranslationBuffer + (y * padWidth * pixelMul));
      const UInt8* pSrc = in_pBitmap->pMipBits[0] + (y * in_pBitmap->getStride());

      for (Int32 x = 0; x < padWidth; x++) {
         *(pDest++) = pTable[pSrc[x]];
      }
   }

   glTexSubImage2D(GL_TEXTURE_2D,
                   0,
                   0, 0,
                   padWidth, padHeight,
                   GL_RGBA,
                   srcFmt,
                   m_pTranslationBuffer);

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

//@WRITTEN 0x006419fc TextureCache::refreshOGLTexturePacked
void
Surface::TextureCache::refreshOGLTexturePacked(const GFXBitmap* in_pBitmap,
                                               bool             transparent,
                                               const bool       in_clamp)
{
   g_texDownloadThisFrame++;
   AssertFatal(in_pBitmap != NULL, "No bitmap to dump");
   AssertFatal(m_pPalette != NULL, "No palette set to cache");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   MPCacher* pMPCache = getMPCache(in_pBitmap->paletteIndex);

   // We have to make sure that the widths are pow2s.
   int padWidth  = getNextPow2(in_pBitmap->getStride());
   int padHeight = getNextPow2(in_pBitmap->getHeight());

   // And dump.
   GLenum srcFmt = transparent ? pMPCache->packedTransparentType : pMPCache->packedType;
   int pixelMul  = 2;
   UInt16* pTable = transparent ? pMPCache->dataPackedTransparent : pMPCache->dataPacked;

   // Download the miplevels, translating as we go...
   //
   for (int i = 0; i < in_pBitmap->detailLevels; i++) {
      int padMipWidth  = (padWidth  >> i) == 0               ? 1 : (padWidth  >> i);
      int padMipHeight = (padHeight >> i) == 0               ? 1 : (padHeight >> i);
      int mipWidth     = (in_pBitmap->getStride() >> i) == 0 ? 1 : (in_pBitmap->getStride() >> i);
      int mipHeight    = (in_pBitmap->getHeight() >> i) == 0 ? 1 : (in_pBitmap->getHeight() >> i);

      // Translate
      for (Int32 y = 0; y < mipHeight; y++) {
         UInt16* pDest     = (UInt16*)(m_pTranslationBuffer + (y * padMipWidth * pixelMul));
#if STARSIEGE_VERSION >= 1004
         // 1.004: each detail level from its own mip bits
         const UInt8* pSrc = in_pBitmap->pMipBits[i] + (y * mipWidth);
#else
         const UInt8* pSrc = in_pBitmap->pMipBits[0] + (y * mipWidth);
#endif

         for (Int32 x = 0; x < mipWidth; x++) {
            *(pDest++) = pTable[pSrc[x]];
         }
      }

      // And dump.
      glTexSubImage2D(GL_TEXTURE_2D,
                      i,
                      0, 0,
                      padMipWidth, padMipHeight,
                      GL_RGBA,
                      srcFmt,
                      m_pTranslationBuffer);
   }
   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}

#if STARSIEGE_VERSION >= 1004
//@1004 0x0065164c
void
Surface::TextureCache::refreshOGLTexturePacked16(const GFXBitmap* in_pBitmap,
                                                 const bool       in_clamp)
{
   g_texDownloadThisFrame++;

   memcpy(m_pTranslationBuffer, in_pBitmap->pMipBits[0],
          in_pBitmap->getWidth() * in_pBitmap->getHeight() * 2);

   UInt16* pTrans = (UInt16*)m_pTranslationBuffer;
   for (UInt32 i = 0; i < in_pBitmap->getWidth() * in_pBitmap->getHeight(); i++) {
      UInt16 color = *pTrans;
      *(pTrans++) = (color << 4) | (color >> 12);
   }

   glTexSubImage2D(GL_TEXTURE_2D,
                   0,
                   0, 0,
                   in_pBitmap->getWidth(), in_pBitmap->getHeight(),
                   GL_RGBA,
                   GL_UNSIGNED_SHORT_4_4_4_4,
                   m_pTranslationBuffer);

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP : GL_REPEAT);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, in_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT);
   }
}
#endif

void
Surface::TextureCache::dumpOGLLightmapPacked(GFXLightMap* io_pLM)
{
   g_lmDownloadThisFrame++;
   AssertFatal(io_pLM != NULL, "No lightmap to dump");
   AssertFatal(m_pTranslationBuffer != NULL, "No translation buffer!");

   // We have to make sure that the widths are pow2s.
   int realWidth  = io_pLM->size.x ? io_pLM->size.x : 256;
   int realHeight = io_pLM->size.y ? io_pLM->size.y : 256;

//   int padDim = max(getNextPow2(max(realWidth, realHeight)), 8);

   // Translate
   // And dump.
   int pixelMul = 2;

   for (Int32 y = 0; y < realHeight; y++) {
      UInt16* pDest      = (UInt16*)(m_pTranslationBuffer + (y * realWidth * pixelMul));
      const UInt16* pSrc = &(io_pLM->data) + (y * realWidth);
//      UInt16* pDest      = (UInt16*)(m_pTranslationBuffer + (y * padDim * pixelMul));
//      const UInt16* pSrc = &(io_pLM->data) + (y * realWidth);

      for (Int32 x = 0; x < realWidth; x++) {
         UInt16 color = pSrc[x];
         UInt16 newColor = ((color & 0x0f00) << 4) | 0x0800;
         newColor       |= ((color & 0x00f0) << 3) | 0x0040;
         newColor       |= ((color & 0x000f) << 2) | 0x0003;

         *(pDest++) = newColor;
      }
   }

//   GLenum dstFmt;
//   if (g_prefOGLUse32BitTex)
//      dstFmt = GL_RGBA8;
//   else
//      dstFmt = GL_RGB5;
//
//   // And dump.
//   glTexImage2D(GL_TEXTURE_2D,
//                0,
//                dstFmt,
//                padDim, padDim,
//                0,
//                GL_RGBA,
//                GL_UNSIGNED_SHORT_4_4_4_4,
//                m_pTranslationBuffer);
   glTexSubImage2D(GL_TEXTURE_2D,
                   0,
                   0, 0,
                   realWidth, realHeight,
                   GL_RGBA,
                   GL_UNSIGNED_SHORT_5_5_5_1,
                   m_pTranslationBuffer);

   if (supportsEdgeClamp() == false) {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
   } else {
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
   }

   g_lmDownloadBytes += (realWidth * realHeight * 2);
//   g_lmDownloadBytes += (padDim * padDim * 2);
}

} // namespace OpenGL

//------------------------------------------------------------------------------
// stable build: texture-name leak fix (the engine part only, without d3d11gl, statistics or
// texture-replacement parts).  1.004 gives every normal bitmap a GL name per cache round (cacheBitmap, cacheBitmap16:
// glGenTextures into m_currNormalNames) and deletes the names only in flushCache (flushTextureCache: a screen switch or a
// mission load).  A bitmap destroyed in play (a resource purged and loaded again) left its name and its texture in the driver
// until then.  Now ~GFXBitmap reports its CacheInfo (GFXBitmap::sm_pDestroyHook, set while an OpenGL TextureCache lives): a
// name of the current round is queued in m_deadNames and deleted after the frame (Surface::flip -> deleteDeadNames), so a
// draw of the frame that still names it is not affected; flushCache and the destructor drop the queue (its names are among
// m_currNormalNames).  Callback and lightmap entries (bitmapSequenceNum 0xfffffff?) are not bitmap names and are left alone.
#include <stdlib.h>

namespace OpenGL {

Surface::TextureCache* Surface::TextureCache::sm_pLive = NULL;

void
Surface::TextureCache::bitmapDestroyed(GFXBitmap::CacheInfo& io_rCacheInfo)
{
   if (sm_pLive != NULL)
      sm_pLive->releaseBitmapName(io_rCacheInfo);
}

void
Surface::TextureCache::releaseBitmapName(GFXBitmap::CacheInfo& io_rCacheInfo)
{
   if ((io_rCacheInfo.bitmapSequenceNum & 0xfffffff0) == 0xfffffff0)   // callback or lightmap: an arena entry
      return;
   if (io_rCacheInfo.cacheDefined0 != sm_currFlushNum)              // no name in this round
      return;
   GLuint name = io_rCacheInfo.cacheDefined1;
   m_deadNames.push_back(name);
   if (m_currentTexName[0] == int(name)) m_currentTexName[0] = -1;
   if (m_currentTexName[1] == int(name)) m_currentTexName[1] = -1;
   io_rCacheInfo.cacheDefined0 = 0xffffffff;
   io_rCacheInfo.cacheDefined1 = 0;
}

static int __cdecl cmpGLuint(const void* a, const void* b)
{
   GLuint x = *(const GLuint*)a, y = *(const GLuint*)b;
   return x < y ? -1 : (x > y ? 1 : 0);
}

void
Surface::TextureCache::deleteDeadNames()
{
   if (m_deadNames.size() == 0)
      return;
   // one pass: sort the queue, keep the names of m_currNormalNames not in it, delete those that are.  Only names found in
   // m_currNormalNames are deleted, so a name queued twice or not of this round is safe.
   GLuint* pDead = m_deadNames.begin();
   int     nDead = m_deadNames.size();
   qsort(pDead, nDead, sizeof(GLuint), cmpGLuint);
   TextureNameVector found;
   int keep = 0;
   for (int i = 0; i < m_currNormalNames.size(); i++) {
      GLuint name = m_currNormalNames[i];
      if (bsearch(&name, pDead, nDead, sizeof(GLuint), cmpGLuint) != NULL)
         found.push_back(name);
      else
         m_currNormalNames[keep++] = name;
   }
   m_currNormalNames.setSize(keep);
   m_deadNames.clear();
   if (found.size() != 0)
      glDeleteTextures(found.size(), found.begin());
}

} // namespace OpenGL
