//----------------------------------------------------------------------------


//----------------------------------------------------------------------------


//----------------------------------------------------------------------------

// Earlier getTOS inline (flag address in its own local), as in the original TU; see ts_camera.h
#define SS_TS_CAMERA_GETTOS_REV1
#include <windows.h>
#include <gl/gl.h>
#include <g_surfac.h>
#include <g_bitmap.h>
#include <ts.h>
#include "itrmetrics.h"
#include "itrgeometry.h"
#include "itrlighting.h"
#include "itrinstance.h"
#include "itrrender.h"
#include "gOGLSfc.h"
#include "gOGLTx.h"
#include "m_base.h"
#if STARSIEGE_VERSION >= 1004
#include "itrlightmapmanager.h"
#endif

//----------------------------------------------------------------------------
ITRBitVector ITRRender::surfaceSet;
ITRBitVector ITRRender::planeSet;
ITRBitVector ITRRender::pointSet;

UInt32 ITRRender::PrefInteriorTextureDetail = 0;   // 0 = highest -> 8 == lowest

namespace OpenGL {

void
externCheckCache(OpenGL::Surface* pSurface);

}

#if STARSIEGE_VERSION >= 1004
// gOGLFn.cpp: the texture and lightmap coordinate transforms of the two-pass
//  interior mode
extern Point2F g_coordScale;
extern Point2F g_coordTrans;
extern Point2F g_lmapScale;
extern Point2F g_lmapTrans;
#endif


namespace {

//@WRITTEN 0x0060d780 getPower
int getPower(int x)
{
   // Returns 2^n (the highest bit).
   AssertFatal( x >= 0, "itrRender: negative value passed to getPower()" );
   int i = 0;
   if (x)
      do
         i++;
      while (x >>= 1);
   return i;
}

}; // namespace {} 


//@WRITTEN 0x0060d790 ITRRender::getOutsideVisibility
int ITRRender::getOutsideVisibility(const Point3F& in_cameraPos, ITRInstance* inst)
{
   instance = inst;
   geometry = instance->getGeometry();

   int leafIndex;
   if ((leafIndex = geometry->externalLeaf(in_cameraPos)) == 0)
      leafIndex = findLeaf(in_cameraPos);
   ITRGeometry::BSPLeafWrap leafWrap(geometry, leafIndex);

   int camPosOutsideBits = geometry->getOutsideBits(leafWrap);

   return camPosOutsideBits;
}


//@WRITTEN 0x0060d848 ITRRender::render
void ITRRender::render(TSRenderContext& rc,
                       ITRInstance*     inst)
{
   // Make sure our pref is in range...
   if (PrefInteriorTextureDetail < 0)      PrefInteriorTextureDetail = 0;
   else if (PrefInteriorTextureDetail > 8) PrefInteriorTextureDetail = 8;

   instance = inst;
   geometry = instance->getGeometry();
   lighting = instance->getLighting();
   materialList = instance->getMaterialList();
   renderContext = &rc;
   
   textureScale = 1.0f / geometry->textureScale;


   //TSRenderInterface::getLocked()->setHazeLevel(0);
   renderContext = &rc;
   
   camera = rc.getCamera();
   pointArray = rc.getPointArray();
   gfxSurface = rc.getSurface();

   gfxSurface->setFillMode(GFX_FILL_TWOPASS);
   gfxSurface->setShadeSource(GFX_SHADE_NONE);
   gfxSurface->setAlphaSource(GFX_ALPHA_NONE);
   gfxSurface->setTransparency(false);

   // DMM - State order dependancy fix
   extern void GFXShadeHazeChanged(GFXSurface*);
   GFXShadeHazeChanged(gfxSurface);

   pointArray->reset();
   pointArray->useTextures(geometry->point2List.address());
   pointArray->useIntensities(false);
   pointArray->useTextures(true);
   pointArray->setVisibility( TS::ClipMask );

   // If the interior was built at high detail level (ie. shared vertices inserted)
   //  then we must render it using perspective correction.  If not, try to render
   //  it using trifans, and non-perspective renderers...
   //
   if (geometry->testFlag(ITRGeometry::LowDetailInterior) == false)
      gfxSurface->setTexturePerspective(true);
   else
      gfxSurface->setTexturePerspective(false);

   // Get camera position
   TMat3F tco = camera->getTOC();
   tco.inverse();
   cameraPos = tco.p;

   //
   int leafIndex;
   if ((leafIndex = geometry->externalLeaf(cameraPos)) == 0) {
      leafIndex = findLeaf(cameraPos);
   }
   ITRGeometry::BSPLeafWrap leafWrap(geometry, leafIndex);
   outsideBits = geometry->getOutsideBits(leafWrap);

   

#ifdef DEBUG
   ITRMetrics.render.currentLeaf = leafIndex;
   ITRMetrics.render.outsideBits = outsideBits;
#endif

   surfaceSet.setSize((geometry->surfaceList.size() >> 3) + 1);
   surfaceSet.clear(geometry->surfaceList.size());
   
   planeSet.setSize((geometry->planeList.size() >> 3) + 1);
   planeSet.clear(geometry->planeList.size());

   pointSet.setSize((geometry->point3List.size() >> 3) + 1);
   pointSet.clear(geometry->point3List.size());

   pointMap.setSize(geometry->point3List.size());
   
   leafVisible(leafWrap);
   processPVS(leafWrap);
   if(camera->getCameraType() == TS::PerspectiveCameraType)
      processPlanes(cameraPos);
   processSurfaces();
   processPoints();

   // OpenGL draws in two passes of renderSurfacesOGL (textures, then textures + polygons) and checks the
   // cache through a second dynamic_cast; no texture-cache resets, no ARB/SP split.
   if (dynamic_cast<OpenGL::Surface*>(gfxSurface) == NULL) {
      renderSurfaces();
   } else {
#if STARSIEGE_VERSION >= 1004
      // 1.004: the lightmap pages are bound behind the cache's back; one pass
      //  with ARB_multitexture, else the two-pass renderer
      OpenGL::Surface* pSurface = (OpenGL::Surface*) gfxSurface;
      OpenGL::Surface::TextureCache* pCache = pSurface->getTextureCache();
      pCache->m_currentTexName[0] = -1;
      pCache->m_currentTexName[1] = -1;
      if (pSurface->getTextureCache()->supportsARBMultiTexture() == true)
         renderSurfacesOGLMultiTex();
      else
         renderSurfacesOGL2Pass();
      OpenGL::externCheckCache((OpenGL::Surface*) gfxSurface);
#else
      renderSurfacesOGL(false);
      renderSurfacesOGL(true);
      OpenGL::externCheckCache(dynamic_cast<OpenGL::Surface*>(gfxSurface));
#endif
   }
}


//----------------------------------------------------------------------------
// Flag the data in this leaf as visible.
//
//@WRITTEN 0x0060de38 ITRRender::leafVisible
void ITRRender::leafVisible(ITRGeometry::BSPLeafWrap& leafWrap)
{
   ITRMetrics.render.incLeafs();
   surfaceSet.uncompress(&geometry->bitList[leafWrap.getSurfaceIndex()],
                         leafWrap.getSurfaceCount());
   planeSet.uncompress(&geometry->bitList[leafWrap.getPlaneIndex()],
                       leafWrap.getPlaneCount());
}


//----------------------------------------------------------------------------
// Find the leaf that contains the given point.
//
//@WRITTEN 0x0060dec4 ITRRender::findLeaf
int ITRRender::findLeaf(const Point3F& p,int nodeIndex)
{
   if (nodeIndex < 0) {
      return -(nodeIndex+1);
   }
   //
   ITRGeometry::BSPNode& node = geometry->nodeList[nodeIndex];
   if (geometry->planeList[node.planeIndex].whichSide(p) == TPlaneF::Inside)
      return findLeaf(p,node.front);
   return findLeaf(p,node.back);
}


//----------------------------------------------------------------------------
// Process all the leafs marked as visible from the given leaf.
//
//@WRITTEN 0x0060df6c ITRRender::processPVS
void ITRRender::processPVS(ITRGeometry::BSPLeafWrap& leafWrap)
{
   if (leafWrap.isSolid()) {
      // Solid leaves have no pvs, and therefore, nothing is visible
      //  from them
      return;
   }

   UInt8* pbegin = &geometry->bitList[leafWrap.getPVSIndex()];
   UInt8* pend = pbegin + leafWrap.getPVSCount();
   for (ITRCompressedBitVector::iterator itr(pbegin,pend); ++itr; )
      // Don't bother processing any of the outside entries,
      // they are alway empty.
      if (*itr >= ITRGeometry::ReservedOutsideLeafs) {
         ITRGeometry::BSPLeafWrap vleafWrap(geometry, *itr);
         AssertFatal(vleafWrap.isSolid() == false,
                     "Should never be a solid node in PVS set");
         // Make sure the leaf bounding sphere intersects the
         // camera viewcone.
         const Box3F* pBox;
         vleafWrap.getBoundingBox(pBox);
         SphereF sphere;
         Point3F diag;
         sphere.center = diag = pBox->fMax;
         diag -= pBox->fMin;
         sphere.center += pBox->fMin;
         sphere.center *= 0.5f;
         sphere.radius = diag.lenf();
         if (camera->testVisibility(sphere) != TS::ClipNoneVis)
            leafVisible(vleafWrap);
      }
}


//----------------------------------------------------------------------------
// Remove backfaced planes from the bit set
//
//@WRITTEN 0x0060e144 ITRRender::processPlanes
void ITRRender::processPlanes(const Point3F& cp)
{
   for (ITRBitVector::iterator itr(planeSet); ++itr; ) {
      ITRMetrics.render.incPlanes();
      if (geometry->planeList[*itr].whichSide(cp) != TPlaneF::Inside)
         itr.clear();
   }
}  


//----------------------------------------------------------------------------
// Removed backfaced surfaces from the set and build a set of
// points to be transformed
//
//@WRITTEN 0x0060e20c ITRRender::processSurfaces
void ITRRender::processSurfaces()
{
   for (ITRBitVector::iterator itr(surfaceSet); ++itr; ) {
      ITRGeometry::Surface& surface = geometry->surfaceList[*itr];
      if (!surface.planeFront ^ planeSet.test(surface.planeIndex))
         pointSet.uncompress(&geometry->bitList[surface.pointIndex],
            surface.pointCount);
      else
         itr.clear();
   }
}


//----------------------------------------------------------------------------
// Transform all the points in the point set
//
//@WRITTEN 0x0060e2e4 ITRRender::processPoints
void ITRRender::processPoints()
{
   for (ITRBitVector::iterator itr(pointSet); ++itr; ) {
      AssertFatal((*itr) < geometry->point3List.size(),
                  "Point out of bounds...");

      Point3F& pp = geometry->point3List[*itr];
      PointM& pm = pointMap[*itr];
      pm.index = pointArray->addPoint(pp);
      pm.distance = m_dist(pp,cameraPos);
   }
}

//----------------------------------------------------------------------------

//@WRITTEN 0x0060e4b8 ITRRender::renderSurfaces
void ITRRender::renderSurfaces()
{
   static float textureScaleTable[ 1 << ITRGeometry::Surface::textureScaleBits ];
   
   // generate the scale table
   int size = 1 << ( ITRGeometry::Surface::textureScaleBits - 1 );
   for( int i = 0; i < size; i++ ) {
      textureScaleTable[ i + size ] = textureScale * ( 1 << i );
      textureScaleTable[ i ]        = textureScale / ( 1 << i );
   }
   
   instance->startRender ( *renderContext );
   
   for (ITRBitVector::iterator itr(surfaceSet); ++itr; ) {
      ITRMetrics.render.incSurfaces();
      ITRGeometry::Surface& surface = geometry->surfaceList[*itr];

      GFXTextureHandle gfxHandle;
      gfxHandle.key[0] = ((instance->m_instanceKey << 24) |
                          UInt32(instance->getDetailLevel()));
      gfxHandle.key[1] = *itr;

      ITRInstance::Surface& isurface = *instance->getSurface(*itr);
      if (gfxSurface->setTextureHandle(gfxHandle)) {
         // Make sure light map hasn't changed
         if (!isurface.isLightMapValid()) {
            ITRMetrics.render.incTextureCache();
            GFXLightMap* lightMap = instance->buildLightMap(gfxSurface,*itr, 
                           textureScaleTable[ surface.textureScaleShift ] );
            gfxSurface->handleSetLightMap(
               instance->getLightScale(),lightMap);
            // let buildLightMap() handle this:
            // isurface.setLightMapValid();
         }
         
         // Make sure the texture hasn't changed
         if (!isurface.isTextureValid()) {
            ITRMetrics.render.incTextureCache();
            gfxSurface->handleSetTextureMap(
               const_cast<GFXBitmap*>((*materialList)[surface.material].getTextureMap()));
            isurface.setTextureValid();
         }
      }
      else {
         ITRMetrics.render.incTextureCache();
         GFXLightMap* lightMap = instance->buildLightMap(gfxSurface,*itr, 
                           textureScaleTable[ surface.textureScaleShift ] );
         int maxMip = geometry->highestMipLevel;
         gfxSurface->registerTexture(gfxHandle,
            (surface.textureSize.x+1) << maxMip,
            (surface.textureSize.y+1) << maxMip,
            surface.textureOffset.x,surface.textureOffset.y,
            instance->getLightScale(),lightMap,
            const_cast<GFXBitmap*>((*materialList)
               [surface.material].getTextureMap()),0);
         // let buildLightMap() handle this:
         // isurface.setLightMapValid();
         isurface.setTextureValid();
      }

      //
      static TS::VertexIndexPair ilist[200];
      AssertFatal(surface.vertexCount < 200,
         "ITRRender::renderSurfaces: Poly vertex count too high");
      if (surface.vertexCount >= 200)
         continue;

      ITRGeometry::Vertex* vertex = &geometry->vertexList[surface.vertexIndex];
      TS::TransformedVertex* va = &pointArray->getTransformedVertex(0);

      // Build list of vertices for 3Space and find closest
      // vertex to the camera.
      float distance = 1.0E20f;
      int clipAnd = TS::ClipMask;
      int clipOr = 0;
      for (int i = 0; i < surface.vertexCount; i++) {
         register ITRGeometry::Vertex& vp = vertex[i];
         register PointM& pm = pointMap[vp.pointIndex];
         ilist[i].fTextureIndex = vp.textureIndex;
         ilist[i].fVertexIndex = pm.index;

         if (pm.distance < distance)
            distance = pm.distance;

         register int status = va[pm.index].fStatus;
         clipOr |= status;
         clipAnd &= status;
      }

      // Early out testing and clip flags for 3Space
      if (clipAnd)
         continue;
      pointArray->setVisibility(clipOr);
   
      // Determim mip-level to use based on closest poly vertex
      int mipLevel;
      if (distance > 0.0f && distance != 1e20f) {
         float projRadius = camera->projectRadius(distance, textureScaleTable[surface.textureScaleShift]);
         mipLevel = getPower(int(float(1.0f / projRadius)));
      } else {
         mipLevel = 0;
      }
      mipLevel += PrefInteriorTextureDetail;

//    int mipLevel = (distance > 0.0f && distance != 1e20f) ? getPower(int(1.0f /
//       (camera->projectRadius(distance,textureScaleTable[ surface.textureScaleShift ])))): 0;
////        (camera->projectRadius(distance,textureScale )))): 0;

      // Make sure the miplevel is in range.  Note: this is a little confusing:
      //  highestMipLevel is actually the _smallest_ number allowed...
      //
      if (mipLevel < geometry->highestMipLevel)
         mipLevel = geometry->highestMipLevel;

#ifdef DEBUG
      int bd = (*materialList)[surface.material].
         getTextureMap()->detailLevels - 1;
      if (mipLevel > bd)
         mipLevel = bd;
#endif
      gfxSurface->handleSetMipLevel(mipLevel);

      // 
      ITRMetrics.render.incPolys();
      pointArray->drawPoly(surface.vertexCount,ilist,0);
   }
}

#if STARSIEGE_VERSION < 1004
//----------------------------------------------------------------------------
// OpenGL surfaces.  render() runs this twice: both passes walk the visible
// surfaces through the same texture-handle / light-map / texture-map cache
// as renderSurfaces(); only the second pass (drawPass) emits the polygons.
// No mip level is chosen here (the software path's projectRadius block is
// absent from the original body).
//
//@WRITTEN 0x0060e990 ITRRender::renderSurfacesOGL
void ITRRender::renderSurfacesOGL(bool drawPass)
{
   static float textureScaleTable[ 1 << ITRGeometry::Surface::textureScaleBits ];

   // generate the scale table
   int size = 1 << ( ITRGeometry::Surface::textureScaleBits - 1 );
   for( int i = 0; i < size; i++ ) {
      textureScaleTable[ i + size ] = textureScale * ( 1 << i );
      textureScaleTable[ i ]        = textureScale / ( 1 << i );
   }

   instance->startRender ( *renderContext );

   for (ITRBitVector::iterator itr(surfaceSet); ++itr; ) {
      ITRMetrics.render.incSurfaces();
      ITRGeometry::Surface& surface = geometry->surfaceList[*itr];

      GFXTextureHandle gfxHandle;
      gfxHandle.key[0] = ((instance->m_instanceKey << 24) |
                          UInt32(instance->getDetailLevel()));
      gfxHandle.key[1] = *itr;

      ITRInstance::Surface& isurface = *instance->getSurface(*itr);
      if (gfxSurface->setTextureHandle(gfxHandle)) {
         // Make sure light map hasn't changed
         if (!isurface.isLightMapValid()) {
            ITRMetrics.render.incTextureCache();
            GFXLightMap* lightMap = instance->buildLightMap(gfxSurface,*itr,
                           textureScaleTable[ surface.textureScaleShift ] );
            gfxSurface->handleSetLightMap(
               instance->getLightScale(),lightMap);
         }

         // Make sure the texture hasn't changed
         if (!isurface.isTextureValid()) {
            ITRMetrics.render.incTextureCache();
            gfxSurface->handleSetTextureMap(
               const_cast<GFXBitmap*>((*materialList)[surface.material].getTextureMap()));
            isurface.setTextureValid();
         }
      }
      else {
         ITRMetrics.render.incTextureCache();
         GFXLightMap* lightMap = instance->buildLightMap(gfxSurface,*itr,
                           textureScaleTable[ surface.textureScaleShift ] );
         int maxMip = geometry->highestMipLevel;
         gfxSurface->registerTexture(gfxHandle,
            (surface.textureSize.x+1) << maxMip,
            (surface.textureSize.y+1) << maxMip,
            surface.textureOffset.x,surface.textureOffset.y,
            instance->getLightScale(),lightMap,
            const_cast<GFXBitmap*>((*materialList)
               [surface.material].getTextureMap()),0);
         isurface.setTextureValid();
      }

      if (drawPass == true) {
         static TS::VertexIndexPair ilist[200];
         if (surface.vertexCount >= 200)
            continue;

         ITRGeometry::Vertex* vertex = &geometry->vertexList[surface.vertexIndex];
         TS::TransformedVertex* va = &pointArray->getTransformedVertex(0);

         // Build list of vertices for 3Space; the closest-vertex distance is
         // tracked as in renderSurfaces() but never used on this path.
         float distance = 1.0E20f;
         int clipAnd = TS::ClipMask;
         int clipOr = 0;
         for (int i = 0; i < surface.vertexCount; i++) {
            register ITRGeometry::Vertex& vp = vertex[i];
            register PointM& pm = pointMap[vp.pointIndex];
            ilist[i].fTextureIndex = vp.textureIndex;
            ilist[i].fVertexIndex = pm.index;

            if (pm.distance < distance)
               distance = pm.distance;

            register int status = va[pm.index].fStatus;
            clipOr |= status;
            clipAnd &= status;
         }

         // Early out testing and clip flags for 3Space
         if (clipAnd)
            continue;
         pointArray->setVisibility(clipOr);

         ITRMetrics.render.incPolys();
         pointArray->drawPoly(surface.vertexCount,ilist,0);
      }
   }
}
#else
//----------------------------------------------------------------------------
// OpenGL surfaces with ARB_multitexture.  The lightmaps live in the lightmap
// manager's pages: the first pass downloads every stale lightmap into its
// page, the second binds texture and page through setTextureLightmapHACK and
// draws the polygon in one pass.
//
//@1004 0x0061cf88
void ITRRender::renderSurfacesOGLMultiTex()
{
   OpenGL::Surface* pSurface = (OpenGL::Surface*) gfxSurface;

   gfxSurface->setFillMode(GFX_FILL_HACKINTERIOROGLMODE);
   gfxSurface->setShadeSource(GFX_SHADE_NONE);
   gfxSurface->setAlphaSource(GFX_ALPHA_NONE);
   gfxSurface->setTransparency(false);

   static float textureScaleTable[ 1 << ITRGeometry::Surface::textureScaleBits ];

   // generate the scale table
   int size = 1 << ( ITRGeometry::Surface::textureScaleBits - 1 );
   for( int i = 0; i < size; i++ ) {
      textureScaleTable[ i + size ] = textureScale * ( 1 << i );
      textureScaleTable[ i ]        = textureScale / ( 1 << i );
   }

   // stable build: an instance rebuilt on a ghost after onAdd (interior
   //  reloaded or relit in the editor) may have no page lists for this detail
   //  level; skip its surfaces this frame instead of reading the empty list
   if (instance->getDetailLevel() >= UInt32(instance->m_lightMapLists.size()) ||
       instance->m_lightMapLists[instance->getDetailLevel()] == NULL)
      return;

#line 576
   instance->startRender ( *renderContext );

   Vector<UInt32>* pList = instance->m_lightMapLists[instance->getDetailLevel()];
   ITRLightMapManager* pManager = ITRLightMapManager::get();
   OpenGL::Surface::TextureCache* pCache = pSurface->getTextureCache();

   // Download the stale lightmaps into their pages
   UInt8* pBuffer = new UInt8[0x30000];
   for (ITRBitVector::iterator itr(surfaceSet); ++itr; ) {
      ITRGeometry::Surface& surface = geometry->surfaceList[*itr];
      ITRInstance::Surface& isurface = *instance->getSurface(*itr);
      if (!isurface.isLightMapValid()) {
         ITRLightMapManager::LightMap* pLightMap = pManager->getLightMap((*pList)[*itr]);
         GLuint glName = pManager->getPageGLName(pLightMap->page);
         instance->buildLightMapRGB(*itr, pBuffer,
                                    textureScaleTable[ surface.textureScaleShift ]);
         pCache->setTexture(glName, 0);
         glTexSubImage2D(GL_TEXTURE_2D, 0,
                         pLightMap->x, pLightMap->y,
                         pLightMap->width, pLightMap->height,
                         GL_RGB, GL_UNSIGNED_BYTE, pBuffer);
         pSurface->getTextureCache()->m_currentTexName[0] = -1;
      }
   }
   delete [] pBuffer;

   for (ITRBitVector::iterator itr2(surfaceSet); ++itr2; ) {
      ITRGeometry::Surface& surface  = geometry->surfaceList[*itr2];
      ITRLighting::Surface& lsurface = lighting->surfaceList[*itr2];
      const GFXBitmap* pBitmap = (*materialList)[surface.material].getTextureMap();

      ITRLightMapManager::LightMap* pLightMap = pManager->getLightMap((*pList)[*itr2]);
      GLuint glName = pManager->getPageGLName(pLightMap->page);
      UInt32 dim    = pManager->getPageDim(pLightMap->page);

      int maxMip = geometry->highestMipLevel;
      pSurface->setTextureLightmapHACK(pBitmap,
         (surface.textureSize.x+1) << maxMip,
         (surface.textureSize.y+1) << maxMip,
         surface.textureOffset.x, surface.textureOffset.y,
         instance->getLightScale(),
         glName, dim,
         pLightMap->x, pLightMap->y,
         lsurface.mapOffset.x, lsurface.mapOffset.y);

      static TS::VertexIndexPair ilist[200];
      if (surface.vertexCount >= 200)
         continue;

      ITRGeometry::Vertex* vertex = &geometry->vertexList[surface.vertexIndex];
      TS::TransformedVertex* va = &pointArray->getTransformedVertex(0);

      // Build list of vertices for 3Space
      float distance = 1.0E20f;
      int clipAnd = TS::ClipMask;
      int clipOr = 0;
      for (int i = 0; i < surface.vertexCount; i++) {
         register ITRGeometry::Vertex& vp = vertex[i];
         register PointM& pm = pointMap[vp.pointIndex];
         ilist[i].fTextureIndex = vp.textureIndex;
         ilist[i].fVertexIndex = pm.index;

         if (pm.distance < distance)
            distance = pm.distance;

         register int status = va[pm.index].fStatus;
         clipOr |= status;
         clipAnd &= status;
      }

      // Early out testing and clip flags for 3Space
      if (clipAnd)
         continue;
      pointArray->setVisibility(clipOr);

      ITRMetrics.render.incPolys();
      pointArray->drawPoly(surface.vertexCount,ilist,0);
   }
}

//----------------------------------------------------------------------------
// OpenGL surfaces without multitexture.  The stale lightmaps are downloaded
// into their pages as above; then the polygons are drawn twice, first with
// their textures (g_coordScale/g_coordTrans map the texture coordinates onto
// the bitmap), then with the lightmap pages (g_lmapScale/g_lmapTrans map them
// into the surface's lightmap inside its page).
//
//@1004 0x0061d3d8
void ITRRender::renderSurfacesOGL2Pass()
{
   OpenGL::Surface* pSurface = (OpenGL::Surface*) gfxSurface;

   gfxSurface->setFillMode(GFX_FILL_TEXTUREP1);

   static float textureScaleTable[ 1 << ITRGeometry::Surface::textureScaleBits ];

   // generate the scale table
   int size = 1 << ( ITRGeometry::Surface::textureScaleBits - 1 );
   for( int i = 0; i < size; i++ ) {
      textureScaleTable[ i + size ] = textureScale * ( 1 << i );
      textureScaleTable[ i ]        = textureScale / ( 1 << i );
   }

   // stable build: an instance rebuilt on a ghost after onAdd (interior
   //  reloaded or relit in the editor) may have no page lists for this detail
   //  level; skip its surfaces this frame instead of reading the empty list
   if (instance->getDetailLevel() >= UInt32(instance->m_lightMapLists.size()) ||
       instance->m_lightMapLists[instance->getDetailLevel()] == NULL)
      return;
#line 678

   instance->startRender ( *renderContext );

   OpenGL::Surface::TextureCache* pCache = pSurface->getTextureCache();
   Vector<UInt32>* pList = instance->m_lightMapLists[instance->getDetailLevel()];
   ITRLightMapManager* pManager = ITRLightMapManager::get();

   // Download the stale lightmaps into their pages
   UInt8* pBuffer = new UInt8[0x30000];
   for (ITRBitVector::iterator itr(surfaceSet); ++itr; ) {
      ITRGeometry::Surface& surface = geometry->surfaceList[*itr];
      ITRInstance::Surface& isurface = *instance->getSurface(*itr);
      if (!isurface.isLightMapValid()) {
         ITRLightMapManager::LightMap* pLightMap = pManager->getLightMap((*pList)[*itr]);
         GLuint glName = pManager->getPageGLName(pLightMap->page);
         instance->buildLightMapRGB(*itr, pBuffer,
                                    textureScaleTable[ surface.textureScaleShift ]);
         pCache->setTexture(glName, 0);
         glTexSubImage2D(GL_TEXTURE_2D, 0,
                         pLightMap->x, pLightMap->y,
                         pLightMap->width, pLightMap->height,
                         GL_RGB, GL_UNSIGNED_BYTE, pBuffer);
         pSurface->getTextureCache()->m_currentTexName[0] = -1;
      }
   }
   delete [] pBuffer;

   // First pass: the textures
   for (ITRBitVector::iterator itr2(surfaceSet); ++itr2; ) {
      ITRGeometry::Surface& surface = geometry->surfaceList[*itr2];
      const GFXBitmap* pBitmap = (*materialList)[surface.material].getTextureMap();

      if (pCache->setTexture(pBitmap->getCacheInfo(), 0) == false)
         pCache->cacheBitmap(pBitmap, pBitmap->getCacheInfo(), 0, false);

      int maxMip = geometry->highestMipLevel;
      g_coordScale.set(float((surface.textureSize.x+1) << maxMip) / float(pBitmap->getWidth()),
                       float((surface.textureSize.y+1) << maxMip) / float(pBitmap->getHeight()));
      g_coordTrans.set(float(surface.textureOffset.x) / float(pBitmap->getWidth()),
                       float(surface.textureOffset.y) / float(pBitmap->getHeight()));

      static TS::VertexIndexPair ilist[200];
      if (surface.vertexCount >= 200)
         continue;

      ITRGeometry::Vertex* vertex = &geometry->vertexList[surface.vertexIndex];
      TS::TransformedVertex* va = &pointArray->getTransformedVertex(0);

      // Build list of vertices for 3Space
      float distance = 1.0E20f;
      int clipAnd = TS::ClipMask;
      int clipOr = 0;
      for (int i = 0; i < surface.vertexCount; i++) {
         register ITRGeometry::Vertex& vp = vertex[i];
         register PointM& pm = pointMap[vp.pointIndex];
         ilist[i].fTextureIndex = vp.textureIndex;
         ilist[i].fVertexIndex = pm.index;

         if (pm.distance < distance)
            distance = pm.distance;

         register int status = va[pm.index].fStatus;
         clipOr |= status;
         clipAnd &= status;
      }

      // Early out testing and clip flags for 3Space
      if (clipAnd)
         continue;
      pointArray->setVisibility(clipOr);

      pointArray->drawPoly(surface.vertexCount,ilist,0);
   }

   // Second pass: the lightmaps
   gfxSurface->setFillMode(GFX_FILL_LIGHTMAP);
   gfxSurface->setHazeSource(GFX_HAZE_NONE);
   for (ITRBitVector::iterator itr3(surfaceSet); ++itr3; ) {
      ITRGeometry::Surface& surface  = geometry->surfaceList[*itr3];
      ITRLighting::Surface& lsurface = lighting->surfaceList[*itr3];

      ITRLightMapManager::LightMap* pLightMap = pManager->getLightMap((*pList)[*itr3]);
      GLuint glName = pManager->getPageGLName(pLightMap->page);
      UInt32 dim    = pManager->getPageDim(pLightMap->page);
      pCache->setTexture(glName, 0);

      int maxMip = geometry->highestMipLevel;
      float sizeX = float((surface.textureSize.x+1) << maxMip) / float(1 << instance->getLightScale());
      float sizeY = float((surface.textureSize.y+1) << maxMip) / float(1 << instance->getLightScale());
      float fDim  = float(dim);
      float halfX = 0.5f / fDim;
      float halfY = 0.5f / fDim;

      g_lmapScale.set(sizeX / fDim, sizeY / fDim);
      g_lmapTrans.set(float(lsurface.mapOffset.x) * g_lmapScale.x / float((surface.textureSize.x+1) << maxMip) +
                         halfX + float(pLightMap->x) / fDim,
                      float(lsurface.mapOffset.y) * g_lmapScale.y / float((surface.textureSize.y+1) << maxMip) +
                         halfY + float(pLightMap->y) / fDim);

      static TS::VertexIndexPair ilist[200];
      if (surface.vertexCount >= 200)
         continue;

      ITRGeometry::Vertex* vertex = &geometry->vertexList[surface.vertexIndex];
      TS::TransformedVertex* va = &pointArray->getTransformedVertex(0);

      // Build list of vertices for 3Space
      float distance = 1.0E20f;
      int clipAnd = TS::ClipMask;
      int clipOr = 0;
      for (int i = 0; i < surface.vertexCount; i++) {
         register ITRGeometry::Vertex& vp = vertex[i];
         register PointM& pm = pointMap[vp.pointIndex];
         ilist[i].fTextureIndex = vp.textureIndex;
         ilist[i].fVertexIndex = pm.index;

         if (pm.distance < distance)
            distance = pm.distance;

         register int status = va[pm.index].fStatus;
         clipOr |= status;
         clipAnd &= status;
      }

      // Early out testing and clip flags for 3Space
      if (clipAnd)
         continue;
      pointArray->setVisibility(clipOr);

      pointArray->drawPoly(surface.vertexCount,ilist,0);
   }
}
#endif
