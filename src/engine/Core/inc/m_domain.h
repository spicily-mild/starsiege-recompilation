//----------------------------------------------------------------------------
// m_domain.h
//
// stable build (math-error freeze fix): guards for the domains of the
// RTL's acos, asin and atan2. Borland's RTL reports acos/asin of a value outside
// [-1, 1], atan2( 0, 0 ) and a NaN argument through _matherr, whose default opens
// a modal box ("acos: DOMAIN error") that froze a 192-AI City run on the radar.
// A ratio or dot product that should be in [-1, 1] can leave it by rounding, and
// a NaN or infinite position makes every ratio NaN.
//
// NaN and infinity are found from the bits, not by comparison: Borland 5.02 x87
// compares ignore the unordered flag, so ( v != v ) and ( v < 1.0f ) are not
// reliable for a NaN.
//
// Include only where a guard is used; nothing here changes m_acos/m_asin/m_atan.
//----------------------------------------------------------------------------

#ifndef _M_DOMAIN_H_
#define _M_DOMAIN_H_

#include <math.h>

// true unless v is a NaN or an infinity (exponent bits all set)
inline bool m_isFiniteF( const float v )
{
   return ( *reinterpret_cast<const unsigned long *>( &v ) & 0x7F800000UL ) != 0x7F800000UL;
}

// v clamped to [-1, 1]; a NaN gives nanValue, +inf gives 1, -inf gives -1
inline float m_clampUnitF( const float v, const float nanValue )
{
   if( !m_isFiniteF( v ) )
   {
      if( ( *reinterpret_cast<const unsigned long *>( &v ) & 0x007FFFFFUL ) != 0 )
         return nanValue;
      return ( *reinterpret_cast<const unsigned long *>( &v ) & 0x80000000UL ) ? -1.0f : 1.0f;
   }
   if( v > 1.0f )
      return 1.0f;
   if( v < -1.0f )
      return -1.0f;
   return v;
}

// acos of v clamped to [-1, 1]; a NaN gives angle 0
inline float m_acosSafe( const float v )
{
   return (float) acos( (double) m_clampUnitF( v, 1.0f ) );
}

// asin of v clamped to [-1, 1]; a NaN gives angle 0
inline float m_asinSafe( const float v )
{
   return (float) asin( (double) m_clampUnitF( v, 0.0f ) );
}

// m_atan( x, y ) (= atan2( y, x )); both zero or either not finite gives 0
inline float m_atanSafe( const float x, const float y )
{
   if( !m_isFiniteF( x ) || !m_isFiniteF( y ) || ( x == 0.0f && y == 0.0f ) )
      return 0.0f;
   return (float) atan2( (double) y, (double) x );
}

#endif // _M_DOMAIN_H_
