#ifndef _SSHUDMANAGER_H_
#define _SSHUDMANAGER_H_

//=================================================================================================
//
//    RTTI descriptor  'SimGui::HudManager', sizeof 0x288, one base SimGui::TSControl
//                                 (0x260) at the start, one destructible member Vector<Hud::MeterType>
//    vtable  61 slots, TSControl's 61 with 12 overrides and none appended:
//                                 5 getClass, 7, 8 processEvent,
//                                 13 onAdd, 14 onRemove, 18 onDeleteNotify,
//                                 30 onRender, 32 resize, 36
//                                 findHitControl, 43 onPreRender, 44 onWake,
//                                 58 onRightMouseDown
//    responder  stored by the constructor
//    persistent tag   'EShm'      registered by the ES persistent-tag TU (getClass sits in
//                                 the registration block), here SimGui/code/simGuiPersTags.cpp
//    factory  operator new(0x288), constructor
//
// The members' own TU is SimGui/code/ssHudManager.cpp.  Five of its bodies
// were transcribed earlier as free functions and keep those names (their pairs are keyed on them):
// HudManager::setViewportFlags (ssShellScreens.cpp), HudManager::get
// and SimGui::HudManager::eventSetNotifiedRefs, SimGui::Control::refreshHudElementIfShown
// and refreshHudElementsInGroup
//
// Replaces two things. (1) SimGui::ESHmControl, the tag stand-in in simGuiPersTags.cpp that was
// already this class's layout under another name.
//
// The hud element classes: Some are declared in SimGui/inc/ssHudControls.h: HudBaseCtrl, HudSimpleText,
// HudBitmapCtrl, HudCloseBox, HudMeterCheckBox, HudPalModCtrl, HudMtrCtrl and meters HudMtrSelectPopUp, HudMtrShields, HudMtrIntDamage,
// HudMtrTimer. HudMtrChatRecieve is in game/inc/ssHudMtrChatRecieve.h. The element-table children are
// SimGui::HudMtrCtrl (0x298 B) built by name from the element table, and the casts to it are the
// real ones. The two camera labels are HudSimpleText controls created in onWake. Specialized headers
// declare HudMtrRadar, HudMtrAimReticle, HudMtrWeapDisplay, HudMtrDamage, HudMtrTarget, HudMtrCommand
// and HudDlgPrefPopUp; their factories are in simGuiPersTags.cpp. An unknown factory name retains
// the original null-result/dereference behavior.
//=================================================================================================

#include <simGuiTSCtrl.h>
#include <ssHudManagerLayout.h>

class SimEvent;
class Vehicle;

namespace SimGui
{

enum
{
   HudManagerObjectId = 0x28b,
   HudLayoutObjectId  = 0x27b
};

class HudManager : public TSControl
{
   typedef TSControl Parent;

public:
   DECLARE_PERSISTENT( HudManager );

   SS_HUDMANAGER_MEMBERS                                     // ssHudManagerLayout.h

   // One row of the element table, 18 rows of 0x1c bytes (read out of the image:
   // row r's first field is r, then the control tag, then the class name Persistent::create is given).
   struct ElementRow
   {
      Int32       group;            // addHudElement replaces any element of the same group
      DWORD       tag;              // the element control's tag (findControlWithTag)
      Int32       blinkMode;        // passed to HudMtrCtrl::setBlinkConfiguration
      float       blinkInterval;    // seconds between blink ticks
      Int32       blinkTicks;       // tick-count threshold
      DWORD       helpTag;
      const char *className;
   };
   static const ElementRow ElementTable[ 18 ];

   HudManager();
   static HudManager *get();                                 // ssHercEvents.cpp: the client manager's, or null
   static void setViewportFlags( bool flag0, bool flag1 );   // ssShellScreens.cpp: then re-lay the HUD
   // ~HudManager: implicit (see the .cpp)

   bool processEvent( const SimEvent *event );
   bool onAdd();
   void onRemove();
   void onDeleteNotify( SimObject *object );
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void resize( const Point2I &newPosition, const Point2I &newExtent );
   Control *findHitControl( const Point2I &pt );
   void onPreRender();
   void onWake();                                            // creates low/high camera labels
   void onRightMouseDown( const Event &event );

   void eventSetNotifiedRefs( Vehicle *vehicle );
   void setClientCursorVisible( Int32 visible );
   void addHudElement( Int32 id );
   void removeHudElement( Int32 id );
   void removeDeletableHudElements();
   void showHudElement( Int32 id );
   void hideHudElement( Int32 id );
   bool processCursorVisibilityEvent( const SimEvent *event );
   void setCameraLabelText( Int32 index, const char *text );
   void setCameraLabelPositionFraction( Int32 index, Point2F fraction );
   void setCameraLabelVisible( Int32 index, bool visible );
};

}  // namespace SimGui

#endif // _SSHUDMANAGER_H_
