//---------------------------------------------------------------------------
//	ts_matRender.cpp
//---------------------------------------------------------------------------

#include <ts_material.h>
#include <ts_pointArray.h>
#include <ts_shapeInst.h>
#include <ts_celAnimMesh.h>
#include <g_surfac.h>
#include <g_bitmap.h>

//--------------------------------------------------------
// macros defined to statics hanging off material
//--------------------------------------------------------
#define first     (TSMaterial::firstVert)
#define fVerts    (TSMaterial::pVerts)
#define scale     (TSMaterial::scale)
#define origin    (TSMaterial::origin)
#define pFace     ((const TS::CelAnimMesh::Face*) face)
#define srf       (TSMaterial::srf)
#define pa        (TSMaterial::pa)
#define shapeInst (TSMaterial::si)

//--------------------------------------------------------
// lighting macros used by various renderers
//--------------------------------------------------------

#define SmoothShade() \
   int idx = pFace->fVIP[0].fVertexIndex;               \
   pa->lightPoint( first + idx, fVerts[idx],            \
                   scale, origin );                     \
   idx = pFace->fVIP[1].fVertexIndex;                   \
   pa->lightPoint( first + idx, fVerts[idx],            \
                   scale, origin );                     \
   idx = pFace->fVIP[2].fVertexIndex;                   \
   pa->lightPoint( first + idx, fVerts[idx],            \
                   scale, origin );                     \
   srf->setShadeSource( GFX_SHADE_VERTEX )


#define FlatShade() \
   int idx = pFace->fVIP[0].fVertexIndex;               \
   pa->lightPoint( first + idx, fVerts[ idx ],          \
                  scale, origin );                  \
   TransformedVertex & tv =                             \
      pa->getTransformedVertex( first + idx );          \
   ColorF &intens = tv.fColor.color;                    \
   float sh = intens.red * 0.299f +                     \
              intens.blue * 0.587f +                    \
              intens.green * 0.114f;                    \
   if (sh > 1.0f)                                       \
      sh = 1.0f;                                        \
   srf->setShadeSource( GFX_SHADE_CONSTANT );           \
   srf->setConstantShade( sh )

#define NoShade() \
   srf->setShadeSource(GFX_SHADE_CONSTANT);             \
   srf->setConstantShade(1.0)

#define NoShadeTextureTranslucent() \
   srf->setShadeSource(GFX_SHADE_NONE)
         
//--------------------------------------------------------

namespace TS
{

//--------------------------------------------------------
// non-translucent, non-transparent
//--------------------------------------------------------

// ShadingSmooth | MatTexture:
void matrenderST(const Material * mat, const char * face)
{
   pa->useTextures( true );
   srf->setFillMode(GFX_FILL_TEXTURE);
   srf->setTexturePerspective( false );
   srf->setTransparency(FALSE);

   // make sure verts are lit:
   SmoothShade();

   pa->useIntensities( TRUE );

   if (shapeInst->isPerspective())
      srf->setTexturePerspective(true);

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   srf->setTextureMap( mat->getTextureMap() );

   pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingFlat   | MatTexture:
//--------------------------------------------------------------------------------

void matrenderFT(const Material * mat, const char * face)
{
   pa->useTextures( true );
   srf->setFillMode(GFX_FILL_TEXTURE);
   srf->setTexturePerspective( false );

   srf->setTransparency(FALSE);

   FlatShade();
         
   pa->useIntensities( false );
   if (shapeInst->isPerspective())
      srf->setTexturePerspective(true);

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   srf->setTextureMap( mat->getTextureMap() );

   pa->drawTriangle( pFace->fVIP, first);
}


//--------------------------------------------------------------------------------
// ShadingNone   | MatRGB    :
//--------------------------------------------------------------------------------
void matrenderNR(const Material * mat, const char * face)
{
   pa->useTextures( false );
   srf->setFillMode(GFX_FILL_CONSTANT);
   // fill color set below, after shade is set

   srf->setTransparency(FALSE);

   NoShade();

   srf->setFillColor( mat->fParams.fIndex );
   pa->useIntensities( false );

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingFlat   | MatRGB    :
//--------------------------------------------------------------------------------
void matrenderFR(const Material * mat, const char * face)
{
   pa->useTextures( false );
   srf->setFillMode(GFX_FILL_CONSTANT);
   // fill color set below, after shade is set

   srf->setTransparency(FALSE);

   FlatShade();

   // flat fill color must be set after shade
   srf->setFillColor( mat->fParams.fIndex );
         
   pa->useIntensities( false );

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingNone   | MatTexture:
//--------------------------------------------------------------------------------
void matrenderNT(const Material * mat, const char * face)
{
   pa->useTextures( true );
   srf->setFillMode(GFX_FILL_TEXTURE);
   srf->setTexturePerspective( false );
   srf->setTransparency(FALSE);

   NoShade();

   if (shapeInst->isPerspective())
      srf->setTexturePerspective(true);

   pa->useIntensities( false );

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else 
      srf->setAlphaSource(GFX_ALPHA_NONE);

   srf->setTextureMap( mat->getTextureMap() );

   pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingSmooth | MatRGB    :
//--------------------------------------------------------------------------------
void matrenderSR(const Material * mat, const char * face)
{
   pa->useTextures( false );
   srf->setFillMode(GFX_FILL_CONSTANT);
   // fill color set below, after shade is set

   srf->setTransparency(FALSE);

   SmoothShade();

   // flat fill color must be set after shade
   srf->setFillColor( mat->fParams.fIndex );

   pa->useIntensities( TRUE );

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingNone   | MatPalette:
//--------------------------------------------------------------------------------
void matrenderNP(const Material * mat, const char * face)
{
   pa->useTextures( false );
   srf->setFillMode(GFX_FILL_CONSTANT);
   // fill color set below, after shade is set

   srf->setTransparency(FALSE);

   NoShade();

   srf->setFillColor( mat->fParams.fIndex );

   pa->useIntensities( false );

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingFlat   | MatPalette:
//--------------------------------------------------------------------------------
void matrenderFP(const Material * mat, const char * face)
{
   pa->useTextures( false );
   srf->setFillMode(GFX_FILL_CONSTANT);
   // fill color set below, after shade is set

   srf->setTransparency(FALSE);

   FlatShade();

   // flat fill color must be set after shade
   srf->setFillColor( mat->fParams.fIndex );

   pa->useIntensities( false );

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingSmooth | MatPalette:
//--------------------------------------------------------------------------------
//@WRITTEN 0x0061d748 matrenderSP
void matrenderSP(const Material * mat, const char * face)
{
   pa->useTextures( false );
   srf->setFillMode(GFX_FILL_CONSTANT);
   // fill color set below, after shade is set

   srf->setTransparency(FALSE);

   SmoothShade();

   // flat fill color must be set after shade
   srf->setFillColor( mat->fParams.fIndex );

   pa->useIntensities( TRUE );

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   pa->drawTriangle( pFace->fVIP, first);
}


//--------------------------------------------------------
// translucent
//--------------------------------------------------------

//--------------------------------------------------------------------------------
// ShadingSmooth | MatTexture | TextureTranslucent:
//--------------------------------------------------------------------------------
void matrenderSTU(const Material * mat, const char * face)
{
   mat,face;
   
   // not implemented, use shading none
}

//--------------------------------------------------------------------------------
// ShadingNone   | MatTexture | TextureTranslucent:
//--------------------------------------------------------------------------------
// The haze is switched off here and only FLAGGED (Material::hazeChanged);
// the surface's entry haze, saved by Material::prepareRender, is put back once per mesh by
// Material::restoreRenderState (CelAnimMesh::render) -- not here.  The always-alpha
// override applies only when its value is not 1.0, and the z-test-only bracket around the draw
// is taken only when the shape instance asks for it (a ShapeInstance flag).
//@WRITTEN 0x0061dab0 matrenderNTU
void matrenderNTU(const Material * mat, const char * face)
{
   pa->useTextures( true );
   srf->setFillMode(GFX_FILL_TEXTURE);
   srf->setHazeSource(GFX_HAZE_NONE);
   Material::hazeChanged = true;

   NoShadeTextureTranslucent();

   pa->useIntensities( false );

   const GFXBitmap * pBitmap = mat->getTextureMap();
   if ((pBitmap->attribute & (BMA_ADDITIVE|BMA_SUBTRACTIVE))==0)
      srf->setAlphaSource(GFX_ALPHA_TEXTURE);
   else
   {
      if ((pBitmap->attribute & BMA_ADDITIVE) != 0)
         srf->setAlphaSource(GFX_ALPHA_ADD);
      else
         srf->setAlphaSource(GFX_ALPHA_SUB);
   }
   if (shapeInst->getAlwaysAlpha() && shapeInst->getAlwaysAlphaValue() != 1.0f)
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());

   srf->setTexturePerspective( false );
   srf->setTransparency(FALSE);
   srf->setTextureMap( pBitmap );

   if (shapeInst->getTranslucentZTestOnly())
   {
      srf->setZTest(GFX_ZTEST);
      pa->drawTriangle( pFace->fVIP, first);
      srf->setZTest(GFX_ZTEST_AND_WRITE);
   }
   else
      pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingFlat   | MatTexture | TextureTranslucent:
//--------------------------------------------------------------------------------
void matrenderFTU(const Material * mat, const char * face)
{
   mat,face;
   
   // not implemented, use shading none
}


//--------------------------------------------------------
// transparent
//--------------------------------------------------------

//--------------------------------------------------------------------------------
// ShadingSmooth | MatTexture | TextureTransparent:
//--------------------------------------------------------------------------------
void matrenderSTA(const Material * mat, const char * face)
{
   mat,face;

   // not implemented -- use shading none
}

//--------------------------------------------------------------------------------
// ShadingNone   | MatTexture | TextureTransparent:
//--------------------------------------------------------------------------------
void matrenderNTA(const Material * mat, const char * face)
{
   pa->useTextures( true );
   srf->setFillMode(GFX_FILL_TEXTURE);
   srf->setTexturePerspective( false );

   srf->setTransparency(TRUE);

   NoShade();

   if (shapeInst->isPerspective())
      srf->setTexturePerspective(true);

   pa->useIntensities( false );

   if (shapeInst->getAlwaysAlpha())
   {
      srf->setAlphaSource(GFX_ALPHA_CONSTANT);
      srf->setConstantAlpha(shapeInst->getAlwaysAlphaValue());
   }
   else
      srf->setAlphaSource(GFX_ALPHA_NONE);

   srf->setTextureMap( mat->getTextureMap() );

   pa->drawTriangle( pFace->fVIP, first);
}

//--------------------------------------------------------------------------------
// ShadingFlat   | MatTexture | TextureTransparent:
//--------------------------------------------------------------------------------
void matrenderFTA(const Material * mat, const char * face)
{
   mat,face;
   
   // not implemented, use shading none
}

//--------------------------------------------------------------------------------
// Draw-only twins (Material::fnRenderSame, the original +8 renderer).  CelAnimMesh::render
// calls one for a face whose material equals the previous face's, so the surface state the
// full renderer set (fill mode, texture, alpha, transparency) is still current: each twin only
// lights its vertices / sets the shade and draws.  Flat shading here sets the shade SOURCE
// before the constant (original order).
//--------------------------------------------------------------------------------

#define FlatShadeSame() \
   int idx = pFace->fVIP[0].fVertexIndex;               \
   pa->lightPoint( first + idx, fVerts[ idx ],          \
                  scale, origin );                      \
   TransformedVertex & tv =                             \
      pa->getTransformedVertex( first + idx );          \
   ColorF &intens = tv.fColor.color;                    \
   float sh = intens.red * 0.299f +                     \
              intens.blue * 0.587f +                    \
              intens.green * 0.114f;                    \
   if (sh > 1.0f)                                       \
      sh = 1.0f;                                        \
   srf->setShadeSource( GFX_SHADE_CONSTANT );           \
   srf->setConstantShade( sh )

#pragma argsused
//@WRITTEN 0x0061dd2c matrenderSTSame
void matrenderSTSame(const Material * mat, const char * face)
{
   SmoothShade();
   pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061dffc matrenderFTSame
void matrenderFTSame(const Material * mat, const char * face)
{
   FlatShadeSame();
   pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061e18c matrenderNRSame
void matrenderNRSame(const Material * mat, const char * face)
{
   NoShade();
   pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061e1c4 matrenderFRSame
void matrenderFRSame(const Material * mat, const char * face)
{
   FlatShadeSame();
   pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061e354 matrenderNTSame
void matrenderNTSame(const Material * mat, const char * face)
{
   NoShade();
   pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061e38c matrenderSRSame
void matrenderSRSame(const Material * mat, const char * face)
{
   SmoothShade();
   pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061e65c matrenderNPSame
void matrenderNPSame(const Material * mat, const char * face)
{
   NoShade();
   pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061e694 matrenderFPSame
void matrenderFPSame(const Material * mat, const char * face)
{
   FlatShadeSame();
   pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061e824 matrenderSPSame
void matrenderSPSame(const Material * mat, const char * face)
{
   SmoothShade();
   pa->drawTriangle( pFace->fVIP, first);
}

// The translucent twin keeps the z-test-only bracket (a ShapeInstance flag).
#pragma argsused
//@WRITTEN 0x0061eaf4 matrenderNTUSame
void matrenderNTUSame(const Material * mat, const char * face)
{
   NoShadeTextureTranslucent();
   if (shapeInst->getTranslucentZTestOnly())
   {
      srf->setZTest(GFX_ZTEST);
      pa->drawTriangle( pFace->fVIP, first);
      srf->setZTest(GFX_ZTEST_AND_WRITE);
   }
   else
      pa->drawTriangle( pFace->fVIP, first);
}

#pragma argsused
//@WRITTEN 0x0061eb64 matrenderNTASame
void matrenderNTASame(const Material * mat, const char * face)
{
   NoShade();
   pa->drawTriangle( pFace->fVIP, first);
}

}; // namespace TS
