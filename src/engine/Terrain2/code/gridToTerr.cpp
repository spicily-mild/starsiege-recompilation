//------------------------------------------------------------------------------
// Description
//    1.004: builds the new terrain's file from a grid file: a centre block and
//    one edge block (sharing the centre's light map) repeated around it.
//
//------------------------------------------------------------------------------

#if STARSIEGE_VERSION >= 1004

#include "types.h"
#include "grdFile.h"
#include "grdBlock.h"
#include "terrData.h"

//------------------------------------------------------------------------------
// The squares of a level start on multiples of the level's size.

//@1004 0x006056c0
static void alignToLevel(Point2I &pos, int level)
{
   UInt32 mask = ~((1 << level) - 1);
   pos.x &= mask;
   pos.y &= mask;
}

//@1004 0x006056d4
static void pinSquare(TerrainBlock *block, int level, Point2I pos)
{
   if(level > 2)
      return;
   alignToLevel(pos, level);
   UInt32 size = 1 << level;
   block->findSquare(level, pos)->flags |= GridSquare::Pinned;
   block->findSquare(level, Point2I(pos.x + size, pos.y))->flags |= GridSquare::Pinned;
   block->findSquare(level, Point2I(pos.x, pos.y + size))->flags |= GridSquare::Pinned;
   block->findSquare(level, Point2I(pos.x + size, pos.y + size))->flags |= GridSquare::Pinned;

   level++;
   if(level > 2)
      return;
   size = 1 << level;
   if(size <= pos.x)
      pinSquare(block, level, Point2I(pos.x - size, pos.y));
   if(size <= pos.y)
      pinSquare(block, level, Point2I(pos.x, pos.y - size));
   pinSquare(block, level, Point2I(pos.x + size, pos.y));
   pinSquare(block, level, Point2I(pos.x, pos.y + size));
}

//@1004 0x006058bc
static void pinParents(TerrainBlock *block, int level, const Point2I &pos)
{
   if(level)
   {
      block->findSquare(level, pos)->flags |= GridSquare::Pinned;
      pinParents(block, level - 1, pos);
   }
   else
      pinSquare(block, 0, pos);
}

//@1004 0x0060592c
static void pinAllLevels(TerrainBlock *block, int level, const Point2I &pos)
{
   for(int i = 0; i < TerrainBlock::BlockShift; i++)
      block->findSquare(i, pos)->flags |= GridSquare::Pinned;
}

//------------------------------------------------------------------------------
// The grid file's blocks are 64 squares on a side; a terrain position of 256
//  is the far edge of the last one.

//@1004 0x00605984
static GridBlock *getGridBlock(GridFile *gf, const Point2I &origin, const Point2I &pos)
{
   Point2I bp = pos;
   bp.x >>= 6;
   bp.y >>= 6;
   if(bp.x == 4)
      bp.x = 3;
   if(bp.y == 4)
      bp.y = 3;
   if(origin.x)
      bp.x += 4;
   if(origin.y)
      bp.y += 4;
   return gf->getBlock(bp);
}

//@1004 0x006059e0
static void getGridBlockPos(const Point2I &pos, Point2I &bPos)
{
   if(pos.x == 256)
      bPos.x = 64;
   else
      bPos.x = pos.x % 64;
   if(pos.y == 256)
      bPos.y = 64;
   else
      bPos.y = pos.y % 64;
}

//@1004 0x00605a28
static TerrainBlock *createBlock(GridFile *gf, GFXBitmap *lm, BYTE *textureVals, int originX, int originY)
{
   TerrainBlock *blk = new TerrainBlock(lm);
   GFXBitmap *lightMap = blk->lightMap;
   GFXBitmap *baseTextureMap = blk->baseTextureMap;
   int i, j;      // unused: the frame has two slots nothing reads here

   GridBlock *block = getGridBlock(gf, Point2I(originX, originY), Point2I(0, 0));

   blk->materialMap = new GridBlock::Material[(TerrainBlock::BlockSize - 1) * (TerrainBlock::BlockSize - 1)];
   blk->materialList = gf->getMaterialList();
   blk->paletteIndex = blk->materialList->getMaterial(1).getTextureMap()->paletteIndex;
   baseTextureMap->paletteIndex = blk->paletteIndex;
   blk->dynamicLightMap->paletteIndex = blk->paletteIndex;

   int numMaterials = blk->materialList->getMaterialsCount();

   // k outside the for: the original sets it to 0 above the palette stores
   int k;
   for(k = 0; k < TerrainBlock::BlockSize; k++)
   {
      for(int j = 0; j < TerrainBlock::BlockSize; j++)
      {
         Point2I bPos;
         getGridBlockPos(Point2I(k, j), bPos);
         block = getGridBlock(gf, Point2I(originX, originY), Point2I(k, j));
         UInt16 *glm = block->getLightMap();
         float height = block->getHeight(0, bPos)->height;

         // ensure the height is withing our range (0->2047) 2^11-1
         if(height < 0.0f)
            height = 0.0f;
         if(height >= 2047.0f)
            height = 2047.0f;

         // add the height as fixedpoint
         int index = k + j + (j << TerrainBlock::BlockShift);
         blk->heightMap[index] = floatToFixed(height);

         if(k < TerrainBlock::BlockSize - 1 && j < TerrainBlock::BlockSize - 1)
         {
            if(blk->ownsLightMap)
            {
               index = bPos.x + bPos.y + (bPos.y << 6);
               UInt16 lmsrc = glm[index];
               *((UInt16*)lightMap->getAddress(k,j)) = lmsrc;
            }

            BYTE *tMapPtr = baseTextureMap->getAddress(k,j);
            GridBlock::Material *material = block->getMaterial(0, bPos);

            if(material->index >= numMaterials)
            {
               AssertWarn(0, avar("Material index found to be out of range: %d/%d at %d-%d. Setting to 0.",
                  material->index, numMaterials, k, j));
               material->index = 0;
            }
            else
               *blk->getMaterial(k, j) = *material;
            *tMapPtr = textureVals[material->index];
         }
      }
   }
   blk->buildGridMap();

   // pin the terrain squares under the grid file's pinned squares (level 0
   //  only; the block is a scope of its own in the original)
   int level = 0;
   {
      int gridCount = 1 << (6 - level);
      int gridStep = 64 / gridCount;
      int squareCount = 1 << (TerrainBlock::BlockShift - level);
      int squareSize = (TerrainBlock::BlockSize - 1) / squareCount;

      for(int x = 0; x < squareCount; x++)
         for(int y = 0; y < squareCount; y++)
         {
            Point2I gPos;
            Point2I tPos(x * squareSize, y * squareSize);
            getGridBlockPos(Point2I(x * gridStep, y * gridStep), gPos);
            block = getGridBlock(gf, Point2I(originX, originY), Point2I(x * gridStep, y * gridStep));
            if(block->isSquarePinned(level, gPos))
               pinAllLevels(blk, level, tPos);
         }
   }
   return blk;
}

//@1004 0x00605e68
TerrainFile *createFileFromGridFile(GridFile *gf)
{
   TerrainFile *ret = new TerrainFile;
   ret->squareSize = 32;

   int i, j;

   BYTE textureVals[256];
   TSMaterialList *materialMap = gf->getMaterialList();

   for(int i = 0; i < 256; i++)
   {
      if(materialMap->getMaterialsCount() <= i)
         break;

      GFXBitmap *textureMap = (GFXBitmap *)materialMap->getMaterial(i).getTextureMap();
      if(textureMap)
         textureVals[i] = *(textureMap->getDetailLevel(textureMap->detailLevels - 1));
      else
         textureVals[i] = 0;
   }

   TerrainBlock *blk = createBlock(gf, NULL, textureVals, 256, 256);
   TerrainBlock *edgeBlk = createBlock(gf, blk->lightMap, textureVals, 0, 0);

   for(i = 0; i < TerrainFile::FileSize; i ++)
      for(j = 0; j < TerrainFile::FileSize; j ++)
         ret->blockMap[i][j] = edgeBlk;
   ret->blockMap[1][1] = blk;
   return ret;
}

#endif
