/* g_bm.c - rbgfxio.lib:g_bm in C: turns a DIB upside down in place, a dword of the top row against one of the bottom row.
 * Limits of the original, kept: the rows are swapped in whole dwords (a DIB stride always is), a stride below 4 counts 2^32
 * dwords, and the row pointers are compared signed (a bitmap across the 2 GB line stops after one pair of rows). */
#include "asmc.h"

void gfxBitmapInvert(U8 *top, U8 *bottom, U32 stride)
{
   do {
      U32 n = stride >> 2;
      do {
         U32 a = *(U32 *)top, b = *(U32 *)bottom;
         *(U32 *)top = b;
         *(U32 *)bottom = a;
         top += 4;
         bottom += 4;
      } while (--n);
      bottom -= 2 * stride;
   } while ((S32)top < (S32)bottom);
}
