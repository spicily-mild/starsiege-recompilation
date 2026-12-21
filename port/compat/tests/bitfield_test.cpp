// bitfield layout probe: the three bitfield structs of the 1.004 headers, copied (itrgeometry.h 71-82, 102-111; p_edge.h 43-51)
#include <stdio.h>
#include <string.h>
#include <stddef.h>
typedef unsigned char UInt8; typedef unsigned short UInt16; typedef unsigned long UInt32; typedef short Int16;
typedef unsigned long DWORD;
struct Box3F { float a[6]; };
struct Point2 { UInt8 x, y; };
struct Surface {
  UInt8 type: 1; UInt8 textureScaleShift: 4; UInt8 applyAmbient: 1; UInt8 visibleToOutside: 1; UInt8 planeFront: 1;
  UInt8 material; Point2 textureSize; Point2 textureOffset; UInt16 planeIndex; UInt32 vertexIndex; UInt32 pointIndex;
  UInt8 vertexCount; UInt8 pointCount;
};
struct BSPLeafEmpty {
  UInt16 flags : 1; UInt16 pvsCount : 15; UInt16 surfaceCount; UInt32 pvsIndex; UInt32 surfaceIndex; UInt32 planeIndex;
  Box3F box; UInt16 planeCount;
};
struct span_t { union { struct { unsigned int count : 11; unsigned int x : 11; unsigned int y : 10; } sp; DWORD num; } u; };
static void dump(const char *n, const void *p, int sz) {
  printf("%s size %d:", n, sz); for (int i = 0; i < sz; i++) printf(" %02x", ((const unsigned char*)p)[i]); printf("\n");
}
int main() {
  Surface s; memset(&s, 0, sizeof s);
  s.type = 1; dump("Surface.type=1", &s, 2); memset(&s, 0, sizeof s);
  s.textureScaleShift = 0xF; dump("Surface.tss=15", &s, 2); memset(&s, 0, sizeof s);
  s.applyAmbient = 1; dump("Surface.amb=1", &s, 2); memset(&s, 0, sizeof s);
  s.visibleToOutside = 1; dump("Surface.vis=1", &s, 2); memset(&s, 0, sizeof s);
  s.planeFront = 1; dump("Surface.pf=1", &s, 2); memset(&s, 0, sizeof s);
  s.material = 0x77; dump("Surface.material", &s, 2);
  printf("Surface size %d material@%d textureSize@%d planeIndex@%d vertexIndex@%d pointIndex@%d vertexCount@%d\n",
    (int)sizeof(Surface), (int)offsetof(Surface, material), (int)offsetof(Surface, textureSize), (int)offsetof(Surface, planeIndex),
    (int)offsetof(Surface, vertexIndex), (int)offsetof(Surface, pointIndex), (int)offsetof(Surface, vertexCount));
  BSPLeafEmpty b; memset(&b, 0, sizeof b);
  b.flags = 1; dump("Leaf.flags=1", &b, 4); memset(&b, 0, sizeof b);
  b.pvsCount = 0x7FFF; dump("Leaf.pvs=7fff", &b, 4); memset(&b, 0, sizeof b);
  b.surfaceCount = 0x1234; dump("Leaf.surf", &b, 4);
  printf("Leaf size %d pvsIndex@%d box@%d planeCount@%d\n", (int)sizeof(BSPLeafEmpty), (int)offsetof(BSPLeafEmpty, pvsIndex),
    (int)offsetof(BSPLeafEmpty, box), (int)offsetof(BSPLeafEmpty, planeCount));
  span_t t; t.u.num = 0; t.u.sp.count = 0x7FF; dump("span.count", &t, 4);
  t.u.num = 0; t.u.sp.x = 0x7FF; dump("span.x", &t, 4);
  t.u.num = 0; t.u.sp.y = 0x3FF; dump("span.y", &t, 4);
  printf("span size %d\n", (int)sizeof(span_t));
  return 0;
}
