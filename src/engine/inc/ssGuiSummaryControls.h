//
// ssGuiSummaryControls.h -- the four summary controls the single-player shell screens (SPMain.gui) lay out: a player, a vehicle, a squad and
// a squad mission history.  Each is a Control whose only original override is onWake (slot 44) beside getClass and the destructor; onWake
// finds the child controls the .gui file placed under the group's tag range and fills them from the campaign roster (gCampaignRoster).
// GuiPilotSummaryCtrl ('Gpsc'), their sibling, is declared in ssShellControls.h.
//
//   class                   tag   RTTI       sizeof  vtable      dtor        onWake
//
// GuiTickerControl ('Gtik'), declared below, is the SPMain.gui news ticker: an ActiveCtrl that scrolls the scan-X entries dated between the
// campaign's previous and current date (gSsScanXEntries), each a state icon, the date and the wrapped short text.
//
#ifndef _SSGUISUMMARYCONTROLS_H_
#define _SSGUISUMMARYCONTROLS_H_

#include <ssShellControls.h>
#include <ssTags.h>


namespace SimGui
{

class BitmapCtrl;
class GuiButton;
class TextWrap;

// tag Gpls, sizeof 0x1ac (Control's: no fields of its own).  Its constructor is out of line and empty.
class GuiPlayerSummaryCtrl : public Control
{
   typedef Control Parent;
  public:
   DECLARE_PERSISTENT( GuiPlayerSummaryCtrl );
   GuiPlayerSummaryCtrl();
   ~GuiPlayerSummaryCtrl();
   void onWake();
};

// tag Gvsc, sizeof 0x1bc over Control's 0x1ac, constructor.
class GuiVehicleSummaryCtrl : public Control
{
   typedef Control Parent;
  public:
   GuiVehicleView *vehicleView;   // IDVSC_CTRL_VEH_ICON
   SimpleText     *speedText;     // IDVSC_CTRL_TEXT_SPEED
   SimpleText     *massText;      // IDVSC_CTRL_TEXT_MASS
   TextWrap       *nameText;      // IDVSC_CTRL_TEXT_NAME

   DECLARE_PERSISTENT( GuiVehicleSummaryCtrl );
   GuiVehicleSummaryCtrl();
   ~GuiVehicleSummaryCtrl();
   void onWake();
   void updateVehicleInfoText( Int32 squadSlot );
};

// tag Gsqs, sizeof 0x1b4 over Control's 0x1ac, constructor.
class GuiSquadSummaryCtrl : public Control
{
   typedef Control Parent;
  public:
   GuiButton  *squadLogo;   // IDSQS_BTN_SQUAD_LOGO
   SimpleText *squadName;   // IDSQS_TXT_SQUAD_NAME

   DECLARE_PERSISTENT( GuiSquadSummaryCtrl );
   GuiSquadSummaryCtrl();
   ~GuiSquadSummaryCtrl();
   void onWake();
};

// tag Gsmh, sizeof 0x1ac (Control's), constructor.
class GuiSquadMissionHistoryCtrl : public Control
{
   typedef Control Parent;
  public:
   DECLARE_PERSISTENT( GuiSquadMissionHistoryCtrl );
   GuiSquadMissionHistoryCtrl();
   ~GuiSquadMissionHistoryCtrl();
   void onWake();
};

// The scan-X entry types (the entry's type tag) that select one of the ticker's sixteen state icons; the icon slot is the enumerator's number.
enum GuiTickerEntryTypes
{
   SCANX_TYPE_ICON_1  = IDSTR_SCANX_NEWSNET,
   SCANX_TYPE_ICON_2  = IDSTR_SCANX_MARS,
   SCANX_TYPE_ICON_3  = IDSTR_SCANX_CYBRID,
   SCANX_TYPE_ICON_4  = IDSTR_SCANX_ALLI,
   SCANX_TYPE_ICON_5  = IDSTR_SCANX_INQU,
   SCANX_TYPE_ICON_6  = IDSTR_SCANX_MACH,
   SCANX_TYPE_ICON_7  = IDSTR_SCANX_MELAN,
   SCANX_TYPE_ICON_8  = IDSTR_SCANX_NAVY,
   SCANX_TYPE_ICON_9  = IDSTR_SCANX_ORBIT,
   SCANX_TYPE_ICON_10 = IDSTR_SCANX_VENUS,
   SCANX_TYPE_ICON_11 = IDSTR_SCANX_POLICE,
   SCANX_TYPE_ICON_12 = IDSTR_SCANX_PROVOCATEURS,
   SCANX_TYPE_ICON_13 = IDSTR_SCANX_DYSTOPIAN,
   SCANX_TYPE_ICON_14 = IDSTR_SCANX_CARDINAL,
   SCANX_TYPE_ICON_15 = IDSTR_SCANX_CAANON,
   SCANX_TYPE_ICON_16 = IDSTR_SCANX_HARABEC
};

#define GUI_TICKER_STATE_COUNT        16          // state icons, slots 1..16 (slot 0 is "no icon")
#define GUI_TICKER_STEP_MS            70          // one pixel of scroll per step
#define GUI_TICKER_DATE_RISE          -5          // the date text sits this much above the icon's row
#define GUI_TICKER_FRAME_COLOR        0xec        // the palette index of the focus frame

// tag Gtik, sizeof 0x220 over ActiveCtrl's 0x1bc, constructor, destructor.
// Overrides: read, write, onAdd, onRemove, onWake, onPreRender, onRender.
// The scroll offset runs from 0 down; when the first entry has scrolled out (its height) it moves to the back, so the list loops.
class GuiTickerControl : public ActiveCtrl
{
   typedef ActiveCtrl Parent;
  public:
   struct TickerEntry   // 0x30 bytes: one scan-X entry as the ticker shows it
   {
      Int32         date;          // the entry's date
      Int32         state;         // state icon slot, 0 for none
      const char   *text;          // the entry's short text
      Vector<Int32> lineStarts;    // wrapText: where each wrapped line starts in text
      Vector<Int32> lineLengths;   // wrapText: each wrapped line's length
      Int32         height;        // pixels the entry takes
   };

   Int32                 m_lastTick;                                  // GetTickCount at the last scroll step
   Int32                 m_scroll;                                    // y offset of the first entry, 0 and below
   Resource<GFXFont>     m_font;                                      // IDFNT_LUCIDA_10_2
   Resource<GFXBitmap>   m_stateBitmaps[ GUI_TICKER_STATE_COUNT + 1 ];   // slot 0 is never loaded
   Resource<GFXBitmap>   m_corner;                                    // IDBMP_TW_CRNR
   Vector<TickerEntry *> m_entries;                                   // built by onWake

   DECLARE_PERSISTENT( GuiTickerControl );
   GuiTickerControl();
   ~GuiTickerControl();
   bool onAdd();
   void onRemove();
   void onWake();
   void onPreRender();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   void drawVisibleTextRows( GFXSurface *sfc, Point2I offset );
   void drawFocusedControlContent( GFXSurface *sfc, Point2I offset );
   void loadStateBitmapSet();
};


}  // namespace SimGui

#endif
