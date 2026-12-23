#include <simTerrain.h>      // the terrain resource types: their ".dtb" and ".dtf" lead the string pool
#include <simResource.h>
#include "editor.strings.h"
#include "ssTags.h"
#include "console.h"
#include "tagDictionary.h"
#include <g_barray.h>
#include <g_font.h>
#include "r_clip.h"
#include "simGuiCanvas.h"
#include "simWorld.h"
#include "simGame.h"
#include "g_pal.h"
#include "simGuiCtrl.h"
#include "simGuiTestCtrl.h"
#include "simGuiBitmapCtrl.h"
#include "simGuiPaletteCtrl.h"
#include "simGuiActiveCtrl.h"
#include "simGuiTSCtrl.h"
#include "simGuiSimpleText.h"
#include "simGuiTestRadial.h"
#include "simGuiTestCheck.h"
#include "simGuiTextEdit.h"
#include "simGuiTimerCtrl.h"
#include "simGuiBitmapBox.h"
#include "simGuiTextList.h"
#include "simGuiSlider.h"
#include "simGuiComboBox.h"
#include "simGuiScrollCtrl.h"
#include "simGuiMatrixCtrl.h"
#include "simGuiTextWrap.h"
#include "simGuiTextFormat.h"
#include "guiTabCtrl.h"
#include <m_qsort.h>
#include "simGuiArrayCtrl.h"
#include "simguiprogressctrl.h"
#include "SimGuiAnimateBMA.h"
#include "SimGuiHelpCtrl.h"
#include "SimGuiEditCtrl.h"
#include "simGuiTestButton.h"
#include "guiButton.h"       // original GuiButton boundary
#include "guiBitmapCtrl.h"   // GuiBitmapCtrl (Gbmc), defined below
#include "ssHudManager.h"         // SimGui::HudManager (was the tag stand-in ESHmControl), CL 2026-10-07
#include "ssHudControls.h"        // the HUD control classes (HudBaseCtrl .. HudMtrTimer), their tags below
#include "ssMapViewDelegate.h"
#include "guiIRCServerFancyList.h"     // GuiIRCServerFancyList, the Options entry points
#include "guiYNButton.h"
#include "simTagDictionary.h"
#include "soundFX.h"           // PK0123: Sfx::Manager::Play, the GuiTextEdit rollover sound
#include "ssShellControls.h"   // PK0012: GuiPriorityDlgCtrl, the GuiTitleWin layout cast
#include <ssVehicleClass.h>    // depot text/stat view typed vehicle state
#include <ssVehicleDefClasses.h>
#include <ssHercQuery.h>              // SSTargetQueryReply: the depot's skin and loadout pages query the vehicle
#include <ssShapeInstance.h>   // ESShapeInstance::loadSkinMaterials
#include <ssShapeHolder.h>            // ESShapeInstance::shapeHasTextureOverride, ESShapeInstance::shapeCopyWildcardTextureName
#include <weaponArray.h>     // the depot's weapon mounts
#include <ssVehicleQuotaRecord.h>     // g_ssDepotAvailabilityRecord
#include <ctype.h>
#include <stdio.h>
#include <m_base.h>
#include "waitRoomDelegate.h"   // WaitRoomDelegate::focusControlByTag and toggleStaticsGhosted: they cast to the stand-ins in this file
#include "ircClient.h"         // GuiIRCAwayControl reads the IRC client's own person
#include "volstrm.h"           // FindMatch, GuiBmpList::loadBitmaps
#include "tString.h"           // String, GuiIRCTextEdit's history
#include "guiTextEdit.h"       // GuiTextEdit, moved out of this file
#include "ssGuiIRCDialogs.h"      // GuiIRCChannelFancyList, GuiActiveTextEdit, GuiIRCJoinControl
#include "fearGuiIRCHelpControl.h"   // GuiIRCHelpCtrl (tag Sihc below)
#include "ssInputBindList.h"   // SimGui::GuiActionList
#include "guiProfilePack.h"   // SimGui::GuiProfilePack, the 'Gppk' picker (was the ESProfilePack stand-in)
#include <stdlib.h>
#include <string.h>
#include "guiTextWrap.h"   // SimGui::GuiTextWrap, whose IMPLEMENT_PERSISTENT_TAG is below
#include "guiTitleWin.h"   // SimGui::GuiTitleWin (GuiTitleWin, 'EStw'), moved out of this file
// (decl moved to ssShellControls.cpp with its caller)
// (decl moved to ssShellControls.cpp with its caller)
// (decl moved to ssShellControls.cpp with its caller)


// SimGui::Control: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::ArrayCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TestControl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::BitmapCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::PaletteCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::ActiveCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::SimpleText: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TestButton: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TestRadial: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TestCheck: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TSControl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TextEdit: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TimerCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::BitmapBox: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TextList: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TextWrap: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::TextFormat: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::Slider: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::Canvas: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::ComboBox: its persistent tag is in simGuiTagsEngine.cpp.

// SimGui::ScrollCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::ScrollContentCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::MatrixCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::ProgressCtrl: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::AnimateBMA: its persistent tag is in simGuiTagsEngine.cpp.
// SimGui::HelpCtrl: its persistent tag is in simGuiTagsEngine.cpp.

// SimGui::EditControl: its persistent tag is in simGuiTagsEngine.cpp.

// Starsiege's console.cs builds its canvas as SimGui::GuiCanvas:
//
//    newObject( simCanvas, SimGui::GuiCanvas, "Starsiege", 640, 480, true, 1 );
//
// That name does not exist in this engine tree -- only SimGui::Canvas does -- so the startup log
// read
//
//    newObject: persistent create failed (SimGui::GuiCanvas)
//    Could not find simCanvas: simCanvas
//    GuiLoadContentCtrl: simCanvas is not a valid SimGui::Canvas
//
// and with no canvas nothing could render, which is the direct cause of the blank screen.
// Starsiege's own subclass is SimGui::GuiCanvas (inc/ssGuiCanvas.h, defined in ssGuiCanvas.cpp); the persistent
// name comes from RTTI (TaggedClass does convertClassName(typeid(t).name(), name)), so registering it here
// gives exactly the name the original script asks for.
#include "guiCanvas.h"
#include "ssRecordingController.h"
#include "ssGuiEnterTextEdit.h"
#include "ssGuiIRCAwayControl.h"
#include "ssGuiIRCConnectControl.h"
#include "ssGuiButton.h"
#include "fearGuiSlider.h"
#include "ssGuiBmpList.h"
#include "ssGuiActiveList.h"
#include "ssGuiShutDownNotify.h"

//----------------------------------------------------------------------------
// Starsiege's own control classes.  "ES" is Starsiege's own prefix (Earthsiege), as already seen with ESCSDelegate.
// ESbt is SimGui::GuiButton, derived from SimpleText; its factory allocates it and calls the constructor,
// which installs the vtable.
// Its TaggedClass::initFields declares no persistent fields.  GuiButton::read nevertheless reads
// five own dwords, handles display modes 6 and 7, then calls SimpleText::read.
//
// EStw is GuiTitleWin.  ESpc is GuiPaletteCtrl, as the registration below settles.
//----------------------------------------------------------------------------

namespace SimGui
{
   // ESbt = SimGui::GuiButton.  Its read() consumes FIVE dwords and then chains to SimGui::SimpleText::read.
   // Stream position is what matters for the rest of the .gui to parse: a control that consumes
   // fewer bytes than the real class leaves the remainder unread and desyncs the parent's child
   // loop.  The five values are kept rather than
   // discarded, and the 6/7 special-casing is reproduced, so nothing is silently lost -- but what
   // these members MEAN is not established, so they are named by position only.
   //-------------------------------------------------------------------------
   // ESte -- a TextEdit plus 32 bytes of its own members.
   // It is TextEdit plus exactly 32 bytes.  The tag convention agrees:
   // SimGui::TextEdit registers as FOURCC('S','G','t','e') and this is ('E','S','t','e'), the same
   // suffix with the Starsiege prefix, exactly as ESbt/EStw/ESpc sit beside their SimGui siblings.
   // It overrides getClass, the destructor, onAdd and onRender, but not read, so it deserialises exactly as
   // TextEdit does and no read() is defined here.
   // The members are named by position, not by purpose, for the same reason GuiButton's are: the
   // constructor's four palette indices are in the same family as GuiButton's, but which one is the outline
   // and which the fill is not established.
   //
   // NOT reproduced, and listed so the gap is visible:
   //   * onAdd also writes two INHERITED fields.  Those live
   //     inside TextEdit/SimpleText and there is no setter for them here, so they are left alone.
   //   * onRender's exact rect geometry.  The method draws an outline rect, a filled rect and TWO
   //     bitmaps, and mutates the rect between calls the
   //     way drawBitmapFrame does -- but those per-call insets were not read out, so this draws the
   //     structure with the recovered colours and a single-pixel inset rather than inventing them.
   //-------------------------------------------------------------------------
   //-------------------------------------------------------------------------
   // SHsc and EScx, the two controls still missing from Profile.gui.  Both follow the ESte chain:
   // prove the base by allocation size, diff the vtable for the override set, and confirm `read` is
   // not among them before writing anything.
   //
   //   SHsc  size equals SimGui::ScrollCtrl's, so it adds NO fields.  It overrides four virtuals.
   //   EScx  size 0x308 vs SimGui::ComboBox's 0x2e8, so it adds 32 bytes.  It overrides six virtuals, two
   //   of which read a field
   //         inside that 32-byte extension; neither touches a stream.
   //
   // The overrides are getClass, the destructor, onAdd and onRender.
   //
   // So `read` is overridden by none of the three, and registering them cannot desync a .gui.  That
   //
   // These are PLAIN subclasses -- the precedent is ESPalette a few lines below, which is exactly
   // this.  The Starsiege-specific onRender and the two EScx handlers are NOT reproduced, so the
   // controls construct, deserialise and behave as their SimGui bases rather than in Starsiege's
   // styling.  That is a deliberate stopping point, not an oversight.
   //-------------------------------------------------------------------------
   //-------------------------------------------------------------------------
   // Gppk -- GuiProfilePack, derived from ArrayCtrl (TextList and MEObjectList share the same base).
   //
   // Base proven by size as before: ArrayCtrl is 0x1e4 and Gppk's own fields begin right after it,
   // with the object 0x200 total -- so 28 bytes of its own, including a vector constructed
   // at capacity 5.
   //
   // **this one overrides read, and that changes the implementation.**  ESte, SHsc and EScx did
   // not, so plain subclasses of their bases were safe.  Gppk overrides read
   // and delegates to ArrayCtrl's read -- the override-delegates-to-base shape.  It
   // consumes SEVEN values from the stream before delegating and none after.
   //
   // A plain subclass here would consume seven fewer values than the original class and leave the
   // remainder unread, desyncing the parent's child loop.  That is not hypothetical: the GuiButton
   // note in this file records exactly that failure, where only 2 of 25 controls appeared.  So the
   // seven reads are reproduced, and kept rather than discarded, named by index because what they
   // MEAN is not established.
   //-------------------------------------------------------------------------
   //-------------------------------------------------------------------------
   // GTtl -- SimGui::GuiTabList, the control missing from Options.gui.
   //
   // GTtl's factory writes the vtable itself, so the constructor it calls is the BASE constructor
   // and GTtl has none of its own.  (Taking the first call as the class's constructor goes one level too deep and
   // would report a read override that is not there.)
   //
   // GTtl overrides getClass, the destructor, onRender and one more virtual,
   // but not read:
   // GTtl inherits its base's read and a plain subclass consumes exactly
   // the right number of stream values.
   //
   // Size confirms the base: GTtl is 0x2e0 and SimpleText is 0x2e0, so it adds no fields at all.
   //
   // onRender and the other override are NOT reproduced, so this behaves as SimpleText rather than
   // in Starsiege's tab styling -- the same deliberate stopping point as GuiScrollCtrl and ESCombo.
   //-------------------------------------------------------------------------
   //-------------------------------------------------------------------------
   // ESyn and SHsl -- the two controls the Options settings page is still missing: the Y/N toggles
   // (9 uses, the cd audio on: row and friends) and the sliders (8 uses, the volume rows).
   //
   // BOTH override read, unlike GTtl, so both reproduce their stream reads.  Settled by the hand
   // chain in each case:
   //
   //   ESyn  derived from SimpleText; overrides read (TWO stream reads, then SimpleText's read), among
   //   others; size 0x2f4 over SimpleText's 0x2e0.
   //
   //   SHsl  derived from ActiveCtrl; overrides read (TWELVE stream reads, then ActiveCtrl's read); its own
   //   fields start right after ActiveCtrl's size.
   //
   // The read counts are taken from the function bounded at its own return: counting past it gives a wrong number.
   //-------------------------------------------------------------------------
   // GTcl -- SimGui::GuiTabCtrl, 3 uses on Options.gui.  Same base as ESyn and GTtl, SimpleText.
   //
   // It overrides read with TWELVE stream reads,
   // counted bounded at the function's own return, so they are reproduced here.
   // Gftw -- SimGui::GuiTextWrap, 2 uses on Options.gui.
   //
   // Its base is TextWrap: `class DLLAPI TextWrap : public ActiveCtrl` in simGuiTextWrap.h.
   //
   // So the chain is Gftw -> TextWrap -> ActiveCtrl, and the reads split the same way: Gftw's slot 1
   // performs TEN, then delegates to TextWrap's, which performs six and delegates to ActiveCtrl's
   // two. Deriving from TextWrap means only the ten belong here; the rest come with the base.
   // SimGui::GuiTextWrap ('Gftw') is declared in ssGuiTextWrap.h and defined in ssGuiTextWrap.cpp, which also registers its tag.

   // GuiTabCtrl (SimGui::GuiTabCtrl) is declared in ssGuiTabCtrl.h.
   //
   // The declaration moved to the header with its line count kept here as comment lines, because the `#line 681` pin below counts from the file
   // top and the AssertFatal line numbers of the classes between this point and the pin must not move.

   // ESyn -- SimGui::GuiYNButton (ssGuiYNButton.h, ssGuiYNButton.cpp).  The stand-in this replaces read two dwords and drew nothing; its line count is kept
   // here as comment lines because the `#line` pins below count from the top of the file.

   // SHsl -- SimGui::GuiSlider is declared in ssGuiSlider.h and defined, with its tag, at the end of this file.
   // The stand-in this replaces read the same twelve values (nine discarded, then min, default and max) into an array and drew nothing; its line count is
   // kept here as comment lines because the `#line` pins below count from the top of the file.

   //-------------------------------------------------------------------------
   // EShm -- the control play.gui hangs its 3D view on, derived from TSControl, the 3D viewport class.
   // It does not override read, so it inherits it and a plain subclass consumes exactly the right stream values.
   //
   // ESHmControl is now SimGui::HudManager (SimGui/inc/ssHudManager.h; the overrides and the members in
   // SimGui/code/ssHudManager.cpp).  Its registration under 'EShm' stays below in this TU,
   // which is where the class's getClass sits in the registration block.  The 40 bytes of own members are in
   // SimGui/inc/ssHudManagerLayout.h.

   // GuiTabList's findHitControl, onRender and
   // the per-child draw they share are transcribed below the class.  GTtl adds no
   // fields (sizeof 0x2e0 == SimpleText's).
}  // namespace SimGui
#include "ssGuiTabList.h"
namespace SimGui
{

   //-------------------------------------------------------------------------
   // SimGui::GuiFancyList -- sizeof 0x360, base SimpleText, with the list's row text initialised by
   // initListRowText.  The
   // original GuiIRCServerFancyList derives it, and it (inc/ssGuiOptionControls.h) now does too.  Its
   // drawEntry override
   // is still not written, so the IRC list draws through the base drawEntry.
   //
   // The members are fixed by the constructor, onAdd (columns of 0x68 bytes, two bitmaps loaded from tags)
   // and the bodies below
   // (the drag limits, drag offset, drag marker and scroll).  Two members are not touched by any routine read so far.
   // The three rect helpers, the
   // mouse and key handlers, the column-preference and column-move members, and the five virtuals the
   // class appends after SimpleText's slots (before drawHeaderCell and
   // drawEntry).  m_dragFixed is the "dragging a fixed column" byte onMouseDown sets, m_dropColumn the drop
   // column of a column move (updateDropMarker, onMouseUp).
   //
   // The virtuals past SimpleText's slots:
   //    sortEntries (empty here; GuiIRCServerFancyList overrides it)
   //    setSelected, setSortColumn
   //    onCellClicked (empty)
   //    onKeyRepeat
   //    drawHeaderCell, drawEntry
   // and the Responder overrides it carries in ActiveCtrl's primary slots: onMouseDown,
   // onMouseUp, onMouseDragged, onKeyDown.
   //-------------------------------------------------------------------------
   class GuiFancyList;
}  // namespace SimGui
#include "ssGuiScrollWrappers.h"
namespace SimGui
{


   // SimGui::GuiActionList (sizeof 0x378 over GuiFancyList; the list GuiActionScrollList::onWake makes) is
   // declared in
   // game/inc/ssInputBindList.h and defined in game/code/ssInputBindList.cpp; only its tag registration is here.

   // SimGui::GuiIRCChannelFancyList (sizeof 0x390 over GuiFancyList; the list
   // GuiIRCChannelScrollList::onWake makes) is
   // declared in inc/ssGuiIRCDialogs.h with the rest of the IRC dialogs' classes; the constructor is defined below.


   // GuiFancyListColumn and GuiFancyList live in inc/ssShellControls.h now (SimGui::GuiServerInfoList derives the list).
   // ESProfilePack, the 'Gppk' stand-in (seven plain fields), is gone: 'Gppk' is SimGui::GuiProfilePack
   // (0x200, base ArrayCtrl),
   // declared in inc/ssGuiProfilePack.h and defined in SimGui/code/ssGuiProfilePack.cpp.  Its tag is registered at the end of this file as before.

   // GuiScrollCtrl is declared in simGuiScrollCtrl.h so original GuiScrollCtrl owners
   // can use its typed API outside this translation unit.

   // ESCombo, the 'EScx' stand-in (a Tribes ComboBox plus 32 bytes), is gone: 'EScx' is SimGui::GuiComboBox
   // (0x308, base SimpleText)
   // and 'HUcx' SimGui::HudComboBox, both declared in inc/ssShellControls.h and defined at the END of this file.
   // The shell-tag initialiser registers them with the tags 0x78635345 / 0x78635548.

   // GuiTextEdit moved to inc/ssGuiTextEdit.h, included at the top of this file; its members stay
   // defined below.  Lines are kept so that nothing after this point moves.

   void __fastcall setGuiButtonSizeDisplayName(Control *control, const char *source);


   // GuiTitleWin ('EStw') moved to inc/ssGuiTitleWin.h, included near the top of this file; its members
   // stay defined below.
   // Lines are kept so that nothing after this point moves.

}  // namespace SimGui
#include "ssGuiHiddenButton.h"
namespace SimGui
{
   // ESpc = SimGui::GuiPaletteCtrl (sizeof 0x1b4, PaletteCtrl's: no fields of its own); it overrides only
   // getClass, the destructor and one more virtual.
   // SimGui::GuiPaletteCtrl is declared
   // in simGuiPaletteCtrl.h beside its base PaletteCtrl, so campaign code that reaches applyPalette sees one declaration.
   // This file defines onWake and the three static helpers (definitions after ESSmacker).





//------------------------------------------------------------------------------------------------
// SimGui::GuiButton ('ESbt').  GuiButton::onRender
// switches on the display mode through a 9-entry table: 0-2 drawMultiBitmapPanel, 3 and
// anything above 8 drawMountSizeButton, 4/8 drawCheckBoxBitmap, 5
// drawFocusableBitmap, 6 drawBitmapFrame, 7 drawWrappedText.
// onAdd calls applyControlStateAppearance.  The
// onRender dispatches to the drawing methods below.  Its mode-specific helpers
// draw their own content; it does not render children separately.
// The constructor and the six small setters below are written here because the onRender bodies need the
// members and calls they provide.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
// PK0123: SimGui::GuiPaletteCtrl (original name; 'ESpc').
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
// PK0123: SimGui::GuiTextEdit (GuiTextEdit, 'ESte').  onRender is in ssGuiTextEdit.cpp; onAdd
// and the bitmap-array load are written below (for GuiEnterTextEdit, which
// calls onAdd out of line).
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
// PK0136: SimGui::GuiTabCtrl (GuiTabCtrl, 'GTcl') persistence and inspection.
//------------------------------------------------------------------------------------------------


//------------------------------------------------------------------------------------------------
// SimGui::GuiTabList ('GTtl').  Every child is cast to GuiTabCtrl unchecked
// (__DynamicCast to GuiTabCtrl, result used without a NULL test).
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
// SimGui::GuiFancyList (declared above, not yet instantiated).
// The members, in source order.
//------------------------------------------------------------------------------------------------

}

// The class sizes: GuiTabCtrl 0x35c, GuiTabList 0x2e0.
// GuiFancyList 0x360; the column record stride 0x68.
// GuiFancyScrollList 0x1dc over Control 0x1ac.
// GuiTitleWin 0x2fc, GuiTextEdit 0x45c,
// GuiPaletteCtrl 0x1b4; the members at the offsets the bodies use.
// The fields the new members use are at the offsets the bodies use.  layout_gate
// cannot probe this file (its classes are namespace-scope in a .cpp), so the compiler checks them here.
// GuiButton 0x41c; the stand-in's own two members follow it.

// 'EScx' is SimGui::GuiComboBox now (registered at the end of this file).
// The HUD control classes (SimGui/inc/ssHudControls.h): the static-init table registers each
// under the tag below, and each getClass is a plain a load of the TaggedClass and a return.
// Registered under the name "SimGui::HudMapView", tag 'HUmv': its getClass
// returns its class rep.  The registration is in the tag unit, which is also where the implicit ~HudMapView
// is emitted,
// between ~HudComboBox and ~HudPalModCtrl.
#include "ssHudMapView.h"
// HudMtrShields is registered after Radar in the recovered meter group below.
// SimGui::MapViewDelegate's tag is registered in ssDelegateRegistrations.cpp (the original delegate-registration unit).
// 'ESyn' is SimGui::GuiYNButton now (ssGuiYNButton.cpp).
// SHsl: SimGui::GuiSlider's IMPLEMENT_PERSISTENT_TAG is at the end of this file.


//------------------------------------------------------------------------------------------------
// shell controls derived from the GuiTextEdit (GuiTextEdit) and GuiButton (GuiButton) above,
// registered from the shell-tag initialiser.  Each class's getClass and its
// TaggedClass<T> factory (create/destroy/getName, per tag) are DECLARE/IMPLEMENT_
// PERSISTENT instances and are not written by hand.
//------------------------------------------------------------------------------------------------
#include "ssGuiIRCTextEdit.h"


namespace SimGui
{

// GuiCellList (tag GCli) is declared in ssShellControls.h: GuiCompList derives it.

void drawDashedHorizontalRun(GFXSurface *sfc, Point2I *p0, Point2I *p1, DWORD color);
void drawDashedVerticalRun(GFXSurface *sfc, Point2I *p0, Point2I *p1, DWORD color);


}  // namespace SimGui


// THE 'ESsm' tag now belongs to SimGui::SmackerCtrl, the real original control
// (fearGuiSmacker.cpp), and two classes must not both claim it -- whichever registered
// second would win by accident of static-initialiser order, which is not a thing to leave to
// chance in a class the whole shell instantiates.
//
// THE ESSmacker class itself is left in place on purpose.  It is the fallback if the real control
// misbehaves, and its diagnostics are the record of how the stand-in was got working -- they are
// what printed the intro.smk decode this was verified against.  Only the TAG moves.
//
// RESTORED 2026-09-06.  This was commented out for an hour while SimGui::SmackerCtrl took the
// 'ESsm' tag, and the main menu stopped building its campaign control -- silently, with the game
// still up.  mainmenu.gui carries TWO ESsm records (tools/gui_essm.py: smkTag 372001 and 372002),
// and the real control cannot yet survive being instantiated for them.  See the long note at the
// bottom of fearGuiSmacker.cpp for the before/after measurement.
//
// So the stand-in keeps the tag, and the real control is in the image but unclaimed -- reachable by
// name for the work that needs it, and not in the path of every original .gui until it can survive
// one.
// IMPLEMENT_PERSISTENT_TAG( SimGui::ESSmacker,  FOURCC('E','S','s','m') );



//=============================================================================================================================
// SimGui::GuiChatController (ssShellControls.h, tag GCcc): the wait room's player list (tag 0x22921).  Its children are one GuiButton per
// remote player, m_chatEntryClientId holding the client id.  They live here, beside the GuiButton the original class constructs (a class this file
// keeps local); the rest of the wait room's controls are in ssShellControls.cpp.
//=============================================================================================================================
#include <PlayerManager.h>
#include <ssPlayerRep.h>
#include <FearDcl.h>
// The controls look the PlayerManager up the same way everywhere: `manager->findObject( 0x273 )`, then a
// __DynamicCast from SimObject
// to PlayerManager, with the manager copied first.  That copy is what an INLINE
// Function taking the manager compiles to (a local variable does the same; the plain expression `manager->findObject(...)` does not), so the sites
// call this.  The tree's PlayerManager::get (PlayerManager.h) is the Tribes C cast, which the original callers do not use; it is left alone because
// ~50 objects include that header.  (Also defined, identically, in simGuiPersTags.cpp / ssShellControls.cpp.)
static inline PlayerManager *ssGetPlayerManager( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject( PlayerManagerId ) );
}

namespace SimGui
{

//=============================================================================================================================
// SimGui::GuiComboBox ('EScx'), HudComboBox ('HUcx') and their pop-ups (inc/ssShellControls.h): the combo of every shell screen.  The functions are
// in source order; they sit here, at the end of the file, because the pop-up builds the file's GuiScrollCtrl.
// Behaviour kept: GuiComboTextList::selectedServerRowDataWord tests
// `selected > 0` (row 0 is never returned); GuiComboBox::setFont / setFontHL pass the member tag, not their argument, to the list.
//=============================================================================================================================

// The destructors are the compiler's (the bitmap handle).

//=============================================================================================================================
// SimGui::GuiFancyScrollList ('Gfls', 0x1dc over Control): a GuiFancyList in a scroll control, laid out so the list's column header stays put.  The
// functions are in source order.  Its sole parent in the wait room is GuiServerInfoController::onWake (below).
//=============================================================================================================================

// Depot GUI text and stat views now live in ssShellControls.cpp with GuiVehCustController.
const char *getOrCreateVehicleFileName( Vehicle *vehicle );
void stripVehicleFileExtension( GuiVehCustController *, char *name );


}  // namespace SimGui


// Static tag records of the shell-tag initialiser: 'Gfli' (the TaggedClass vtable, create) and, in
// ssShellControls.cpp, 'GCsl'.
// At the end of the file.

// SimGui::GuiTabCtrl -- the members the stand-in lacked.  Appended at the END of the file.


// SimGui::GuiSlider ('SHsl') -- the Options screen's sliders.  Declared in ssGuiSlider.h; appended at the END of the
// file (the old ESSlider stand-in and its tag are replaced by comment lines of the same count).

// SimGui::GuiMisBriefController ('GCmb') -- the campaign mission briefing screen's control.  Declared in
// ssGuiMisBriefController.h, defined in ssGuiMisBriefController.cpp; appended here at the END of the file.
#include "guiMisBriefController.h"


// The Join Channel dialog's classes (inc/ssGuiIRCDialogs.h), registered in the original order after 'SGic'.

//=============================================================================================================================
// The wait room's player list (GuiChatController) and the grid it files its buttons in (GuiActiveArray).  Appended at the END of the
// file so the `#line` pins above keep every earlier value.
//=============================================================================================================================
// Original HUD button/title registrations precede the meter registrations below.
#include "ssHudButton.h"
#include "hudForceExitButton.h"
#include "ssHudTitleWin.h"
// The radar meter (SimGui/inc/ssHudMtrRadar.h): registered after HudMtrCtrl in the original table.
#include "ssHudMtrRadar.h"
// Original reticle registration: persistent tag ESha.
#include "ssHudMtrAimReticle.h"
#include "ssHudMtrWeapDisplay.h"
#include "hudMtrDamage.h"
#include "hudMtrTarget.h"
#include "hudMtrCommand.h"
#include "hudDlgChat.h"
#include "hudDlgScoreBoard.h"
#include "hudDlgPrefPopUp.h"
#include "hudDlgObjectives.h"

//=============================================================================================================================
// THE TAG UNIT'S REGISTRATIONS, all 120, in the order of its getClass stubs and of its
// static initialiser.  The headers below declare the classes registered here whose code is in other files.
//=============================================================================================================================
#include "ssServerPhoneLists.h"
#include "ssGuiEncyEntry.h"
#include "ssGuiScanxEntry.h"
#include "ssGuiAddrList.h"
#include "fearGuiSmacker.h"
#include "guiSquadController.h"
#include "guiChatRecieve.h"
#include "ssGuiSummaryControls.h"
#include "guiHeadAnimate.h"
#include "guiVehIcon.h"
#include "simGuiBulletSimpleText.h"
#include "ssIRCListBox.h"
#include "FearGuiIRCView.h"
#include "fearGuiIRCActiveTextFormat.h"
#include "fearGuiPopUpMenu.h"
#include "hudMtrChatRecieve.h"


// The registration module's own header statics, armor first, ahead of the getClass stubs.
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>

IMPLEMENT_PERSISTENT_TAG( SimGui::GuiButton, FOURCC('E','S','b','t') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiYNButton, FOURCC('E','S','y','n') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiHiddenButton, FOURCC('E','g','h','b') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiComboBox, FOURCC('E','S','c','x') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiSlider, FOURCC('S','H','s','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiScrollCtrl, FOURCC('S','H','s','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiTitleWin, FOURCC('E','S','t','w') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPreviewWin, FOURCC('E','S','p','w') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPaletteCtrl, FOURCC('E','S','p','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiListLabel, FOURCC('E','S','l','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::SmackerCtrl, FOURCC('E','S','s','m') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiTextEdit, FOURCC('E','S','t','e') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiTextList, FOURCC('E','S','t','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiAddrList, FOURCC('E','S','a','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPlayerList, FOURCC('E','S','p','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPlayerScrollList, FOURCC('E','S','s','p') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiServerList, FOURCC('E','S','s','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiServerScrollList, FOURCC('G','S','s','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPhoneList, FOURCC('G','P','s','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPhoneScrollList, FOURCC('G','P','s','s') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiCellList, FOURCC('G','C','l','i') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiBmpList, FOURCC('G','C','b','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiCompList, FOURCC('G','C','c','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiShapeView, FOURCC('G','C','s','v') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiVehicleView, FOURCC('G','C','v','v') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPlayerInfoController, FOURCC('G','C','p','i') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiVehCustController, FOURCC('G','C','v','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiSquadController, FOURCC('G','C','s','m') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiChatController, FOURCC('G','C','c','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiServerInfoController, FOURCC('G','C','s','i') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiServerInfoList, FOURCC('G','C','s','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiFireChainController, FOURCC('G','F','c','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiScoreList, FOURCC('G','S','l','t') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiScoreBoardController, FOURCC('G','S','b','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiMisBriefController, FOURCC('G','C','m','b') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiStatusDisp, FOURCC('G','S','d','i') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiTabCtrl, FOURCC('G','T','c','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiTabList, FOURCC('G','T','t','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiLoadDisplay, FOURCC('G','L','D','y') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiBmaAnimate, FOURCC('G','B','m','A') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiChatRecieve, FOURCC('G','S','c','r') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiActiveArray, FOURCC('G','i','a','a') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiActiveList, FOURCC('G','i','a','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiFancyList, FOURCC('G','f','l','i') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiFancyScrollList, FOURCC('G','f','s','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiTextWrap, FOURCC('G','f','t','w') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiTextFormat, FOURCC('G','f','t','f') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPriorityDlgCtrl, FOURCC('G','p','d','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiEncyEntry, FOURCC('G','e','c','e') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiTickerControl, FOURCC('G','t','i','k') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiScanxEntry, FOURCC('G','s','x','e') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiHeadAnimate, FOURCC('G','h','a','n') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiVehIcon, FOURCC('G','v','i','n') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiProfilePack, FOURCC('G','p','p','k') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPilotSummaryCtrl, FOURCC('G','p','s','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiVehicleSummaryCtrl, FOURCC('G','v','s','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPlayerSummaryCtrl, FOURCC('G','p','l','s') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiSquadSummaryCtrl, FOURCC('G','s','q','s') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiSPHelpCtrl, FOURCC('G','s','p','h') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiActionList, FOURCC('G','s','a','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiActionScrollList, FOURCC('G','s','a','s') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiSquadMissionHistoryCtrl, FOURCC('G','s','m','h') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiBitmapCtrl, FOURCC('G','b','m','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::BulletSimpleText, FOURCC('S','G','B','s') );
IMPLEMENT_PERSISTENT_TAG( SimGui::RecordingController, FOURCC('S','G','r','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCTextEdit, FOURCC('S','G','i','t') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCListBox, FOURCC('S','G','i','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiShutDownNotifyController, FOURCC('S','G','k','s') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCView, FOURCC('S','G','i','r') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCConnectControl, FOURCC('S','G','i','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiAdminController, FOURCC('S','a','d','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiAdminPlayerList, FOURCC('S','a','p','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCChannelFancyList, FOURCC('S','i','f','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCChannelScrollList, FOURCC('S','i','s','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCJoinControl, FOURCC('S','i','r','j') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCAwayControl, FOURCC('S','i','r','a') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiActiveTextEdit, FOURCC('S','G','a','t') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCActiveTextFormat, FOURCC('S','G','i','f') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCHelpCtrl, FOURCC('S','i','h','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPopUpMenu, FOURCC('S','G','p','m') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCChannelListBox, FOURCC('S','i','c','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCPeopleListBox, FOURCC('S','i','p','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCBanControl, FOURCC('S','i','b','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCChannelPropsControl, FOURCC('S','i','c','p') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCServerFancyList, FOURCC('S','s','f','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiIRCServerScrollList, FOURCC('S','s','s','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiCanvas, FOURCC('S','G','g','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiPauseCtrl, FOURCC('S','p','a','u') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiEnterTextEdit, FOURCC('S','e','t','e') );
IMPLEMENT_PERSISTENT_TAG( SimGui::Gui2ndCDButton, FOURCC('S','g','s','b') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiScanXList, FOURCC('S','s','x','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::GuiEncyList, FOURCC('S','e','c','l') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudButton, FOURCC('E','S','m','b') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudForceExitButton, FOURCC('E','S','f','e') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudTitleWin, FOURCC('E','S','s','t') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudBitmapCtrl, FOURCC('E','h','b','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudCloseBox, FOURCC('E','S','c','b') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudManager, FOURCC('E','S','h','m') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMeterCheckBox, FOURCC('E','S','m','c') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudPalModCtrl, FOURCC('E','S','h','p') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudBaseCtrl, FOURCC('H','U','D','b') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudSimpleText, FOURCC('H','U','s','t') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMapView, FOURCC('H','U','m','v') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudComboBox, FOURCC('H','U','c','x') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrCtrl, FOURCC('E','S','h','b') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrRadar, FOURCC('E','S','h','r') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrShields, FOURCC('E','S','s','h') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrAimReticle, FOURCC('E','S','h','a') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrWeapDisplay, FOURCC('E','S','h','d') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrDamage, FOURCC('E','S','d','a') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrTarget, FOURCC('E','S','d','t') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrChatRecieve, FOURCC('E','h','c','r') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrSelectPopUp, FOURCC('E','S','h','u') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrIntDamage, FOURCC('E','S','i','d') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrTimer, FOURCC('E','S','t','m') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudMtrCommand, FOURCC('E','h','c','o') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudDlgChat, FOURCC('E','h','c','h') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudDlgScoreBoard, FOURCC('E','h','s','b') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudDlgPrefPopUp, FOURCC('E','h','p','p') );
IMPLEMENT_PERSISTENT_TAG( SimGui::HudDlgObjectives, FOURCC('E','h','d','o') );
