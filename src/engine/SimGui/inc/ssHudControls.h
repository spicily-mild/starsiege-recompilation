#ifndef _SSHUDCONTROLS_H_
#define _SSHUDCONTROLS_H_

//=================================================================================================
// The original HUD control classes under their original names (SimGui::Hud*), HudBaseCtrl at the root.
//
//    SimGui::ActiveCtrl (0x1bc)
//     +-- HudBaseCtrl            0x1e8  responder
//          +-- HudBitmapCtrl     0x1fc  responder
//          +-- HudSimpleText     0x278  responder
//          |    +-- HudCloseBox  0x27c  responder
//          |    +-- HudMeterCheckBox 0x284 responder
//          |    +-- HudPalModCtrl 0x27c  responder
//          +-- HudMtrCtrl        0x298  responder
//               +-- HudMtrSelectPopUp 0x2c0  responder
//               +-- HudMtrShields     0x408  responder
//               +-- HudMtrIntDamage   0x2d8  responder
//               +-- HudMtrTimer       0x2ec  responder
//
// Where each fact comes from. Sizes, bases and the destructible members: the Borland RTTI class records.
// Member offsets and initial values: each class's constructor read whole.
// Unrecovered fields and gaps remain explicit debt; recover meaningful names from their consumers instead of
// encoding offsets in names. Role names are hypotheses; the cited offsets and instruction addresses record
// the evidence in the .cpp files.
//
// The persistent tags ('HUDb' 'Ehbc' 'HUst' 'EScb' 'ESmc' 'EShp' 'EShb' 'EShu' 'ESsh' 'ESid' 'EStm') are registered by
// the ES persistent-tag TU (SimGui/code/simGuiPersTags.cpp), as in the original static-init table at
// where each class's getClass sits.
//
// Unrecovered inherited overrides remain explicit debt; parent behavior does not
// establish the original implementation. Hud::HudLayout is declared in ssHudLayout.h.
//=================================================================================================

#include <simGuiActiveCtrl.h>
#include <g_font.h>
#include <g_bitmap.h>
#include <resManager.h>
#include <tVector.h>
#include <m_point.h>
#include <ssHudLayout.h>
#include <ssHudManagerLayout.h>
#include <ssHudResources.h>

class Vehicle;
class SimManager;
class Damage;

// (the HudLayout TU, ssHudCtrls.cpp here): does the canvas client area reach 600 x 380?
Int32 hudCanvasMeetsMinResolution( SimManager *manager );

namespace SimGui
{

class TextWrap;

// The element type of HudMtrCtrl's Vector (the original record names it 'Vector<SimGui::OptionType>',
// RTTI, tpSize 0x10).  Elements are 4 bytes; the values written are 0, 1, 7, 8 and 9
// (the constructors). Descriptive enumerators follow the checkbox renderer's switch and the original
// option strings; original enumerator spellings are unknown.
enum OptionType
{
   OptionOn = 0,
   OptionOff,
   OptionRotate,
   OptionAnimate,
   OptionRotateAndAnimate,
   OptionTrack,
   OptionTrackAndAnimate,
   OptionSolidBackground,
   OptionInnerBackground,
   OptionBackground
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudBaseCtrl, 0x1e8 B.  The root of the HUD controls: a position given as a
// fraction of the content control, an "interactive" mode the HUD cursor switches on
// and the element's index into HudManager::ElementTable.
//-------------------------------------------------------------------------------------------------
class HudBaseCtrl : public ActiveCtrl
{
   typedef ActiveCtrl Parent;

public:
   DECLARE_PERSISTENT( HudBaseCtrl );

   bool     m_useHudManager;                // true selects manager object 0x28b
   Point2F  m_positionFraction;             // ctor 0.5f, 0.5f; placed and persisted in HudLayout
   bool     m_isInteractive;                // ctor 0; HUD cursor sets it; persisted
   Int32    m_canvasMeetsMinimumResolution;  // ctor 1; selects the corresponding resource extent
   bool     m_isDragging;                   // ctor 0
   Point2I  m_dragStartPoint;               // mouse point at the drag's first click
   Point2F  m_dragStartPositionFraction;     // position fraction captured at drag start
   Int32    m_layoutElementId;              // ctor 0; indexes HudManager::ElementTable; persisted

   HudBaseCtrl();

   // Original overrides, including the HUD fields in the inspector stream.
   Persistent::Base::Error write( StreamIO &sio, int, int );
   Persistent::Base::Error read( StreamIO &sio, int, int );
   void inspectRead( Inspect *inspector );
   void inspectWrite( Inspect *inspector );
   bool onAdd();
   void onRemove();
   void resize( const Point2I &newPosition, const Point2I &newExtent );
   Int32 getMouseCursorTag();
   void onMouseDown( const Event &event );
   void onMouseUp( const Event &event );
   void onMouseDragged( const Event &event );

   // NEW virtuals, four slots
   virtual bool containsPoint( Point2I pt );
   virtual void setPositionFraction( Point2F fraction );                  // (the Point2F by value on the stack, ret 8)
   virtual void setInteractive( bool on );
   virtual void setCanvasMeetsMinimumResolution( Int32 ok );
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudBitmapCtrl, 0x1fc B, a HudBaseCtrl that draws one of two tagged bitmaps.
// The resource tags select low/high resolution; the inline Resource array follows;
// the lag coordinator toggles the draw byte.
//-------------------------------------------------------------------------------------------------
class HudBitmapCtrl : public HudBaseCtrl
{
   typedef HudBaseCtrl Parent;

public:
   DECLARE_PERSISTENT( HudBitmapCtrl );

   enum BitmapResourceIndex
   {
      LowResolutionBitmap = SS_HUD_LOW_RESOLUTION,
      HighResolutionBitmap = SS_HUD_HIGH_RESOLUTION,
      BitmapResourceCount = SS_HUD_RESOLUTION_COUNT
   };

   Int32                 m_bitmapTags[ BitmapResourceCount ]; // low then high resolution
   Resource<GFXBitmap>   m_bitmapResources[ BitmapResourceCount ]; // RTTI member type Resource<GFXBitmap>[2]
   bool                  m_drawEnabled;               // lag coordinator sets (silence > 0.75)

   HudBitmapCtrl();

   Persistent::Base::Error write( StreamIO &sio, int, int );
   Persistent::Base::Error read( StreamIO &sio, int, int );
   void inspectRead( Inspect *inspector );
   void inspectWrite( Inspect *inspector );
   bool onAdd();
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   virtual void setCanvasMeetsMinimumResolution( Int32 ok );

   // HudManager's original add path sets each tag and reloads both resources after each write.
   void setBitmapResourceTag( Int32 tag, Int32 index );
   void setDrawEnabled( bool enabled ) { m_drawEnabled = enabled; }

private:
   void reloadBitmapResources();
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudSimpleText, 0x278 B.  Two label resource sets and a text buffer.
//-------------------------------------------------------------------------------------------------
class HudSimpleText : public HudBaseCtrl
{
   typedef HudBaseCtrl Parent;

public:
   DECLARE_PERSISTENT( HudSimpleText );

   enum { LowResolutionResourceSet = SS_HUD_LOW_RESOLUTION, HighResolutionResourceSet = SS_HUD_HIGH_RESOLUTION,
          ResourceSetCount = SS_HUD_RESOLUTION_COUNT };

   // SimGui::HudSimpleText::ResourceSet, 0x1c B: two font resources
   // follow the tags, vertical text offset and per-resolution extent.
   struct ResourceSet
   {
      Point2I           extent;
      Int32             fontTag;
      Int32             highlightFontTag;
      Int32             textVerticalOffset;
      Resource<GFXFont> font;
      Resource<GFXFont> highlightFont;
   };

   ResourceSet m_resourceSets[ ResourceSetCount ];
   Int32       m_textTag;
   char        m_text[ 84 ];                    // storage extent retained, full text capacity unresolved

   HudSimpleText();

   Persistent::Base::Error write( StreamIO &sio, int, int );
   Persistent::Base::Error read( StreamIO &sio, int, int );
   void inspectRead( Inspect *inspector );
   void inspectWrite( Inspect *inspector );
   bool onAdd();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   Int32 getMouseCursorTag() { return onSelectedCursorTag; }             // ActiveCtrl's selected-cursor tag
   virtual void setCanvasMeetsMinimumResolution( Int32 ok );
   virtual void onMouseEnter( const Event &event );                      // Responder via thunk 0x50f4bc

   void loadFontResources();
   void updateTextExtent();
   void setHudLabelString( const char *text );
   void setTagAndCacheText( Int32 tag );
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudCloseBox, 0x27c B: HudSimpleText plus one dword.
//-------------------------------------------------------------------------------------------------
class HudCloseBox : public HudSimpleText
{
   typedef HudSimpleText Parent;

public:
   DECLARE_PERSISTENT( HudCloseBox );

   Int32 m_targetControlTag;           // ctor 0, setTargetTag and onAction

   HudCloseBox();

   void setTargetTag( Int32 tag );
   void onAction();
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   // never first responder; not placed from a stored fraction
   bool becomeFirstResponder() { return false; }
   virtual void setPositionFraction( Point2F fraction ) { fraction; }
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudMeterCheckBox, 0x284 B: a text row for one HudManager element.
// The two local text offsets are console-localized; the selected element id indexes ElementTable.
//-------------------------------------------------------------------------------------------------
class HudMeterCheckBox : public HudSimpleText
{
   typedef HudSimpleText Parent;

public:
   DECLARE_PERSISTENT( HudMeterCheckBox );

   Int32 m_localizedTextOffset[ ResourceSetCount ]; // LR/HR option-value x offsets
   Int32 m_hudElementId;                            // HudManager::ElementTable index

   HudMeterCheckBox();

   void setHudElement( Int32 elementId );
   virtual void onAction();
   virtual void onRender( GFXSurface *surface, Point2I offset,
                          const Box2I &updateRect );
   bool becomeFirstResponder() { return false; }
   virtual void setPositionFraction( Point2F fraction ) { fraction; }
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudPalModCtrl, 0x27c B: HudSimpleText plus one dword.
//-------------------------------------------------------------------------------------------------
class HudPalModCtrl : public HudSimpleText
{
   typedef HudSimpleText Parent;

public:
   DECLARE_PERSISTENT( HudPalModCtrl );

   enum { PaletteCount = 8 };
   Int32 m_paletteIndex;               // ctor 0, HudLayout selection 0..7

   HudPalModCtrl();

   bool onAdd();
   void applyPalette( Int32 paletteIndex );
   void onAction();
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   bool becomeFirstResponder() { return false; }
   virtual void setPositionFraction( Point2F fraction ) { fraction; }
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudMtrCtrl, 0x298 B.  The base of the meter elements HudManager builds by
// name from ElementTable.
//-------------------------------------------------------------------------------------------------
class HudMtrCtrl : public HudBaseCtrl
{
   typedef HudBaseCtrl Parent;

public:
   DECLARE_PERSISTENT( HudMtrCtrl );

   enum { ResourceSetCount = 2 };

   // SimGui::HudMtrCtrl::ResourceSet, 0x28 B, destructible members at +4 (font) and
   // three of them are bitmaps; its constructor zeroes the four, its destructor.
   struct ResourceSet
   {
      Int32                fontTag;
      Resource<GFXFont>    font;
      Int32                firstBitmapTag;   // 0
      Resource<GFXBitmap>  firstBitmap;
      Int32                secondBitmapTag;  // 0
      Resource<GFXBitmap>  secondBitmap;
      Int32                thirdBitmapTag;   // 0
      Resource<GFXBitmap>  thirdBitmap;
      Point2I              extent;
   };

   void setWatchedVehicle( Vehicle *vehicle ) { m_watchedVehicle = vehicle; }

   // m_phaseIndex: the highlight animation's frames, two per stage (point, line and stretched bitmap, in one
   // order or the reverse); the last stage's second frame ends the animation.
   enum PhaseFrame
   {
      PhaseStage1A = 0, PhaseStage1B, PhaseStage2A, PhaseStage2B, PhaseStage3A, PhaseStage3B, PhaseEnd
   };

   bool                    m_isShown;          // ctor 0; its virtuals answer, set and clear it
   UInt8                   m_watchedVehicleState; // ctor 0; stored raw from the watched vehicle's state byte; meaning unresolved
   bool                    m_isDeletable;        // ctor 1; HudManager::removeDeletableHudElements tests it
   Vehicle       *m_watchedVehicle;    // ctor 0; HudManager::addHudElement copies it here
   Int32                   m_blinkMode;         // set by the blink virtual
   float                   m_blinkInterval;     // set by the blink virtual (0.25f for mode 3)
   Int32                   m_blinkTicks;        // set by the blink virtual (2 for mode 3)
   float                   m_blinkTime;         // ctor 0
   Int32                   m_blinkCount;        // ctor 100
   Int32                   m_phaseMode;          // ctor 0
   Int32                   m_phaseIndex;         // incremented by phaseTick
   float                   m_phaseStartTime;     // reset when a phase begins/advances
   Int32                   m_phaseTickCount;     // reset on advance, incremented each phase tick
   Int32                   m_firstPhaseInterval; // integer converted to float for elapsed-time comparison
   Int32                   m_firstPhaseTicks;    // ctor 1; first phase's tick threshold
   Int32                   m_secondPhaseInterval;// integer converted to float for elapsed-time comparison
   Int32                   m_secondPhaseTicks;   // ctor 1; second phase's tick threshold
   Hud::HudLayoutSettings  m_layoutSettings; // opaque words copied by layout load/save
   Vector<OptionType>      m_options;
   ResourceSet             m_resourceSets[ ResourceSetCount ];

   HudMtrCtrl();

   // Overrides.  HudBaseCtrl's original inspectRead/inspectWrite bodies remain a separate dependency;
   // these methods add the meter's resource-set fields after the base inspector state.
   Persistent::Base::Error write( StreamIO &sio, int, int );
   Persistent::Base::Error read( StreamIO &sio, int, int );
   void inspectRead( Inspect *inspector );
   void inspectWrite( Inspect *inspector );
   bool onAdd();
   void onRemove();
   virtual void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   virtual void setInteractive( bool on );
   virtual void setCanvasMeetsMinimumResolution( Int32 ok );
   void setHighlightStateAndAnimate( UInt8 lit );

   // NEW virtuals, slots
   virtual void  showHud();
   virtual void  hideHud();
   virtual bool  isHudShown() { return m_isShown; }
   virtual void  loadLayoutSettings();
   virtual void  saveLayoutSettings();
   virtual void  setHudDisplayMode( Int32 mode );
   virtual Vector<OptionType> *options();
   virtual Int32 getHudDisplayMode();
   virtual void  setBlinkConfiguration( Int32 mode, Int32 ticks, float interval );
   virtual bool  blinkTick();
   virtual void  refreshHud();
   virtual bool  phaseTick();
   virtual void  setFontResource( Int32 index, Int32 tag );
   virtual void  releaseFontResource( Int32 index );
   virtual void  loadBitmapResources( Int32 index );
   virtual void  releaseBitmapResources( Int32 index );
   void          playSound( DWORD id );                                  // non-virtual, called by nothing
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudMtrSelectPopUp, 0x2c0 B: the element-preferences popup.
//-------------------------------------------------------------------------------------------------
class HudMtrSelectPopUp : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;

public:
   DECLARE_PERSISTENT( HudMtrSelectPopUp );

   Int32          m_sidePadding[ ResourceSetCount ]; // LR 2, HR 4; widens each row by twice this amount
   Int32          m_closeBoxInset[ ResourceSetCount ]; // LR 1, HR 2; close-box inset and row spacing
   Point2I        m_preferenceRowExtent[ ResourceSetCount ]; // localized width, then row height
   HudCloseBox   *m_closeBox;                       // popup close control
   HudPalModCtrl *m_paletteControl;                 // popup's palette control

   HudMtrSelectPopUp();

   // Original popup lifecycle, rendering and preference-row entry points.
   bool onAdd();
   virtual bool containsPoint( Point2I pt );
   virtual void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   virtual void setCanvasMeetsMinimumResolution( Int32 ok );
   virtual void hideHud();
   void openHudElementPrefs( Vector<Hud::MeterType> elementIds );
   // shown and hidden by the manager, not by the HUD cursor
   virtual void setInteractive( bool on ) { on; }
   virtual void showHud() {}
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudMtrShields, 0x408 B.
//-------------------------------------------------------------------------------------------------
class HudShieldsCornerTriple;
class HudMtrShields : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;

public:
   DECLARE_PERSISTENT( HudMtrShields );

   const char *m_shieldsCaption;       // ctor 0; onAdd resolves tag 0x1fbf8
   UInt8    m_paletteMap[ 256 ];     // bitmap lookup indexed by source pixels
   bool     m_geometryDirty;              // ctor 1
   Point2I  m_indicatorCenter;            // ctor (0, 0)
   Point2I  m_indicatorEndpoint;          // ctor (0, 0)
   Point2I  m_leftLabelAnchor;            // ctor (0, 0)
   Point2I  m_rightLabelAnchor;           // ctor (0, 0)
   char     m_leftIndicatorText[ 30 ];  // ctor first byte 0; formatted
   char     m_rightIndicatorText[ 30 ]; // ctor first byte 0; formatted
   float    m_lastShieldWeight;           // ctor 10.0f
   float    m_lastShieldAngle;            // ctor 10.0f
   float    m_lastShieldFraction;         // ctor 10.0f

   HudMtrShields();

   void inspectRead( Inspect *inspector );
   void inspectWrite( Inspect *inspector );
   bool onAdd();
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   virtual void setCanvasMeetsMinimumResolution( Int32 ok );
   virtual void setHudDisplayMode( Int32 mode );
   virtual Int32 getHudDisplayMode();
   Point2I computeCenteredAnchor( Int32 resolution, Point2F point );
   void rotateGaugeCorners( HudShieldsCornerTriple *out, const Point2F *first,
                            const Point2F *second, const Point2F *third, float angle, Int32 resolution );
   void buildGaugeGeometry();
   void drawIconByDisplayMode( GFXSurface *surface, Point2I position );
   void drawCenteredIconWithMargin( GFXSurface *surface, Point2I position );
   void drawTwoSegmentIndicator( GFXSurface *surface, Point2I position );
   void renderPercentGauge( GFXSurface *surface, Point2I position, float fraction );
   void updateOverlayBitmap( GFXSurface *surface );
   void drawSweepingScanLine( GFXSurface *surface, Point2I position );
   void selectCompassSprite( float weight, float angle );
   void updateIndicatorLabels( float weight, float angle );
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudMtrIntDamage, 0x2d8 B.
//-------------------------------------------------------------------------------------------------
class HudMtrIntDamage : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;

public:
   DECLARE_PERSISTENT( HudMtrIntDamage );

   struct Slot
   {
      Int32    tag;                     // 0x24a48 / 0x24a49
      Point2I  pos;                     // (0xa0, 0) / (0xd2, 0)
      Int32    f0C;                     // 0
      Int32    f10;                     // untouched by the constructor
   };

   Slot                m_resolutionSlots[ 2 ];
   Control            *m_textContainer; // ctor 0; the 0x1ac B Control onAdd creates; its children are the pooled TextWrap controls
   Vector<int>         m_bindingCodes;  // (RTTI 'Vector<int>', 0x10 B) the vehicle's damage codes above 0x3f that are shown
   bool                m_readoutDirty;      // set by the readout virtual

   HudMtrIntDamage();

   // Overrides.
   bool onAdd();
   void onRemove();
   void onPreRender();
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   void setCanvasMeetsMinimumResolution( Int32 ok );
   void layoutTextChildren();
   TextWrap *acquirePooledTextWrap( SimObjectList::iterator &cursor, Int32 y );
   void updatePercentReadout( Damage *damage );
   Control *findHitControl( const Point2I &pt ) { pt; return this; }   // never the hit control
   virtual void loadLayoutSettings();
   virtual void saveLayoutSettings();
   virtual void setHudDisplayMode( Int32 mode );
   virtual Int32 getHudDisplayMode();
   virtual void refreshHud();
};

//-------------------------------------------------------------------------------------------------
// SimGui::HudMtrTimer, 0x2ec B.
//-------------------------------------------------------------------------------------------------
class HudMtrTimer : public HudMtrCtrl
{
   typedef HudMtrCtrl Parent;

public:
   DECLARE_PERSISTENT( HudMtrTimer );

   struct Slot
   {
      Int32    tag;                     // 0x24a48 / 0x24a49
      Point2I  pos;                     // (0xa0, 0) / (0xd2, 0)
      Int32    f0C;                     // 0
      Int32    f10;                     // untouched by the constructor
   };

   // m_timerState.  The constructor and initTimerDisplay set TimerStateIdle; onPreRender re-applies the HUD
   // visibility while idle and updateTimerDisplay does nothing in it.
   enum
   {
      TimerStateCountDown = 0,    // value falls by the elapsed time; at under 1.0 it becomes 0 and blinking starts
      TimerStateCountUp   = 1,    // value rises by the elapsed time up to m_timerLimit, then blinking starts
      TimerStateBlinking  = 2,    // while not interactive: blink the control for 3.0 time units, then reset and hide
      TimerStateIdle      = 3
   };

   Slot                m_resolutionSlots[ 2 ];
   Control            *m_textContainer; // ctor 0; the 0x1ac B Control onAdd creates; its children are the TextWrap
                                        //         controls that show the time (child 1: the digits)
   Resource<GFXFont>   m_timerFont;       // (dMemList: Resource<GFXFont>)
   Int32               m_contentWidth;      // ctor 0; setTimerText: the wider of the text and "00:00" plus 4, the width of the text children
   char               *m_labelText;     // ctor 0; setTimerText's heap copy of the label; the destructor releases it with operator delete[]
   char                m_label[ 8 ];    // untouched by the constructor; onAdd formats "%s%d" into it and initTimerDisplay passes it to setTimerText
   Int32               m_timerState;    // ctor TimerStateIdle
   float               m_timerLimit;    // untouched by the constructor; the count-up ceiling, and under 60.0 the
                                        //         display is seconds only
   float               m_timerValue;    // ctor -1.0f; the displayed time
   float               m_lastTime;      // untouched by the constructor; the manager time at the last update
   bool                m_refreshText;   // ctor 0; forces the next update to rewrite the text

   HudMtrTimer();
   ~HudMtrTimer();

   // The three timer controls are the manager objects 0x283 + (element id - Hud::MeterTimerA); onAdd assigns the id.
   enum { FirstTimerObjectId = 0x283 };

   // Overrides.
   bool onAdd();
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   void setCanvasMeetsMinimumResolution( Int32 ok );                     // the vtable dump's "setText" is a mislabel: it calls HudBaseCtrl's
   void onRemove();
   void onPreRender();
   void updateTimerDisplay();
   Control *getChildControlAtIndex( Int32 index );
   Int32 createWrappedTextChild( Int32 y );
   void initTimerDisplay();
   void setTimerText( const char *text );
   Control *nextChild( SimObjectList::iterator &child );                 // non-virtual: *child++
   void layoutTextChildren();
   void resumeRunningTimer();
   Control *findHitControl( const Point2I &pt ) { pt; return this; }   // out of line among the unit's instances
   virtual void setHudDisplayMode( Int32 mode );
   virtual Int32 getHudDisplayMode();
};

}  // namespace SimGui


#endif // _SSHUDCONTROLS_H_
