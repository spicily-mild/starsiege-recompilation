// A reference parameter `const P3 &point`: can any form put an address node over point's OWN record (the pointer
// behind the reference) into the IR?  ssProjectilePointVisibleToLocalView's question (0x0044d9ac).  addrsites.py.
struct P3 { float x, y, z; };
static inline void dropRef( const P3 &p ) { p; }
static inline void dropAddr( const P3 &p ) { &p; }
static inline void dropPtrRef( const P3 *const &p ) { p; }
static inline const P3 &passOn( const P3 &p ) { return p; }
float g;
void addrStmt( int k, const P3 &point ) { &point; g = point.x + point.y + point.z; }
void refCast( int k, const P3 &point ) { (const P3 &) point; g = point.x + point.y + point.z; }
void inlRef( int k, const P3 &point ) { dropRef( point ); g = point.x + point.y + point.z; }
void inlAddr( int k, const P3 &point ) { dropAddr( point ); g = point.x + point.y + point.z; }
void inlPtrRef( int k, const P3 &point ) { dropPtrRef( &point ); g = point.x + point.y + point.z; }
void inlPass( int k, const P3 &point ) { passOn( point ); g = point.x + point.y + point.z; }
void refLocal( int k, const P3 &point ) { const P3 &q = point; g = q.x + point.y + point.z; }
void ptrParam( int k, const P3 *point ) { (const P3 *&) point; g = point->x + point->y + point->z; }
