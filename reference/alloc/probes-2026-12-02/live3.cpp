// Does bcc32 keep `this->type` from the test for a later read (global CSE), and what it does to `this`'s range.
struct TRow { char pad[ 0xb8 ]; float base; };
struct BRow { char pad[ 0xb4 ]; float capacity; };
struct BRef { const BRow *row; };
#define BODY_FIELDS const TRow *type; float level; unsigned char en; char pad[ 0x13 ]; BRef battery;

struct R30 { BODY_FIELDS float cap() const; };
float R30::cap() const
{
   if( type )
      return type->base;
   return 0.0f;
}

struct R31 { BODY_FIELDS float cap() const; };
float R31::cap() const
{
   if( type )
   {
      const BRow * const &b = battery.row;
      return ( b ? b->capacity : 0.0f ) + type->base;
   }
   return 0.0f;
}

struct R32 { BODY_FIELDS float cap() const; };
float R32::cap() const
{
   if( type )
   {
      const BRow * const &b = battery.row;
      return type->base + ( b ? b->capacity : 0.0f );
   }
   return 0.0f;
}

struct R33 { BODY_FIELDS float cap() const; };
float R33::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      if( b )
         return b->capacity + t->base;
      return 0.0f + t->base;
   }
   return 0.0f;
}

struct R34 { BODY_FIELDS float cap() const; };
float R34::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      float c = b ? b->capacity : 0.0f;
      return c + t->base;
   }
   return 0.0f;
}

struct R35 { BODY_FIELDS float cap() const; };
float R35::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRef &r = battery;
      return ( r.row ? r.row->capacity : 0.0f ) + t->base;
   }
   return 0.0f;
}
