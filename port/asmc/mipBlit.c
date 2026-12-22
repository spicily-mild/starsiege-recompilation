/* mipBlit.c - Terrain mipBlit.obj in C: copies one square terrain tile into the composite texture, flipped or rotated by
 * the steps the caller gives (grdMipMake.cpp).  dst_width counts dwords, rows is the number of rows; dst_width 0 is the
 * 2 by 2 tile, whatever rows says.  rows 0 means 2^32, as in the original.  Four source bytes are read before each store. */
#include "asmc.h"

void MipBlt(const U8 *src, S32 src_inc, U8 *dst, S32 dst_width, S32 rows, S32 src_adjust, S32 dst_adjust)
{
   U32 a;
   S32 n;
   if (dst_width == 0) {
      a = src[0] | src[src_inc] << 8;
      *(U16 *)dst = a;
      src += 2 * src_inc + src_adjust;
      dst += 2 + dst_adjust;
      a = src[0] | src[src_inc] << 8;
      *(U16 *)dst = a;
      return;
   }
   do {
      n = dst_width;
      do {
         a = *src;       src += src_inc;
         a |= *src << 8;  src += src_inc;
         a |= *src << 16; src += src_inc;
         a |= (U32)*src << 24; src += src_inc;
         *(U32 *)dst = a;
         dst += 4;
      } while (--n);
      dst += dst_adjust;
      src += src_adjust;
   } while (--rows);
}
