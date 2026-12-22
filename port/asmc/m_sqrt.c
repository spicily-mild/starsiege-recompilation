/* m_sqrt.c - rbml.lib:m_sqrt in C: the integer square root, one result bit per step. */
#include "asmc.h"

U32 m_sqrt_(U32 n)
{
   U32 root, square, bit, twice, next;
   int k;
   if (n == 0)
      return 0;
   k = (31 - __builtin_clz(n)) >> 1;
   root = 1u << k;
   square = root << k;
   bit = root >> 1;
   while (bit) {
      --k;
      twice = (root << k) << 1;                 /* 2 * root * bit */
      next = (bit << k) + square + twice;       /* (root + bit)^2 */
      while (next > n) {
         --k;
         bit >>= 1;
         if (!bit)
            return root;
         twice >>= 1;
         next = (bit << k) + square + twice;
      }
      root += bit;
      bit >>= 1;
      square = next;
   }
   return root;
}
