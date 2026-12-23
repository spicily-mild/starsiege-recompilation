// live1.cpp's shape with the whole body in an inline, the out-of-line function only calling it.
struct TRow { char pad[ 0xb8 ]; float base; };
struct BRow { char pad[ 0xb4 ]; float capacity; };
struct BRef { const BRow *row; };
#define BODY_FIELDS const TRow *type; float level; unsigned char en; char pad[ 0x13 ]; BRef battery;

struct R20 { BODY_FIELDS
   float capi() const
   {
      const TRow *t;
      if( ( t = type ) != 0 )
      {
         const BRow * const &b = battery.row;
         return ( b ? b->capacity : 0.0f ) + t->base;
      }
      return 0.0f;
   }
   float cap() const;
};
float R20::cap() const { return capi(); }

struct R21 { BODY_FIELDS
   float capi() const
   {
      const TRow *t = type;
      if( !t )
         return 0.0f;
      const BRow * const &b = battery.row;
      return ( b ? b->capacity : 0.0f ) + t->base;
   }
   float cap() const;
};
float R21::cap() const { return capi(); }

struct R22 { BODY_FIELDS };
static inline float capOf( const R22 *s )
{
   const TRow *t;
   if( ( t = s->type ) != 0 )
   {
      const BRow * const &b = s->battery.row;
      return ( b ? b->capacity : 0.0f ) + t->base;
   }
   return 0.0f;
}
float cap22( const R22 *s ) { return capOf( s ); }

struct R23 { BODY_FIELDS float cap() const; };
static inline float battOf( const BRow * const &b ) { return b ? b->capacity : 0.0f; }
float R23::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
      return battOf( battery.row ) + t->base;
   return 0.0f;
}
