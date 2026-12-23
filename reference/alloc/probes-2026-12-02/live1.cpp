// What keeps `this` live through a return expression with no code (reference/BCC32-ALLOCATOR.md, "What keeps a
// value live without code"): Reactor::capacity's shape (0x0054f380), each variant a member of its own struct so
// the bodies compile alone.  Run: probe.py live1.cpp [NAME] --asm.  The original: this EAX, t ECX, the row
// reference EDX (`lea edx,[eax+0x1c]; cmp [edx],0; je; mov edx,[edx]; fld [edx+0xb4]`).
struct TRow { char pad[ 0xb8 ]; float base; };
struct BRow { char pad[ 0xb4 ]; float capacity; };
struct BRef { const BRow *row; };

#define BODY_FIELDS const TRow *type; float level; unsigned char en; char pad[ 0x13 ]; BRef battery;

struct R0 { BODY_FIELDS float cap() const; };
float R0::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      return ( b ? b->capacity : 0.0f ) + t->base;
   }
   return 0.0f;
}

struct R1 { BODY_FIELDS float cap() const; };
float R1::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      return ( b ? b->capacity : 0 ) + t->base;
   }
   return 0.0f;
}

struct R2 { BODY_FIELDS float cap() const; };
float R2::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      return t->base + ( b ? b->capacity : 0.0f );
   }
   return 0.0f;
}

struct R3 { BODY_FIELDS float cap() const; };
float R3::cap() const
{
   const TRow *t = type;
   if( !t )
      return 0.0f;
   const BRow * const &b = battery.row;
   return ( b ? b->capacity : 0.0f ) + t->base;
}

struct R4 { BODY_FIELDS float cap() const; };
float R4::cap() const
{
   float c = 0.0f;
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      c = ( b ? b->capacity : 0.0f ) + t->base;
   }
   return c;
}

struct R5 { BODY_FIELDS float none() const { return 0.0f; } float cap() const; };
float R5::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      return ( b ? b->capacity : none() ) + t->base;
   }
   return 0.0f;
}

struct R11 { BODY_FIELDS float cap() const; };
float R11::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      return ( b ? b->capacity : 0.0 ) + t->base;
   }
   return 0.0f;
}

struct R12 { BODY_FIELDS float cap() const; };
float R12::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      return ( b ? (double) b->capacity : 0.0 ) + (double) t->base;
   }
   return 0.0f;
}

struct R14 { BODY_FIELDS };
float cap14( const R14 *s )
{
   const TRow *t;
   if( ( t = s->type ) != 0 )
   {
      const BRow * const &b = s->battery.row;
      return ( b ? b->capacity : 0.0f ) + t->base;
   }
   return 0.0f;
}

struct R15 { BODY_FIELDS double cap() const; };
double R15::cap() const
{
   const TRow *t;
   if( ( t = type ) != 0 )
   {
      const BRow * const &b = battery.row;
      return ( b ? b->capacity : 0.0f ) + t->base;
   }
   return 0.0f;
}
