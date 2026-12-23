#ifndef _SSHUDLAYOUT_H_
#define _SSHUDLAYOUT_H_

#include <simBase.h>
#include <m_point.h>

class StreamIO;

#define SS_HUD_LAYOUT_STREAM_FORMAT 2
#define SS_HUD_LAYOUT_SETTINGS_COUNT 5

namespace Hud
{

// One settings word: most hold flag bits, but a meter may keep a float (the preview angle) in its word.
union HudLayoutWord
{
   Int32 bits;
   float real;
};

// The per-element settings words the layout object stores and each meter copies whole on load/save.
// A struct (not a bare array) so the copy is the original aggregate assignment, indexed like an array.
class HudLayoutSettings
{
public:
   HudLayoutWord words[ SS_HUD_LAYOUT_SETTINGS_COUNT ];

   Int32 &operator[]( Int32 index ) { return words[ index ].bits; }
   const Int32 &operator[]( Int32 index ) const { return words[ index ].bits; }
   float &real( Int32 index ) { return words[ index ].real; }
   const float &real( Int32 index ) const { return words[ index ].real; }
};

enum { LayoutElementCount = 18 };

class HudLayout : public SimObject
{
public:
   DECLARE_PERSISTENT( HudLayout );

   // The constructor initializes 18 records with stride 0x20.
   class ElementState
   {
   public:
      bool enabled;                      // read by HUD show/hide and normalized on stream read
      UInt8 alignmentBytes[ 3 ];         // left untouched by constructor/stream routines
      Point2F fraction;                  // HudBaseCtrl placement input
      HudLayoutSettings settings;        // copied by layout load/save; roles unresolved

      ElementState() {}
   };

   ElementState elements[ LayoutElementCount ];
   Int32 paletteIndex;                        // saved HUD color-scheme selection

   // The saved placement of one element group, by value (HudBaseCtrl::onAdd: the group sits in a
   // callee-saved register across the copy into the argument's stack space).
   Point2F getFraction( Int32 group ) const { return elements[ group ].fraction; }

   HudLayout();
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );

   // (the processEvent and processQuery slots): a layout takes no events and answers no queries.
   bool processEvent( const SimEvent * ) { return false; }
   bool processQuery( SimQuery * ) { return false; }
};

HudLayout *getOrCreateHudLayoutDefaults( SimManager *manager );

}  // namespace Hud

#endif
