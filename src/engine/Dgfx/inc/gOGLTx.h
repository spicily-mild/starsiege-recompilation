//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#ifndef _GOGLTX_H_
#define _GOGLTX_H_

//Includes
#include <windows.h>
#include <gl/gl.h>
#include <base.h>
#include "g_types.h"
#include "gOGLSfc.h"

#ifdef SS_BORLANDC
#pragma option -a4
#endif
#ifdef _MSC_VER
#pragma pack(push,4)
#endif

/* SGIS_multitexture -- the extension Starsiege.exe actually uses */
#ifndef GL_TEXTURE0_SGIS
#define GL_TEXTURE0_SGIS                    0x835E
#define GL_TEXTURE1_SGIS                    0x835F
#endif

#if STARSIEGE_VERSION >= 1004
/* ARB_multitexture: 1.004 binds it in place of SGIS_multitexture */
#ifndef GL_TEXTURE0_ARB
#define GL_TEXTURE0_ARB                     0x84C0
#define GL_TEXTURE1_ARB                     0x84C1
#endif
#endif



class  GFXBitmap;
#ifndef __clang__   // a forward declaration with a nested name: Borland takes it, clang refuses it
struct GFXBitmap::CacheInfo;
#endif
#line 46
struct GFXLightMap;
class  GFXPalette;
#if STARSIEGE_VERSION >= 1004
class  ITRRender;
#endif

namespace OpenGL {


//------------------------------------------------------------------------------
//-------------------------------------- TextureCache
//
class Surface::TextureCache
{

   static char const* const sm_pMultiTextureExtStringARB;
#if STARSIEGE_VERSION < 1004
   static char const* const sm_pMultiTextureExtStringSGI;
#endif
   static char const* const sm_pPackedPixelsExtString;
   static char const* const sm_pEdgeClampString;

   static UInt32 sm_cacheMagic;

   // Extension function structures.
   //
  public:
#if STARSIEGE_VERSION < 1004
   // Restored from Starsiege.exe: the original OpenGL::Surface::TextureCache carries this
   // struct and this revision of the source has it commented out, which makes every member
   // after it sit 12 bytes low.
   struct {
      void (__stdcall* glMTexCoord2fv) (GLenum, GLfloat*);
      void (__stdcall* glMTexCoord4fv) (GLenum, GLfloat*);
      void (__stdcall* glSelectTexture)(GLenum);
   } m_multiTexExtSGI;
#endif

   // 1.004 drops SGIS_multitexture and binds ARB_multitexture here (rbgfx.lib's records name
   // the third pointer glActiveTexture).
   struct {
      void (__stdcall* glMTexCoord2fv) (GLenum, GLfloat*);
      void (__stdcall* glMTexCoord4fv) (GLenum, GLfloat*);
#if STARSIEGE_VERSION >= 1004
      void (__stdcall* glActiveTexture)(GLenum);
#else
      void (__stdcall* glSelectTexture)(GLenum);
#endif
   } m_multiTexExtARB;

   bool m_supportsPackedPixels;
   bool m_supportsEdgeClamp;

   enum GeneralState {
      Disabled = 0,
      Enabled,
      Undetermined
   };
  
  private:
   void dumpOGLTextureNormal(const GFXBitmap*, const bool clamp);
#if STARSIEGE_VERSION >= 1004
   void dumpOGLTextureNormal16(const GFXBitmap*, const bool clamp);
#endif
   void dumpOGLTextureNormalDyn(const GFXBitmap*, const bool clamp);
   void dumpOGLTextureAlpha(const GFXBitmap*, const bool clamp);
   void dumpOGLTextureTransparent(const GFXBitmap*, const bool clamp);
   void dumpOGLLightmap(GFXLightMap*);

   void refreshOGLTextureNormal(const GFXBitmap*, const bool clamp);
#if STARSIEGE_VERSION >= 1004
   void refreshOGLTextureNormal16(const GFXBitmap*, const bool clamp);
#endif
   void refreshOGLTextureAlpha(const GFXBitmap*, const bool clamp);
   void refreshOGLTextureTransparent(const GFXBitmap*, const bool clamp);

   void dumpOGLTexturePacked(const GFXBitmap*, bool transparent, const bool clamp);
#if STARSIEGE_VERSION >= 1004
   void dumpOGLTexturePacked16(const GFXBitmap*, const bool clamp);
#endif
   void dumpOGLTexturePackedDyn(const GFXBitmap*, bool transparent, const bool clamp);
   void refreshOGLTexturePacked(const GFXBitmap*, bool transparent, const bool clamp);
#if STARSIEGE_VERSION >= 1004
   void refreshOGLTexturePacked16(const GFXBitmap*, const bool clamp);
#endif
   void dumpOGLLightmapPacked(GFXLightMap*);

   bool isFromCurrentRound(const GFXBitmap::CacheInfo&) const;
   bool isFromCurrentRoundLM(const GFXBitmap::CacheInfo&) const;
   bool isCurrentDynamic(const GFXBitmap::CacheInfo& in_rCI) const;
   GLuint getTexName(const GFXBitmap::CacheInfo& in_rCI) const;

   GLuint chooseDynamicName(GFXBitmap::CacheInfo& in_rCacheInfo,
                            const UInt32          in_arenaIndex);

  public:
   void touchEntryIfNecessary(GFXBitmap::CacheInfo& in_rCacheInfo);

  protected:
   static UInt32 sm_currFlushNum;

   UInt32        m_currFrameKey;

   GeneralState m_texUnitState[2];
   GLenum       m_texUnitMode[2];
   GLenum       m_srcBlend;
   GLenum       m_dstBlend;
   GeneralState m_transpEnabled;
   GeneralState m_zTestEnabled;
   GeneralState m_zWriteEnabled;
   GLenum       m_zMode;
   GeneralState m_fogEnabled;

   int          m_currentTexUnit;
   int          m_currentTexName[2];
   void setTexUnit(int u);
#if STARSIEGE_VERSION >= 1004
   // gOGLFn.cpp's interior pass binds the hack lightmap itself
   friend void EmitPoly2PassITRHack(Surface*);
   friend class ::ITRRender;     // its renderers bind the lightmap pages behind the cache's back
#endif

   UInt8*       m_pTranslationBuffer;

   typedef Vector<GLuint> TextureNameVector;
   TextureNameVector m_currNormalNames; TextureNameVector m_deadNames; public: static TextureCache* sm_pLive; static void bitmapDestroyed(GFXBitmap::CacheInfo&); void releaseBitmapName(GFXBitmap::CacheInfo&); void deleteDeadNames(); protected:   // stable build: texture-name leak fix (gOGLTx.cpp)

   struct DynamicCacheEntry {
      DynamicCacheEntry* pPrev;
      DynamicCacheEntry* pNext;

      UInt32             frameKey;

      UInt32             wrapNumber;
      GLuint             texName;
   };

   typedef Vector<DynamicCacheEntry> DCEntryVector;
   
   static const UInt32 csm_sizeIndices[6];
   static const UInt32 csm_cacheDSize[6];
   
   DCEntryVector     m_dynamicEntries[6];

   DynamicCacheEntry m_freeListSentrys[6];
   DynamicCacheEntry m_inuseSentryHeads[6];
   DynamicCacheEntry m_inuseSentryTails[6];
   
   void refreshOGLTexture(const GFXBitmap*);

   DynamicCacheEntry* getCacheEntry(const GFXBitmap::CacheInfo& in_rCI);
   UInt32             getEntryArena(const GFXBitmap::CacheInfo& in_rCI);
   UInt32             getArena(const UInt32 in_dim) const;

   //-------------------------------------- Palette elements
  public:
   void setPalette(GFXPalette* in_pPalette);
   void setGamma(const float in_gamma);

   struct MPCacher {
      GLubyte data[256*4];
      GLubyte dataTransparent[256*4];
      GLushort dataPacked[256];
      GLushort dataPackedTransparent[256];
      GLenum  packedType;
      GLenum  packedTransparentType;
      Int32   paletteIndex;
   };

   float       m_gamma;

  private:
   GFXPalette* m_pPalette;

   MPCacher m_multiPalettes[16];

   MPCacher* getMPCache(const Int32 in_palIndex);

   void determineExtensions();

   Surface* m_pSurface;
   // stable build (missing textures): a polygon whose bitmap is missing (null bitmap / no callback) leaves the
   // previous texture bound and draws untextured. memstar 380ca8c (1.004 0x64cf0c missingTexSurface) in source form.
   bool   m_missingTex;
#line 227
  public:
   void   setMissingTex(const bool in_missing) { m_missingTex = in_missing; }
   bool   takeMissingTex()       { const bool m = m_missingTex; m_missingTex = false; return m; }
#line 228
   TextureCache(Surface*);
   ~TextureCache();

#if STARSIEGE_VERSION < 1004
   bool supportsSGIMultiTexture() const { return m_multiTexExtSGI.glMTexCoord2fv != NULL; }
#endif
   bool supportsARBMultiTexture() const { return m_multiTexExtARB.glMTexCoord2fv != NULL; }
   bool supportsPackedPixels()    const { return m_supportsPackedPixels;                  }
   bool supportsEdgeClamp()       const { return m_supportsEdgeClamp;                     }

   void invalidateCurrTexState(UInt32);

   void cacheBitmap(const GFXBitmap*      in_pBitmap,
                    GFXBitmap::CacheInfo& in_rCacheInfo,
                    int                   in_texUnit,
                    const bool            in_clampMode);
   void refreshBitmap(const GFXBitmap*      in_pBitmap,
                      GFXBitmap::CacheInfo& in_rCacheInfo);
#if STARSIEGE_VERSION >= 1004
   // 1.004: the 16-bit texture path (rbgfx.lib's mangled names give the types)
   void refreshBitmap16(const GFXBitmap*      in_pBitmap,
                        GFXBitmap::CacheInfo& in_rCacheInfo,
                        const UInt32          texUnit);
#endif
   bool setTexture(GFXBitmap::CacheInfo& in_rCacheInfo, int in_texUnit = 0);
#if STARSIEGE_VERSION >= 1004
   bool setTexture(const GLuint texName, int in_texUnit = 0);
   bool setTexture16(GFXBitmap::CacheInfo& in_rCacheInfo, int in_texUnit = 0);
   void cacheBitmap16(const GFXBitmap*      in_pBitmap,
                      GFXBitmap::CacheInfo& in_rCacheInfo,
                      int                   in_texUnit,
                      const bool            in_clampMode);
#endif


   bool isCurrent(GFXBitmap::CacheInfo& in_rCacheInfo);
   bool isCurrentLM(GFXBitmap::CacheInfo& in_rCacheInfo);

   // For lightmaps
   //
   bool setLightmap(GFXBitmap::CacheInfo& in_rCacheInfo, int in_texUnit = 0);
   void cacheLightmap(GFXLightMap*          io_pLightmap,
                      GFXBitmap::CacheInfo& in_rCacheInfo,
                      int                   in_texUnit);

   void flushLightMap(GFXBitmap::CacheInfo& in_rCacheInfo);

   void enableTexUnits(const bool in_texUnit0,
                       const bool in_texUnit1 = false);
   void setTexMode(const GLenum in_mode0,
                   const GLenum in_mode1 = GL_REPLACE);
   void setBlendMode(const GLenum in_srcFactor,
                     const GLenum in_dstFactor);
   void setTransparent(const bool in_transp);
   void enableZBuffering(const bool   in_enableTest,
                         const bool   in_enableWrite,
                         const GLenum in_compare);
   void enableFog(const bool in_enable);

   void flushCache();
   void clearState();   

   void incFrameKey() { m_currFrameKey++; }

   // querys
  public:
   bool isTexturing() const { return m_texUnitState[0] == Enabled; }
};


//------------------------------------------------------------------------------
//-------------------------------------- HandleCache
//
struct HandleCacheEntry
{
   enum HandleFlags { LightMapValid = 1 };

   GFXTextureHandle  handle;
   UInt32            flags;
   HandleCacheEntry* hashLink;
   HandleCacheEntry* next;
   HandleCacheEntry* prev;

   Point2F coordScale, coordTrans;

   Point2F m_col0;
   Point2F m_col1;
   Point2F m_col2;

   bool isTerrain;
   UInt32 frameKey;

   const GFXBitmap* pBmp;
   GFXLightMap*     pLMap;
   int              size;
   GFXCacheCallback cb; // if it has one of these, we have to regen
                        // the bitmap when it's recached.

   GFXBitmap::CacheInfo  bitmapCacheInfo;
   GFXBitmap::CacheInfo* pLightmapCacheInfo;

   HandleCacheEntry();
   ~HandleCacheEntry();
};

class HandleCache
{
  private:
   int                  m_entryTableSize;
   int                  m_numHandles;
   HandleCacheEntry*    m_currentEntry;
   HandleCacheEntry**   m_entryTable;

   HandleCacheEntry     m_freeListTail;
   HandleCacheEntry     m_freeListHead;

   HandleCacheEntry*    m_array;

   void touch(HandleCacheEntry *entry);
   UInt32 HashHandle(GFXTextureHandle);
   Bool HandleEqual(const GFXTextureHandle&, const GFXTextureHandle&);

  public:
   HandleCache(int numHandles, int handleTableSize);
   ~HandleCache();

   void  HashInsert(HandleCacheEntry *);

   HandleCacheEntry* getFreeEntry(Surface::TextureCache*);
   HandleCacheEntry* getCurrentEntry() { return m_currentEntry; }

   GFXLightMap* getLightMap();
   void setLightMap(int lightScale, GFXLightMap *map);
   void setTextureMap(const GFXBitmap *bmp);
   void setMipLevel(int mipLevel);
   Bool setTextureHandle(GFXTextureHandle tex);
   void flush();
};

//------------------------------------------------------------------------------
//-------------------------------------- Public inlines
//
inline void
Surface::TextureCache::setBlendMode(const GLenum in_srcFactor,
                                    const GLenum in_dstFactor)
{
   if (in_srcFactor != m_srcBlend ||
       in_dstFactor != m_dstBlend) {
      glBlendFunc(in_srcFactor, in_dstFactor);
   }

   m_srcBlend = in_srcFactor;
   m_dstBlend = in_dstFactor;
}

inline void
Surface::TextureCache::setTransparent(const bool in_transp)
{
   GeneralState desired = in_transp ? Enabled : Disabled;

   if (desired != m_transpEnabled) {
      if (in_transp == true) {
         glEnable(GL_ALPHA_TEST);
         glAlphaFunc(GL_GREATER, GLclampf(0.65));
      } else {
         glDisable(GL_ALPHA_TEST);
      }
   }
   m_transpEnabled = desired;
}

inline void
Surface::TextureCache::enableFog(const bool in_enable)
{
   GeneralState desired = in_enable ? Enabled : Disabled;
   if (m_fogEnabled != desired) {
      m_fogEnabled = desired;

      if (in_enable)
         glEnable(GL_FOG);
      else
         glDisable(GL_FOG);
   }
}


inline void
Surface::TextureCache::enableZBuffering(const bool   in_enableTest,
                                        const bool   in_enableWrite,
                                        const GLenum in_compare)
{
   GeneralState desiredTest  = in_enableTest  ? Enabled : Disabled;
   GeneralState desiredWrite = in_enableWrite ? Enabled : Disabled;

   if (desiredTest != m_zTestEnabled) {
      if (in_enableTest)
         glEnable(GL_DEPTH_TEST);
      else
         glDisable(GL_DEPTH_TEST);
      m_zTestEnabled = desiredTest;
   }

   if (desiredWrite != m_zWriteEnabled) {
      if (in_enableWrite)
         glDepthMask(GL_TRUE);
      else
         glDepthMask(GL_FALSE);
      m_zWriteEnabled = desiredWrite;
   }


   if (in_compare != m_zMode) {
      glDepthFunc(in_compare);
      m_zMode = in_compare;
   }
}

inline void
Surface::TextureCache::clearState()
{
   m_texUnitState[0]    = Undetermined;
   m_texUnitState[1]    = Undetermined;
   m_texUnitMode[0]     = -1;
   m_texUnitMode[1]     = -1;
   m_srcBlend           = -1;
   m_dstBlend           = -1;
   m_transpEnabled      = Undetermined;
   m_zTestEnabled       = Undetermined;
   m_zWriteEnabled      = Undetermined;
   m_zMode              = -1;
   m_fogEnabled         = Undetermined;

   m_currentTexUnit    = -2;
   m_currentTexName[0] = -1;
   m_currentTexName[1] = -1;
}

inline void
Surface::TextureCache::setTexUnit(int u)
{
   // The original inline carries a constant local that emits no code: setTexMode and
   // enableTexUnits only match with it.  Its name and its use in the assert are a guess.
   const int maxTexUnit = 1;
#if STARSIEGE_VERSION >= 1004
   AssertFatal(u == 0 || (supportsARBMultiTexture() && u == maxTexUnit), "oob tex unit");

   // 1.004: ARB_multitexture; without it every unit is unit 0
   if (supportsARBMultiTexture()) {
      if (u != m_currentTexUnit) {
         m_currentTexUnit = u;
         m_multiTexExtARB.glActiveTexture(u == 0 ? GL_TEXTURE0_ARB : GL_TEXTURE1_ARB);
      }
   } else {
      m_currentTexUnit = 0;
   }
#else
   AssertFatal(u == 0 || (supportsSGIMultiTexture() && u == maxTexUnit), "oob tex unit");

   // Original shape: the unit is tested first and the extension second, which is why the inlined
   // copies in setTexMode read `if (u != m_currentTexUnit) { ...; if (supports...) select; }`.
   if (u != m_currentTexUnit) {
      m_currentTexUnit = u;

      if (supportsSGIMultiTexture())
         m_multiTexExtSGI.glSelectTexture(u == 0 ? GL_TEXTURE0_SGIS : GL_TEXTURE1_SGIS);
   }
#endif
}

inline Surface::TextureCache::MPCacher*
Surface::TextureCache::getMPCache(const Int32 in_palIndex)
{
   if (m_multiPalettes[0].paletteIndex  == in_palIndex) return &m_multiPalettes[0];
   if (m_multiPalettes[1].paletteIndex  == in_palIndex) return &m_multiPalettes[1];
   if (m_multiPalettes[2].paletteIndex  == in_palIndex) return &m_multiPalettes[2];
   if (m_multiPalettes[3].paletteIndex  == in_palIndex) return &m_multiPalettes[3];
   if (m_multiPalettes[4].paletteIndex  == in_palIndex) return &m_multiPalettes[4];
   if (m_multiPalettes[5].paletteIndex  == in_palIndex) return &m_multiPalettes[5];
   if (m_multiPalettes[6].paletteIndex  == in_palIndex) return &m_multiPalettes[6];
   if (m_multiPalettes[7].paletteIndex  == in_palIndex) return &m_multiPalettes[7];
   if (m_multiPalettes[8].paletteIndex  == in_palIndex) return &m_multiPalettes[8];
   if (m_multiPalettes[9].paletteIndex  == in_palIndex) return &m_multiPalettes[9];
   if (m_multiPalettes[10].paletteIndex == in_palIndex) return &m_multiPalettes[10];
   if (m_multiPalettes[11].paletteIndex == in_palIndex) return &m_multiPalettes[11];
   if (m_multiPalettes[12].paletteIndex == in_palIndex) return &m_multiPalettes[12];
   if (m_multiPalettes[13].paletteIndex == in_palIndex) return &m_multiPalettes[13];
   if (m_multiPalettes[14].paletteIndex == in_palIndex) return &m_multiPalettes[14];
   if (m_multiPalettes[15].paletteIndex == in_palIndex) return &m_multiPalettes[15];

   return &m_multiPalettes[0];
}

} // namespace OpenGL

#ifdef SS_BORLANDC
#pragma option -a.
#endif
#ifdef _MSC_VER
#pragma pack(pop)
#endif

#endif //_GOGLTX_H_
