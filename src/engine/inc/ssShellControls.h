#ifndef _SSSHELLCONTROLS_H_
#define _SSSHELLCONTROLS_H_

//
// The Starsiege GUI control classes waitroom.gui instantiates.
//
// Ten of these fifteen classes override read(); a class given Control::read instead consumes the
// wrong byte count and its tag comes out wrong. Two intermediates sit between the leaves and
// Control::read: (5 bytes, this tree's ActiveCtrl::read) and (113 bytes,
// SimpleText::read, with its 81-byte text buffer), so deriving from the right base supplies them.
#include <simGuiCtrl.h>
#include <simGuiActiveCtrl.h>
#include <simGuiSimpleText.h>
#include <simGuiTextList.h>
#include <simGuiScrollCtrl.h>
#include <simCanvas.h>
#include <ts_RenderContext.h>
// SimGui::TextFormat (GuiTextFormat's base) and, through its includes, Resource<> and the GFX
// resource types the members below name.
#include <SimGuiTextFormat.h>
// GuiSPHelpCtrl's base.
#include <SimGuiHelpCtrl.h>
// GuiFancyList's members: Resource<GFXBitmap>, GFXSurface, Event.
#include <simResource.h>
#include <g_bitmap.h>
#include <g_barray.h>
#include <g_surfac.h>
#include <simEv.h>
#include <ssTags.h>


class Vehicle;
class ESShapeInstance;
namespace SaveGame { class Inventory; }
struct HardPointDefinition;
struct SSComponent;
class SSWeaponTypeDefinition;

namespace TS
{
class Light;
class PerspectiveCamera;
class SceneLighting;
class Shape;
}

namespace SimGui
{

// SimGui::GuiFancyList and its column record, declared here so GuiServerInfoList below can derive
// it; the members are defined in simGuiPersTags.cpp.

struct GuiFancyListColumn                        // the 0x68-byte record onAdd builds
{
   Int32 width;                                   // onAdd 0x3c
   Int32 minWidth;                                // onAdd 0x1e
   Int32 maxWidth;                                // onAdd 0x78
   Int32 unusedWord;                                 // onAdd 0
   char  name[ 84 ];                              // header text
   Int32 index;                                   // the column's sort/pref id
};

class GuiFancyList : public SimpleText
{
public:
   typedef GuiFancyListColumn Column;
   typedef SimpleText Parent;

   DECLARE_PERSISTENT( GuiFancyList );                                      // tag 'Gfli'
   GuiFancyList();
   bool    onAdd();
   void    onRemove();
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   void    inspectWrite( Inspect *insp );
   void    inspectRead( Inspect *insp );

   Int32               m_clickedColumn;
   Int32               m_numColumns;              // ctor 6
   Int32               m_rowHeight;               // ctor 0x14
   Int32               m_headerHeight;            // ctor 0x13
   Point2I             m_fixed;                   // ctor {2,1}: fixed columns, fixed rows
   Column             *m_columns;                 // new[] in onAdd
   Int32               m_rows;                    // ctor 10
   Int32               m_selected;                // ctor -1
   Point2I             m_scroll;                  // ctor {0,0}
   // Preserve the original by-value scroll copy before GuiFancyScrollList stores the content position.
   Point2I getScrollPosition() const { return m_scroll; }
   enum DragMode { DragNone = 0, DragResize = 1, DragMove = 2, DragHeaderPress = 3 };   // a divider drag, a column move, a press on a header (a click sorts)
   Int32               m_dragMode;                // a DragMode; picks the cursor
   Int32               m_dragColumn;
   Point2I             m_dragStart;
   Resource<GFXBitmap> m_sortBitmap;              // tpcDtMembers
   Resource<GFXBitmap> m_dragBitmap;              // tpcDtMembers
   Int32               m_sortColumn;
   bool                m_sortInc;                 // ctor 1
   Int32               m_dragMin;
   Int32               m_dragMax;
   bool                m_dragFixed;               // onMouseDown: m_dragColumn < m_fixed.x
   Int32               m_dragOffset;
   const char         *m_prefPrefix;              // ctor NULL
   Int32               m_dropColumn;
   Point2I             m_dragMarker;              // drawn in drag mode 2
   DWORD               m_fillColor;               // ctor 0xf0, header fill
   DWORD               m_borderColor;             // ctor 0xee
   DWORD               m_lineColor;               // ctor 0xef
   Int32               m_sortBitmapTag;           // ctor 0x27136
   Int32               m_dragBitmapTag;           // ctor 0x271a4

   void    computeDragLimits();
   void    dragFixedColumn(const Event &event);
   void    dragScrollColumn(const Event &event);
   Int32   getMouseCursorTag();
   bool    columnAtPoint(bool inHeader, Int32 *col, Point2I pt, bool *nearDivider, bool *leftHalf);
   void    scrollSelectionIntoView();
   Point2I getScrollExtent();
   void    onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
   void    drawColumn(GFXSurface *sfc, bool hasSel, Point2I offset, RectI clip, RectI sel, Int32 column);

   // PK0249
   void    saveColumnPrefs();
   void    loadColumnOrder();
   Column *findColumn(Int32 index);
   void    setRowCount(Int32 rows);
   void    setColumnWidth(Int32 col, Int32 width);
   void    setColumnRange(Int32 col, Int32 minWidth, Int32 maxWidth);
   void    fitScrollColumns();
   bool    getScrollCellRect(RectI *r);
   bool    getScrollColumnRect(RectI *r);
   bool    getScrollRowRect(RectI *r);
   void    updateDropMarker(Point2I pt);
   void    onKeyDown(const Event &event);
   void    onMouseDown(const Event &event);
   void    onMouseDragged(const Event &event);
   void    onMouseUp(const Event &event);

   // The base list has nothing to sort (GuiIRCServerFancyList overrides it).
   virtual void sortEntries() {}
   virtual void setSelected(Int32 row);
   virtual void setSortColumn(Int32 col);
   virtual void onCellClicked(Int32 row, Int32 col);
   void    onKeyRepeat(const Event &event);
   virtual void drawHeaderCell(GFXSurface *sfc, Int32 column, Point2I offset);
   virtual void drawEntry(GFXSurface *sfc, Int32 column, Point2I offset, Int32 row);
};

// SimGui::GuiFancyScrollList: base SimGui::Control (flags 3), sizeof 0x1dc,
// destructor with 54 slots: Control's 53 and one new
// virtual, slot 53, which lays the three children out (the GuiScrollCtrl, the
// content Control and the GuiFancyList) and fits the scrolling columns. The Responder
// onAdd creates the children (GuiScrollCtrl 0x284 B
// // into m_scrollCtrl, a Control 0x1ac B into m_content, the GuiFancyList 0x360 B into m_list).
// simGuiPersTags.cpp defines the members; ssServerPhoneLists.h's Join-screen wrappers derive it.
// The original game creates it through GuiIRCServerScrollList's onWake; GuiFancyList
// reaches it through dynamic_cast<GuiFancyScrollList *>(parent).
class GuiFancyScrollList : public Control
{
public:
   DECLARE_PERSISTENT( GuiFancyScrollList );      // tag 'Gfls';, getClass
   GuiFancyScrollList();

   GuiFancyList *m_list;                          // onAdd new 0x360 (the GuiFancyList ctor)
   GuiScrollCtrl *m_scrollCtrl;                   // onAdd new GuiScrollCtrl 0x284 (GuiScrollCtrl here)
   Control      *m_content;                       // onAdd new Control 0x1ac
   Point2I       m_lastScroll;                    // ctor {0,0}: the list's scroll offset last copied to the content control
   Point2I       m_lastExtent;                    // the list's scroll extent last copied to the content control (onPreRender)
   Point2I       m_lastPosition;                  // ctor {0,0}: the content control's position last seen
   DWORD         m_fillColor;                     // ctor 0xf0
   DWORD         m_borderColor;                   // ctor 0xee
   Int32         m_scrollBitmapTag;               // ctor 0x29811

   bool onAdd();
   void replaceChildObject( GuiFancyList *list );
   virtual void layoutChildren();
   void setIrcListInteractive( bool on );
   void onPreRender();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void resize( const Point2I &newPosition, const Point2I &newExtent );
   void editResized();
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   void inspectWrite( Inspect *insp );
   void inspectRead( Inspect *insp );
};


// The classes whose members the wait room's refreshes call hold pointers to each other, so they are
// declared ahead of their definitions.
class GuiTextList;
class GuiAdminPlayerList;
class GuiServerInfoList;
class GuiStatusDisp;
class GuiComboBox;

// tag GCvc, original size 0x1ec. The members without a recovered
// use stay offset-named. WaitRoomDelegate::TagVehicleList carries this class's vtable.
const char *getOrCreateVehicleFileName( Vehicle *vehicle );

class GuiVehCustController : public Control
{
   typedef Control Parent;
  public:
   DECLARE_PERSISTENT( GuiVehCustController );
   GuiVehCustController();

   Vehicle *m_selectedSlotVehicle; // selected slot's current vehicle object
   Int32  m_techLevel;                   // ctor 0
   float  m_combatValueLimit;      // compared with totalCombatValue by the stats warning path
   float  m_massLimit;             // compared with totalMass by the stats display/warning paths
   float  m_combatValueThreshold;  // optional combat warning threshold, inferred from readers
   float  m_massThreshold;         // optional mass warning threshold, inferred from readers
   float  m_combatValue;           // ctor 0. resetPlayerListState sums the other players' vehicles' totalCombatValue here
   float  m_mass;                  // ctor 0.  and their totalMass here
   Int32  m_selectedItemCode;                   // ctor 0.  The component code or weapon type id the open slot page has selected
   char  *m_skinName;              // ctor 0.  The wildcard skin texture name onMessage 0x22546 copies off the vehicle's shape (new[]'d, deleted by the next copy)
   bool   m_changed;                   // ctor 0
   bool   m_vehicleSaved;                   // ctor 0 (stored last)
   Int32  m_selectedDepotPageTag;  // showVehicleDepotPage stores its page-tag argument; ctor selects the engine page
   bool   m_showStatBars;                   // ctor 0
   Int32  m_vehicleRowSpacingAdjustment; // read; to row stride
   Int32  m_vehicleRowTopOffset;         // read; to first row y
   bool   m_serverLimitsActive;                   // ctor 0
   bool   m_previewViewVisible;    // ctor 0.  The visibility last pushed to the preview view by onPreRender
   bool   m_previewViewStale;      // ctor 1.  Set until onPreRender has pushed the visibility once

   // The depot controller's lifecycle overrides.  onAdd (slot 13) clears the availability counts and, in a campaign, restores the stored squad
   // vehicles' parts to them; onRemove (slot 14) releases the selected vehicle; onWake (slot 44) shows the engine
   // page with every slot button refreshed to the selected vehicle.
   bool onAdd();
   void onRemove();
   void onWake();
   void onPreRender();                                                  // slot 43: shows the preview view with the page and points its overlay at the hovered weapon slot
   void removeHudPrefVariables();                                       // deletes the $hudPref:: variables the weapon-group saves wrote

   // Totals the combat value and mass of every other player's stored vehicle on the
   // local player's team into m_combatValue / m_mass.  Called by WaitRoomDelegate::populateShellScreenControls on WaitRoomDelegate::TagVehicleList.
   void resetPlayerListState();

   // True unless m_selectedDepotPageTag is the engine page tag.
   bool controlIsNotEngineSlot();
   void replaceSlotVehicleObject( UInt32 size, void *data, bool flag );
   void serializeSelectedVehicle( UInt8 **data, Int32 *length );        // the selected vehicle's persistent bytes (new[]'d), or null and 0
   bool hasSelectedVehicle() { return m_selectedSlotVehicle != 0; }      // inline in the depot delegate's accept handler
   const char *selectedVehicleFileName() { return m_selectedSlotVehicle ? getOrCreateVehicleFileName( m_selectedSlotVehicle ) : 0; }   // inline in the wait room
   const char *buildVehicleStatText();                            // the complaint about the selected vehicle's stats and slots, or null when acceptable
   void deleteSelectedVehicle();                                        // deletes the selected row's vehicle file and refreshes the list's buttons
   void restoreSlotVehicleFromEntry( Int32 playerId );
   void refreshVehicleConfigDisplay();
   void updateDepotVehicleNameLabel( char *text );                      // the name label: the text, or the selected vehicle's file name without extension
   void updateVehicleStatsDisplay();
   // Inline: a mass capped at the server's mass limit (updateVehicleStatsDisplay: the by-value parameter is the copy the bytes show).
   float limitMass( float mass ) const { return min( mass, m_massLimit ); }
   // Inline in the wait room's screen setup: the server's limits copied in, every global loaded before the first store.
   void setServerLimits( Int32 techLevel, float mass, float combat, float massThreshold, float combatThreshold )
   {
      m_techLevel = techLevel;
      m_massLimit = mass;
      m_combatValueLimit = combat;
      m_massThreshold = massThreshold;
      m_combatValueThreshold = combatThreshold;
   }
   void advanceVehicleDepotPage( bool disabled );                       // re-selects the current depot page; disabled greys the depot buttons instead of refreshing

   // The vehicle depot's list, selection and stat-bar members.
   void setDepotVehicle( const char *name );
   void countFilledSlotsOfPanel();
   void showStatusDialog();
   void refreshVehicleStatBars( bool show );
   void populateVehicleList( bool filterCampaign );
   void refreshVehicleListAndNotify();
   void showVehicleDepotPage( Int32 pageTag );
   bool hasVehExtension( const char *name );
   void setDepotPreviewVehicle( const char *name );
   void updateDepotVehicleNameField();
   bool saveVehicleDefinition( const char *name );
   void readDepotNameField();
   void moveSlotItemUseCount( Int32 from, Int32 to );
   void moveWeaponTypeUseCount( Int32 from, Int32 to );
   void showVehicleLoadoutPage( Int32 slot );
   // Slot 11.
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   void onDeleteNotify( SimObject *object );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   //    // primary slot 53: the Responder::onMessage override (reached through a secondary thunk),
   DWORD onMessage( SimObject *sender, DWORD msg );

   Persistent::Base::Error read( StreamIO &sio, int version, int user );
};

// // Free functions of the depot's loadout bookkeeping.
bool isCampaignProfileActive();
void loadCurrentVehicleDef();
void countFilledLoadoutSlots( Vehicle *vehicle );
bool clearUnavailableLoadoutSlots( Vehicle *vehicle, SimManager *manager );
bool isVehicleDefAvailable( Vehicle *current, const char *name, SimManager *manager, bool campaignOnly );
void getFileNameFromPath( char *path );


// tag Giaa, original size 0x21c4.  A grid container: its children are laid out `columns` to a row,
// each in a cellSize cell with spacing between.  The ctor clears a 256 x 4 cell table (one byte and one dword per cell, 8 B each)
// // in cells, then stores the defaults below.
class GuiActiveArray : public Control
{
   typedef Control Parent;
  public:
   struct Cell
   {
      UInt8 used;                   // ctor 0; setGridCellObject sets it
      Control *object;              // ctor 0; the child laid out in this cell
   };

   DECLARE_PERSISTENT( GuiActiveArray );
   GuiActiveArray();
   Cell cells[ 256 ][ 4 ];          // 0x2000 bytes
   Int32 columns;                   // ctor 4, read last
   Point2I cellSize;                // ctor (50, 100)
   Point2I spacing;                 // ctor (5, 10), read first
   bool persistedFlag;                // ctor 0, read from a dword; no reader recovered

   void setColumns( Int32 count );
   bool onAdd();
   void onRemove();
   void removeObject( SimObject *object );
   void onDeleteNotify( SimObject *object );
   Control *findLastOccupiedGridCell();
   SimObject *addObject( SimObject *object );
   // A cell is named by a Point2I passed by value: x = the column (0..3), y = the row (0..255).
   SimObject *setGridCellObject( Control *child, Point2I cell );           // adds the child, files it in the cell (re-homing any occupant)
   void findFreeGridCell( Control *child );                                // first empty cell, row-major
   void positionGridCellObject( Point2I cell );                            // moves the cell's child, then resizes to the last used row
   Point2I findGridCell( SimObject *object );                              // the cell holding the object, or (-1, -1)
   void positionAllGridCellObjects();
   void inspectWrite( Inspect *insp );
   void inspectRead( Inspect *insp );
   void scrollToGridCell( Int32 column, Int32 row );                       // moves the array so the cell is inside its parent
   void onKeyDown( const Event &event );                                   // Tab leaves the array, the arrows walk its cells
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
};


// tag GCcc, original size 0x1b0.  RTTI SimGui::GuiChatController (descriptor).  The wait room's
// // player list (tag 0x22921): m_buttons is the container whose children are one button per remote player.  The ctor clears it; the class's
// removeObject and onDeleteNotify clear it again when that child goes away.
class GuiChatController : public Control
{
   typedef Control Parent;
  public:
   DECLARE_PERSISTENT( GuiChatController );
   GuiChatController();

   GuiActiveArray *m_buttons;      // ctor 0; onWake: the grid the buttons are filed in (tag 0x22922)

   void createEntryButton( SimObjectId clientId );
   void markWaitRoomEntryForDelete( Int32 clientId );
   void refreshPanelForRemotePlayer( SimObjectId clientId );

   bool onAdd();
   void onRemove();
   void removeObject( SimObject *object );
   void onDeleteNotify( SimObject *object );
   void onWake();
   bool sendChatMessage( const char *text );                    // the wait room's typed line, to the checked recipients
   // The Responder's two, overridden here: each takes a new slot of the Control vtable, in declaration order.
   DWORD onMessage( SimObject *sender, DWORD msg );
   void onKeyDown( const Event &event );
   void onPreRender();
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
};


// tag GCpi, original size 0x1b4.  The name field of the wait room (tag 0x226c9).
class GuiPlayerInfoController : public Control
{
   typedef Control Parent;
  public:
   DECLARE_PERSISTENT( GuiPlayerInfoController );
   GuiPlayerInfoController();

   // Inline: whether the identity was edited since the last call, clearing the flag (WaitRoomDelegate::preRender).
   bool takeChanged()
   {
      bool changed = m_changed;
      m_changed = false;
      return changed;
   }

   bool   m_changed;                   // ctor 0
   bool   m_changePending;                   // ctor 0
   bool   m_deferRefresh;                   // ctor 1
   Int32  m_reserved;                 // not set by the constructor; never read

   struct Identity                 // 0x2f B: what fillIdentity writes and the wait room hands to PlayerManager::sendPlayerInfo
   {
      char   name[ 23 ];         // from $client::Name
      char   squad[ 23 ];        // from $client::SquadName
      UInt8  team;                 // from $client::Team
   };

   void fillIdentity( Identity *dest );
   void populateEntryFlagsList( SimObjectId clientId );
   void setDependentControlsEnabled( bool disabled );
   void refreshOrDefer( bool defer );
   void saveClientIdentity();                                    // the team, name and squad fields to the $client:: variables
   DWORD onMessage( SimObject *sender, DWORD msg );
   bool onAdd();
   void onRemove();
   void onWake();
   void onPreRender();
   void exportClientPrefs();
   void populateTeamList();
   void loadClientPrefs();
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   const char *nameComplaint();
};


// // tag GCsi, original size 0x1b4.  The wait room's player panel (WaitRoomDelegate::TagPlayerPanel): m_list is its GuiServerInfoList.
class GuiServerInfoController : public Control
{
   typedef Control Parent;
  public:
   DECLARE_PERSISTENT( GuiServerInfoController );
   GuiServerInfoController();

   GuiServerInfoList *m_list;      // ctor 0; onWake: a GuiServerInfoList
   GuiFancyScrollList *m_scrollList;      // ctor 0 (stored first); onWake: the GuiFancyScrollList that holds the list

   void refreshPlayerPanelOnAdd( Int32 clientId );
   void refreshPlayerPanelOnRemove( Int32 clientId );
   void refreshEmbeddedPlayerList( Int32 clientId );
   void clearServerInfoText();
   void loadVehicleDefIntoPanelIfPresent( Int32 clientId );
   void onWake();
};


// // tag Sadc, original size 0x1b0.  The wait room's chat-source panel (tag 0x229e9): m_list is its GuiAdminPlayerList.
class GuiAdminController : public Control
{
   typedef Control Parent;
  public:
   DECLARE_PERSISTENT( GuiAdminController );
   GuiAdminController();

   GuiAdminPlayerList *m_list;     // ctor 0

   void updateKickBanButtons();
   void onPreRender();
   void onWake();
   DWORD onMessage( SimObject *sender, DWORD msg );
   void addChatSourceUnlessLocalPlayer( SimObjectId clientId );
   void removeChatSourceUnlessLocalPlayer( SimObjectId clientId );
   void updateListForNonLocalPlayer( SimObjectId clientId );
};


// tag EStl, original size 0x300. The original tpcDtorCount is 22:
// 1 + SimpleText(19) + Vector<Entry> + Resource<GFXBitmap>, read out of the
// // original destructible-member list. Two members are bools (read one byte each), one is the
// // selected row (-1) and one the row height resizeToFitEntries multiplies the count by.
class GuiTextList : public SimpleText
{
   typedef SimpleText Parent;
  public:
   DECLARE_PERSISTENT( GuiTextList );
   GuiTextList();

   // Entry is shaped after SimGui::TextList::Entry (simGuiTextList.h): its destructor is trivial, so
   // the descriptor does not give it. Nothing here depends on its width.
   struct Entry
   {
      Int32  stdTag;
      char  *text;
      void  *data;                   // the row's own value: a client id (ssAdminController) or a heap-copied string (ssGuiAddrList), per list
   };

   Vector<Entry>        entries;          // original dtMember list
   bool                 actionOnSelect;   // ctor 0; read; setSelectedIndex calls onAction() when set
   bool                 noDuplicates;     // ctor 1; read; addEntryFront drops a text already in the list
   Resource<GFXBitmap>  bitmap;           // original dtMember list
   Int32                selected;         // ctor -1
   Int32                rowHeight;        // ctor 0

   // Slot 68, the first virtual after SimpleText's 68 (the original table is 70 slots; slot 69 is the onKeyRepeat).
   virtual void clearEntry( Entry *entry );

   const char *getSelectedText();
   Int32       getSelectedStdTag();
   Int32       getNumEntries();
   Int32       getSelectedIndex();
   Int32       getRowHeight();
   Int32       findEntry( const char *text );
   void        setSelectedIndex( Int32 index );
   void        resizeToFitEntries();
   void        sortListEntries();
   void        addEntryFrontTag( Int32 stdTag );                 // (addEntryFront with an entry made from a tag)
   void        addEntryFront( const char *text );
   void        addEntryBack( const char *text );
   void        addEntryBackTag( Int32 stdTag );                  // (addEntryBack with an entry made from a tag)
   void        removeLastEntry();
   void        clearEntries();
   void        removeEntryFront();
   void        removeSelectedListRow();
   const char *getEntryText( Int32 index );                      // the row's text, 0 for an index out of range
   void        removeEntryAt( Int32 index );                     // releases the row, closes the gap, clears the selection
   Entry       createEntry( Int32 stdTag, const char *text );
   static int __cdecl compareByString( const void *a, const void *b );   // (a file-scope function in the original TU)

   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   bool onAdd();                                                 // loads the marker bitmap
   void onRemove();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void onWake();                                                // row height from the font
   void onMouseDown( const Event &event );
   void onKeyDown( const Event &event );
   bool becomeFirstResponder();
   void onKeyRepeat( const Event &event );                       // (; the Responder thunk overrides onKeyRepeat)
   void stepListSelection( Int32 down );                         // moves the selection one row and scrolls it into view
};

// tag GBmA, original size 0x2fc. One destructible member: the
// original tpcDtorCount 21 is 1 + SimpleText(19) + Resource<GFXBitmapArray>.
class GuiBmaAnimate : public SimpleText
{
   typedef SimpleText Parent;
  public:
   DECLARE_PERSISTENT( GuiBmaAnimate );
   GuiBmaAnimate();

   // // The layout is the's (frameInterval = 0.3f, two flags = 1), onAdd
   // // (the start time comes from the manager), onPreRender (the start time compared as a time against the float frameInterval;
   // // the frame number compared to numBitmaps plus holdFrames) and inspectRead (frameInterval Type_RealF,
   // // holdFrames Type_Int32, loop Type_Bool). frameInterval is a float; read consumes the same four bytes.
   Resource<GFXBitmapArray>  bma;          // original dtMember list
   float                     lastTime;     // manager time of the last frame step
   Int32                     frame;        // current frame
   Int32                     bitmapArrayTag;  // the bitmap-array tag (loadBma)
   float                     frameInterval;   // seconds per frame, ctor 0.3f
   Int32                     holdFrames;      // extra frames held past the last bitmap
   bool                      playing;      // ctor 1; cleared when a one-shot ends
   bool                      loop;         // ctor 1; inspect Bool; original read sets it (see .cpp)

   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   bool onAdd();
   void stop();
   void restart();
   void loadBma( Int32 tag );
   void onPreRender();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
};

// // locals, one dword into m_rightAlign (!= 0), then m_valueColumn and m_unitTextTag.
class GuiStatusDisp : public SimpleText
{
   typedef SimpleText Parent;
  public:
   DECLARE_PERSISTENT( GuiStatusDisp );
   GuiStatusDisp();

   bool   m_enabled;               // ctor 1; onRender draws in hFont (else hFontDisabled) and only an enabled bar compares its two values
   bool   m_immediate;             // ctor 0; setStatBarValue clears it, setStatBarValueImmediate sets it (whole numbers instead of a tenth)
   Int32  m_mode;                  // ctor 1; setStatBarValue stores 2 when the slot is not 0 (a "value / maximum" pair)
   bool   m_shown;                 // ctor 1; onRender draws nothing without it
   char  *m_unitText;              // ctor 0; the copy of the string for m_unitTextTag, drawn after the values
   Int32  m_unitTextTag;           // ctor 0; read (the last read); inspect tag range
   Int32  m_valueColumn;           // ctor 0; read; x of the value text from the control's left (0: right after the label)
   float  m_value[ 2 ];            // the two bar values, ctor 0 (setStatBarValue stores the value rounded to a tenth)
   bool   m_rightAlign;            // ctor 0; read (the dword != 0); the first value ends at the control's right edge

   void setEnabled( bool b ) { m_enabled = b; }              // inline: setSelected stores the mass and combat bars' flag through a one-byte stack temporary
   void setShown( bool b ) { m_shown = b; }                  // inline: setSelected stores showStats through a one-byte stack temporary
   void setStatBarValue( Int32 slot, float value );
   void setStatBarValueImmediate( Int32 slot, Int32 value );
   void replaceResolvedTagString( Int32 tag );                // m_unitTextTag = tag; m_unitText = a copy of the tag's string
   void formatTenthsFromFloat( char *buffer, float value );   // "%d" of value * 10 with the decimal point put back (no caller in the image)

   bool onAdd();
   void onRemove();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
};


// tag GSlt, RTTI SimGui::GuiScoreList, original size 0x378 over GuiFancyList (0x360) /
// Responder. The scoreboard's list: the main board (one row per player) or, with `summary`,
// the team summary (one row per allowed team).  It overrides four virtuals against GuiFancyList's: getClass (slot 5), the destructor
// (slot 7, implicit), sortEntries (slot 68) and drawEntry (slot 74); the Responder table's thunks
// are Borland's.  It has no read / write / onAdd of its own.
//
// Layout:
//     Vector<Row> rows      block size 5; ONE Row per board line, holding only the cell of the SORT column
//     Int32       listStyle 0 shell, 1 HUD at high resolution, 2 HUD at low resolution (setListStyle)
//     Int32       summary   0 the player board, 1 the team summary (the controller's onAdd stores 1 into the second list)
class GuiScoreList : public GuiFancyList
{
   typedef GuiFancyList Parent;
  public:
   struct Row                        // 8 bytes, Vector<SimGui::GuiScoreList::Row>
   {
      Int32  id;                     // the player board: the PlayerRep id; the summary: the team index 0..3
      char  *text;                   // new[]'d copy of the sort column's cell (null when it is empty); rebuildRows frees them
   };

   Vector<Row> rows;
   Int32       listStyle;
   Int32       summary;

   DECLARE_PERSISTENT( GuiScoreList );                              // tag 'GSlt'
   GuiScoreList();

   void buildColumnsFromPrefs();
   void sortEntries();
   void rebuildRows();
   void setListStyle( Int32 style );
   void drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row );
};


// tag GSbc, original size 0x2f8
//
// // Layout (SimpleText plus 0x18 bytes): the ctor zeroes the first five; lastRequestTime is first written by onAdd.
//     GuiFancyScrollList * scoreScroll    onAdd: new 0x1dc + GuiFancyScrollList; the
//                                                 main board, laid out under summaryScroll by resize
//     GuiFancyScrollList * summaryScroll  onAdd: the second list; visibility = the pref byte
//                                                 (applyScoreHudPrefs); resize places it at (0,0)
//     GuiScoreList *       scoreList      onAdd: new 0x378 + GuiScoreList; the child of
//                                                 scoreScroll (replaceChildObject)
//     GuiScoreList *       summaryList    onAdd, same class, summary = 1; the child of summaryScroll
//     Int32                listStyle (stored by the style setter, passed on to both lists,
//                                               and resize compares it with 2)
// //     float                lastRequestTime onAdd = the manager's time; onRender:
//                                                 when more than seconds have passed, restamp and
//                                                 requestScoreInfo
// The Responder table's thunks are Borland's.
class GuiScoreBoardController : public SimpleText
{
   typedef SimpleText Parent;
  public:
   DECLARE_PERSISTENT( GuiScoreBoardController );
   GuiScoreBoardController();

   GuiFancyScrollList *scoreScroll;
   GuiFancyScrollList *summaryScroll;
   GuiScoreList       *scoreList;
   GuiScoreList       *summaryList;
   Int32               listStyle;
   float               lastRequestTime;

   bool onAdd();
   void setListStyle( Int32 style );
   void applyScoreHudPrefs();
   void editResized();
   void resize( const Point2I &newPosition, const Point2I &newExtent );
   void onPreRender();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );

   Persistent::Base::Error read( StreamIO &sio, int version, int user );
};


// tag GLDy, original size 0x2f4. One destructible member: the original tpcDtorCount
// 21 is 1 + SimpleText(19) + Resource<GFXBitmap>.
class GuiLoadDisplay : public SimpleText
{
   typedef SimpleText Parent;
  public:
   DECLARE_PERSISTENT( GuiLoadDisplay );
   GuiLoadDisplay();

   Resource<GFXBitmap>  bitmap;        // original dtMember list
   float                startTime;     // manager time at onAdd / show
   float                blinkTime;     // manager time of the last blink toggle
   bool                 blinkOn;       // ctor 1; the text is drawn while set
   float                progress;      // fractional part of (now - startTime) / 10

   bool onAdd();
   void show( bool visible );
   void onPreRender();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
};

// 0x2e0 + 4 + 4 + 4 + 4 (bool, padded) + 4 == 0x2f4.

// The descriptor gives GuiVehicleView this base at offset zero. Its constructor and
// // read are its own; the shared preview state reaches the end of the base.
#define GUI_SHAPE_VIEW_OVERLAY_BITMAP_COUNT 5
class GuiShapeView : public ActiveCtrl
{
   typedef ActiveCtrl Parent;
  public:
   GuiShapeView();
   DECLARE_PERSISTENT( GuiShapeView );                                  // tag 'GCsv'
   bool onAdd();
   void onRemove();
   virtual void onPreRender();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void setVisible( bool visible );
   void onMouseDown( const Event &event );
   void onMouseUp( const Event &event );
   void onMouseDragged( const Event &event );
   void onKeyDown( const Event &event );
   //    // A virtual of the control base.  Only a control with the keyboard enabled takes the first-responder role.
   bool becomeFirstResponder() { return keyboardControlsEnabled; }
   void onKeyRepeat( const Event &event );
   void drawWireframeBox( const Box3F &box, Int32 color );
   void setOverlayWorldPoint( const Point3F *point );                  // point 0 turns the overlay off
   void setDisplayedShapeByName( const char *shapeName );
   TS::PerspectiveCamera *camera;        // onAdd allocates PerspectiveCamera
   TS::RenderContext renderContext;
   TS::SceneLighting *sceneLighting;     // onAdd allocates SceneLighting
   TS::Light *directionalLight;          // onAdd installs directional light
   float nearPlane;                      // camera near distance
   float farPlane;                       // camera far distance
   float fovHalfAngle;                   // half-angle passed to tan()
   Resource<TS::Shape> displayedShapeResource; // loaded by setDisplayedShapeByName
   char displayedShapeName[ 82 ];        // read consumes 81 bytes
   ESShapeInstance *displayedShapeInstance; // setDisplayedShapeByName creates; vehicle view borrows
   bool ownsDisplayedShapeInstance;      // gates deletion of displayedShapeInstance
   Resource<TS::Shape> padShapeResource; // onAdd loads herc_pad.dts
   ESShapeInstance *padShapeInstance; // onAdd builds the pad shape
   bool renderPadShape;                  // gates pad shape rendering
   float cameraHeading;                  // applied as a Z rotation
   float cameraDistance;                 // Y-axis preview distance before scaling
   float cameraTilt;                     // applied as an X rotation
   float cameraDistanceScale;            // ctor value 1.0f, multiplies cameraDistance
   Point3F displayedShapeCenter;         // copied from shape center
   bool keyboardControlsEnabled;         // gates arrow-key angle controls
   bool interactionEnabled;              // gates pointer controls and active redraw
   Point2I dragStartMousePosition;
   float dragStartCameraTilt;
   float dragStartCameraHeading;
   float cameraTiltMax;                   // ctor 0.5f
   float cameraTiltMin;                   // ctor 0.0f
   bool autoRotateEnabled;               // loaded from stream; gates heading animation
   bool rotationActive;                  // controls automatic heading updates
   UInt8 rotationStartArmed;              // set by input and consumed after delay
   float rotationStartDelay;              // ctor 5.0f; delay before rotation starts
   float previewClockTime;                // manager time sampled on preview setup
   float rotationTimeScale;               // ctor 0.7f; elapsed time divisor
   UInt8 overlayEnabled;                 // gates overlay bitmap projection/draw
   Resource<GFXBitmapArray> overlayBitmapArray; // loaded and used for projected overlay
   Point3F overlayWorldPoint;             // onRender transformProject input
   float overlayCycleTime;                // last overlay frame-change time
   Int32 overlayBitmapIndex;              // overlay bitmap lookup index
   Int32 overlayCyclePollCount;            // pre-render polls since last frame change
   Int32 overlayCyclePollLimit;            // ctor 1; minimum polls before frame change
   float overlayCycleInterval;             // ctor 0.1f; minimum elapsed time per frame

   void inspectRead( Inspect *insp );
   void inspectWrite( Inspect *insp );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
};


// tag GCvv, original size 0x2cc; it inherits GuiShapeView::read.
class GuiVehicleView : public GuiShapeView
{
   typedef GuiShapeView Parent;
  public:
   DECLARE_PERSISTENT( GuiVehicleView );
   GuiVehicleView();
   void onRemove();
   void onDeleteNotify( SimObject *object );
   bool ownsPreviewObject;
   SimObject *previewObject;
   void setPreviewObject( SimObject *object );
   void setPreviewFromVehicleName( const char *name );
   void setPreviewFromPersistentData( UInt32 length, void *data );
};


// tag GFcc, original size 0x2224.
// Its read is eight discarded dwords, ahead of GuiActiveArray's own read. One destructible member:
// the original tpcDtorCount 17 is 1 + GuiActiveArray(15) + Resource<GFXFont>. Members
// between the vehicle pointer and the font are unrecovered.
class GuiFireChainController : public GuiActiveArray
{
   typedef GuiActiveArray Parent;
  public:
   DECLARE_PERSISTENT( GuiFireChainController );
   GuiFireChainController();

   // GuiActiveArray ends at 0x21c4, exactly where the vehicle pointer sits; the 0x58 gap beyond m_vehicle to the font is this
   // class's own and unrecovered.
   Vehicle  *m_vehicle;    // bindVehicleToWeaponGroupMatrix stores it (deleteNotify'd); the matrix reads and writes its weapon groups
   char               m_header[ 84 ];     // the matrix's title, drawn centred over the first column; the ctor empties it
   Resource<GFXFont>  font;         // original dtMember list
   Int32              m_trailingValue;      // ctor -3; the text rows' y nudge

   bool onAdd();
   void onRemove();
   void onDeleteNotify( SimObject *object );
   void bindVehicleToWeaponGroupMatrix( Vehicle *vehicle );
   void applyWeaponGroupMatrixFromUi();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );

   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   void inspectWrite( Inspect *insp );
   void inspectRead( Inspect *insp );
};

// tag GCli, sizeof 0x2f4 over SimpleText's 0x2e0: slots 0 read,
// 1 write, 5, 7 (the implicit destructor: SimpleText's
// resources, then Control's), 11 inspectRead, 12 inspectWrite, 30 onRender, 56 onMouseDown,
// 61 onKeyDown, and three appended: 68 setSelected, 69 drawCell, 70 onKeyRepeat (Responder's;
// its thunk is the compiler's).  A row (mode 1) or column (mode 0) of equal cells,
// one of them selected.
// moveSelection's direction: the arrow key that asked for it.
enum GuiCellMove { CellMoveLeft = 0, CellMoveRight, CellMoveUp, CellMoveDown };

class GuiCellList : public SimpleText
{
   typedef SimpleText Parent;
public:
   Point2I cellSize;   // ctor 40 x 40
   Int32   numCells;
   Int32   selected;   // -1 for none
   Int32   mode;       // 1 = cells along x, 0 = along y

   DECLARE_PERSISTENT(GuiCellList);
   GuiCellList();
   Persistent::Base::Error read(StreamIO &sio, int version, int user);
   Persistent::Base::Error write(StreamIO &sio, int version, int user);
   void inspectRead(Inspect *insp);
   void inspectWrite(Inspect *insp);
   void onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
   void onMouseDown(const Event &event);
   void onKeyDown(const Event &event);
   virtual void setSelected(Int32 idx);
   virtual void drawCell(GFXSurface *sfc, Int32 idx, Point2I pos);
   void onKeyRepeat(const Event &event);
   void moveSelection(Int32 dir);
   void scrollSelectedIntoView();
   Int32 cellAt(const Point2I &pt);

   // inlined (inspectRead) and GuiBmpList::load: the count, never
   // negative; a selection past it cleared; the list's extent along its axis fitted to the cells.
   void setCellCount(Int32 n)
   {
      numCells = n;
      if (numCells < 0)
         numCells = 0;
      if (selected >= numCells)
         selected = -1;
      if (mode == 0)
         extent.y = cellSize.y * numCells;
      else
         extent.x = cellSize.x * numCells;
   }
};

// tag GCcl, original size 0x328.
class GuiCompList : public GuiCellList
{
   typedef GuiCellList Parent;
  public:
   DECLARE_PERSISTENT( GuiCompList );
   GuiCompList();

   // One icon cell, 0x38 bytes (operator new 0x38 in loadPlaceholderSlotBitmaps / loadNoWeaponLBitmap, whose inline constructor
   // is the run of stores below and whose inline destructor releaseSlotIcons expands: the four resources, last first).
   class Component
   {
   public:
      Int32               id;          // the component / weapon / skin key it stands for
      bool                oversize;    // the item's size class is above the slot's
      Int32               techLevel;   // component maxAgg / weapon techLevel: the tech level (SSVehicleStats::techLevel takes the max)
      float               combatValue; // component flatSum / weapon combatValue, copied as float
      float               mass;        // component scaledSum (times the vehicle's maxMass when scaleFlag) / weapon mass: the mass
      Int32               classMask;   // component techMask / weapon classMask; 7 when the item does not name a class
      Int32               sizeClass;   // component sizeCode / weapon sizeClass
      Int32               optionalInfo;// component field20 / weapon optionalInfo
      Resource<GFXBitmap> smallIcon;
      Resource<GFXBitmap> smallIconB;
      Resource<GFXBitmap> largeIcon;
      Resource<GFXBitmap> largeIconB;
      StringTableEntry    firstLabel;       // tag-dictionary text of the item's first label
      StringTableEntry    secondLabel;       // the second label (a skin cell holds its bitmap file name)

      Component()
      {
         id = 0;
         oversize = false;
         techLevel = 0;
         combatValue = 0;
         mass = 0;
         classMask = 7;
         sizeClass = 0;
         optionalInfo = 0;
         firstLabel = 0;
         secondLabel = 0;
      }
   };

   Int32 m_selectedCode;                                        // populateSlotIconChoices' selected code
   Int32 m_slotIndex;                                           // populateSlotIconChoices stores its slot argument: 0..7 component slots, 8..13 weapon mounts, 14 the skin page
   const HardPointDefinition *m_hardPoint;                    // the mount's hard point row (weapon pages) or null
   Int32 m_controllerValue;                                     // the controller's value
   Vector<Component *> m_components;                            // the cells' icons; ctor block size 5
   Resource<GFXBitmapArray> m_cellFrames;                       // the cell-frame bitmap array
   bool m_skinPage;                                             // loadNoWeaponLBitmap sets it, populateSlotIconChoices clears it
   SimObject *m_notifiedObject;                                 // ctor null; notification target
   SaveGame::Inventory *m_availability;                        // the depot's availability counts (campaign) or null; the controller stores it
   bool m_availabilityGate;                                     // read by the controller's slot messages

   void setNotifiedObject( SimObject *object );
   //    // The arguments are the controller's value, the slot, and the two stack words the selected code and the descriptor.
   void populateSlotIconChoices( Int32 controllerValue, Int32 slot, Int32 selectedCode, const HardPointDefinition *descriptor );
   void releaseSlotIcons();
   void reloadCellFrames( Int32 tag );                          // onAdd's helper, the bitmap-array tag argument
   void loadPlaceholderSlotBitmaps( Int32 code );
   UInt32 getSlotAllowedItemMask( Int32 slot );
   Int32 loadNoWeaponLBitmap();
   void selectChoiceByIdOrClear( Int32 id );
   Int32 getSlotIconIndex( const SSComponent *item );
   Int32 getSlotBitmapIndex( const SSWeaponTypeDefinition *type );
   Int32 selectedChoiceIdOrZero();
   bool moveComponentQuota( Int32 newId, Int32 oldId );
   bool moveWeaponQuota( Int32 newId, Int32 oldId );

   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   void inspectWrite( Inspect *insp );
   void inspectRead( Inspect *insp );
   bool onAdd();
   void onRemove();
   void onDeleteNotify( SimObject *object );
   void setSelected( Int32 idx );
   void drawCell( GFXSurface *sfc, Int32 idx, Point2I pos );
};


// tag Sapl, original size 0x300. Its read slot is GuiTextList's; the
// original tpcDtorCount 23 is 1 + GuiTextList(22), so it adds neither data nor a destructible member.
//
// The list of the wait room's chat sources (GuiAdminController::m_list): one row per remote player, the row's data word the client id.
class GuiAdminPlayerList : public GuiTextList
{
   typedef GuiTextList Parent;
  public:
   DECLARE_PERSISTENT( GuiAdminPlayerList );
   GuiAdminPlayerList();

   void onWake();
   void addChatSourceToListIfMissing( Int32 clientId );
   bool getSelectedRowDataWord( Int32 *dataWord );
   void selectRowByDataWord( Int32 dataWord );
   void removeRowBySwapWithFront( Int32 dataWord );
   void refreshChatSourceListPreservingSelection( Int32 clientId );
   Entry *findChatRowByDataWord( Int32 dataWord );
};

// RTTI SimGui::GuiServerInfoList (sizeof 0x370, base GuiFancyList): the wait room's player rows.
// Its Vector<Row> is the type descriptor name Vector<SimGui::GuiServerInfoList::Row>.
class GuiServerInfoList : public GuiFancyList
{
   typedef GuiFancyList Parent;
  public:
   struct Row                       // 0x9c bytes; refreshEntryList builds one on the stack and copies it in (`rep movs` of 0x27 dwords)
   {
      Int32  id;                    // the client id
      bool   ready;                 // PlayerRep::ready
      char   name[ 64 ];          // PlayerRep::name
      char   squad[ 64 ];         // PlayerRep::squad
      char  *owned;                 // delete[]'d and cleared by removePlayerRowById; refreshEntryList stores 0
      Int32  techLevel;             // loaded vehicle's tech level
      float  combatValue;           // loaded vehicle's combat value
      float  mass;                  // loaded vehicle's mass
      UInt8  team;                  // PlayerRep::team
   };

   Vector<Row> rows;

   DECLARE_PERSISTENT( GuiServerInfoList );                        // tag 'GCsl'
   GuiServerInfoList();
   bool onAdd();
   void sortEntries();
   void onRemove();
   void drawEntry( GFXSurface *sfc, Int32 column, Point2I offset, Int32 row );
   void onWake();

   void refreshEntryList( SimObjectId clientId );
   void refreshFromPlayerSubsystem( Int32 clientId );
   void removePlayerRowById( SimObjectId clientId );
   void loadScreenVehicleDefinition( Int32 clientId );
};


// RTTI SimGui::GuiComboTextList (sizeof 0x304, base GuiTextList; constructor inline in GuiComboPopUp::onAdd -- the
// // original `new` calls GuiTextList's constructor, stores the two vtables and zeroes a trailing member).  The pop-up's list.
class GuiComboTextList : public GuiTextList
{
   typedef GuiTextList Parent;
  public:
   Resource<GFXFont> m_unusedFont;            // empty at construction (the constructor stores 0); the destructor releases it; nothing else in the image touches it

   GuiComboTextList() {}

   bool  onAdd();
   void  clearEntry( Entry *entry );                                // (GuiTextList's, called through)
   void  setLastEntryDataWord( void *data );                        // (no caller in the image)
   void *selectedServerRowDataWord();                               // (no caller in the image)
   void  onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
};


// RTTI SimGui::GuiComboPopUp (descriptor, sizeof 0x1d8, base Control) -- the drop-down a
// combo box opens: a scroll control holding a GuiComboTextList and a frame bitmap.  Not persistent (no tag
// of its own).
class GuiComboPopUp : public Control
{
   typedef Control Parent;
  public:
   Int32               m_scrollBitmapTag;     // ctor 0x29811 (the scroll control's bitmap array); HudComboPopUp 0x2983d
   Int32               m_bitmapTag;           // ctor 0x27132 (the frame bitmap); HudComboPopUp 0x27195
   Int32               m_borderColor;         // ctor 0xef; HudComboPopUp 0xf6
   Int32               m_fillColor;           // ctor 0xf0; HudComboPopUp 0xf7
   GuiComboBox        *m_combo;               // the owning combo box (the ctor's argument)
   ScrollCtrl         *m_scroll;              // ctor 0; onAdd: a GuiScrollCtrl (0x284 B, ctor; this tree's GuiScrollCtrl)
   GuiComboTextList   *m_list;                // ctor 0; onAdd: a GuiComboTextList
   Point2I             m_size;                // sizeToWholeRows stores the width and the height here; getPosition returns it
   Resource<GFXBitmap> m_bitmap;              // onAdd: loadByTag( m_bitmapTag ), flagged BMA_TRANSPARENT
   Int32               m_below;               // ctor 1; the combo's setPos: 1 = the pop-up opens below the combo, 0 = above

   GuiComboPopUp( GuiComboBox *combo );

   void   sizeToWholeRows( Int32 width, Int32 minHeight, Int32 maxHeight );
   void   getPosition( Point2I *out );
   void   setPos( Int32 x, Int32 y );
   void   onPreRender();
   void   onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void   onRemove();
   void   onDeleteNotify( SimObject *object );
   bool   onAdd();

   // The three Responder overrides take the primary slots 53, 54, 55 (Control has 53) in this order; the Responder subobject's thunks are the compiler's.
   void   onKeyDown( const Event &event );
   void   onMouseDown( const Event &event );
   DWORD  onMessage( SimObject *sender, DWORD msg );
};


// RTTI SimGui::HudComboPopUp (descriptor, sizeof 0x1d8, base GuiComboPopUp;): the HUD palette's pop-up.
class HudComboPopUp : public GuiComboPopUp
{
   typedef GuiComboPopUp Parent;
  public:
   HudComboPopUp( GuiComboBox *combo );
};

// RTTI SimGui::GuiComboBox (descriptor, sizeof 0x308, base SimpleText, tag 'EScx';) -- every combo of the shell screens.  onAdd
// asks virtual slot 68 for the pop-up and keeps it.
class GuiComboBox : public SimpleText
{
   typedef SimpleText Parent;
  public:
   DECLARE_PERSISTENT( GuiComboBox );
   GuiComboBox();

   Int32                    m_bitmapTag;       // ctor 0x29817 (the frame bitmap array reloadBitmapResourceFromTag loads)
   Int32                    m_focusedFrameColor;        // ctor 0xec  the frame colour while focused
   Int32                    m_activeFrameColor;        // ctor 0xee  the frame colour while active
   Int32                    m_disabledFrameColor;        // ctor 0xf2  the frame colour while disabled
   Int32                    m_activeFillColor;        // ctor 0xf0  the fill colour while active
   Int32                    m_disabledFillColor;        // ctor 0xf4  the fill colour while disabled
   Resource<GFXFont>        m_font;            // ctor empty; onAdd: loadByTag( 0x251e2 )
   Resource<GFXBitmapArray> m_bma;             // ctor empty; reloadBitmapResourceFromTag
   GuiComboPopUp           *m_popUp;           // ctor 0; onAdd stores the factory's result
   bool                     m_open;            // ctor 0; setPos sets it, closePopupAndApplySelection clears it

   GuiTextList *getContentTextList();
   void         updateTextFromListSelection();

   bool  onAdd();
   void  onRemove();
   void  onDeleteNotify( SimObject *object );
   void  onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void  onAction();
   void  setFont( Int32 tag );
   void  setFontHL( Int32 tag );
   // Slot 68: the pop-up factory; HudComboBox overrides
   virtual GuiComboPopUp *load() { return new GuiComboPopUp( this ); }
   void  onMouseEnter( const Event &event );
   void  setPos();
   void  closePopupAndApplySelection();
   void  reloadBitmapResourceFromTag( Int32 tag );
};


// RTTI SimGui::HudComboBox (descriptor, sizeof 0x308, base GuiComboBox, tag 'HUcx';): the HUD palette's combo.  It
// restyles the base's tags / colours and overrides slot 68 to build a HudComboPopUp.
class HudComboBox : public GuiComboBox
{
   typedef GuiComboBox Parent;
  public:
   DECLARE_PERSISTENT( HudComboBox );
   HudComboBox();
   GuiComboPopUp *load();
};


// Original Gftf is a 0x2fc GuiTextFormat over TextFormat, with no added data. The descriptor
// gives dtor count 54 (TextFormat 53 + this class), and the factory
// calls TextFormat's before installing. Its slot 0, shared with
// the native IRC subclass; it reads font tags then calls TextFormat::read
#define SS_GUI_TEXT_FORMAT_HEIGHT_PADDING 2

class GuiTextFormat : public TextFormat
{
   typedef TextFormat Parent;
  public:
   DECLARE_PERSISTENT( GuiTextFormat );
   virtual int getHeight() { return mHeight + SS_GUI_TEXT_FORMAT_HEIGHT_PADDING; }
   void onRender( GFXSurface *surface, Point2I offset, const Box2I &updateRect );
   void inspectRead( Inspect *inspector );
   void inspectWrite( Inspect *inspector );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
};

// Three classes of the original shell-tag module (static initialiser registers all 120
// shell GUI classes). None of their tags occurs in shell.vol: the game creates them by tag at run
// time. Their reads are inherited (no slot 0/1 override).

// tag ESpw, sizeof 0x2ec (over SimpleText's vtable:
// slots 5, 7, 13 onAdd, 30 onRender, 43 onPreRender).  The constructor is implicit (inlined into
// the factory: SimpleText's, then the three Resources cleared); the destructor
// is the members' unlocks.
class GuiPreviewWin : public SimpleText
{
   typedef SimpleText Parent;
  public:
   Resource<GFXBitmapArray> hBitmapArray;   // 0x2981e IDPBA_PREVIEW_WIN previewWin.pba
   Resource<GFXPalette>     hPalette;       // "<name>.pal", setBitmap
   Resource<GFXBitmap>      hBitmap;        // "<name>.bmp", setBitmap: the preview

   DECLARE_PERSISTENT( GuiPreviewWin );
   void loadBitmapArray( Int32 tag );
   bool setBitmap( const char *name );
   bool onAdd();
   void onPreRender();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
};

// tag ESll, sizeof 0x2e0 (SimpleText's: no fields of its own)
// (slots 5, 7, 13 onAdd, 30 onRender, 46 wantsTabListMembership, 63 becomeFirstResponder, and 68
// appended: Responder::onMouseEnter).
class GuiListLabel : public SimpleText
{
   typedef SimpleText Parent;
  public:
   DECLARE_PERSISTENT( GuiListLabel );
   GuiListLabel();
   bool onAdd();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   bool wantsTabListMembership() { return false; }
   bool becomeFirstResponder() { return false; }
   void onMouseEnter( const Event &event );
};

// tag Gsph, sizeof 0x1cc over HelpCtrl's 0x1b4 (slots 5, 7 and
// 54 setHelpTag).  The text control is bound by the campaign and HUD builders (callers of
// setTextControl).
class GuiSPHelpCtrl : public HelpCtrl
{
   typedef HelpCtrl Parent;
  public:
   TextFormat *textCtrl;
   const char *helpText;
   Point2I     textPos;       // the text control's position when bound
   Point2I     textExt;       // and its extent

   DECLARE_PERSISTENT( GuiSPHelpCtrl );
   GuiSPHelpCtrl();
   ~GuiSPHelpCtrl();
   void setHelpTag( Int32 helpTag, float timeElapsed, bool mouseClicked = FALSE );
   void setTextControl( TextFormat *ctrl );
};

// tag Gpdc, sizeof 0x1ac (Control's: no fields of its own).
// For GuiTitleWin's dynamic_cast: its one override, onMessage, is written
// in ssTextFormat.cpp; its registration (getClass) is not, so nothing here constructs one.
class GuiPriorityDlgCtrl : public Control
{
   typedef Control Parent;
public:
   DECLARE_PERSISTENT( GuiPriorityDlgCtrl );   // tag 'Gpdc'
   DWORD onMessage( SimObject *sender, DWORD msg );
};

// tag 'Spau': the pause screen's control.
class GuiPauseCtrl : public Control
{
   typedef Control Parent;
public:
   Int32 paused;   // set by the first onPreRender that pauses

   DECLARE_PERSISTENT(GuiPauseCtrl);
   void onWake();
   void onRemove();
   void onPreRender();
};

// tag Gpsc sizeof 0x1b0 over Control's 0x1ac: no
// override but getClass and the destructor, so Control's read and render.  Its one member is the
// name the screen builders' load last showed, a StringTable entry.
class GuiPilotSummaryCtrl : public Control
{
   typedef Control Parent;
  public:
   StringTableEntry pilotName;

   void load( const char *name );

   DECLARE_PERSISTENT( GuiPilotSummaryCtrl );
   GuiPilotSummaryCtrl();
   ~GuiPilotSummaryCtrl();
};

// SimGui::GuiScanXList (tag 'Ssxl', getClass, constructor,
// destructor, sizeof 0x210 over ActiveCtrl's 0x1bc).  The scan-X list of the Omniweb screen: the campaign's scan entries up to the
// current date, each a type icon, its date and its wrapped long text, one row focused.
// Overrides: read, write, onAdd, onRender, onWake, onMouseDown,
// onMouseUp, onKeyDown.  The layout is read from the constructor (a Resource<GFXBitmap>[17] array built with
// vector_new_ldtc_) and the loader, which stores slots 1..16 of the array.
class GuiScanXList : public ActiveCtrl
{
   typedef ActiveCtrl Parent;
  public:
   Resource<GFXFont>   m_font;               // ctor 0; loader: loadByTag( 0x251df ); onRender draws the dates and the entry text with it
   Resource<GFXBitmap> m_stateBitmaps[ 17 ]; // is never loaded; slots 1..16 take the tags of the table
   Resource<GFXBitmap> m_cornerBitmap;       // loader: loadByTag( 0x2713a ), the focus frame's corner
   Int32               m_endRow;             // ctor 0; onWake: the row after the last one dated up to the current date
   Int32               m_selectedRow;        // ctor 0; indexes the scan-X entries

   DECLARE_PERSISTENT( GuiScanXList );
   GuiScanXList();
   bool onAdd();
   void loadStateBitmapSet();
   void onWake();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void drawFocusFrame( GFXSurface *sfc, RectI box );
   void onMouseDown( const Event &event );
   void onMouseUp( const Event &event );
   void onKeyDown( const Event &event );
   void scrollSelectedRowIntoView();
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );

   // the bitmap loaded for one of sixteen row tags, null for any other tag or
   // for a slot that holds no resource.  Its one caller is onRender.
   GFXBitmap *getResourceHandleForTag( Int32 tag );

   // the tag of the movie that goes with the entry type of the row the list is on
   // (m_selectedRow indexes the scan-X entries), null when there are no entries or the type has none.  Its one caller is
   // OmniwebDelegate::showScanMovie, which plays the movie.
   Int32 getActionRowResourceTag();
};

// SimGui::GuiEncyList (tag 'Secl', sizeof 0x1cc over ActiveCtrl's 0x1bc,
// getClass, constructor, destructor).  The list of the encyclopedia entries on the Omniweb screen: the same
// // control as GuiScanXList without the type icon, with a four-line frame (a separator rule near the left edge) under every entry.
// Overrides: read, write, onAdd, onRender, onWake, onMouseDown,
// onMouseUp, onKeyDown.
class GuiEncyList : public ActiveCtrl
{
   typedef ActiveCtrl Parent;
  public:
   Resource<GFXFont>   m_font;               // ctor 0; loader: loadByTag( 0x251df ); onRender draws the dates and the entry text with it
   Resource<GFXBitmap> m_cornerBitmap;       // ctor 0; loader: loadByTag( 0x2713a ), the focus frame's corner
   Int32               m_endRow;             // ctor 0; onWake: the row after the last one dated up to the current date
   Int32               m_selectedRow;        // ctor 0; indexes the encyclopedia entries

   DECLARE_PERSISTENT( GuiEncyList );
   GuiEncyList();
   bool onAdd();
   void loadPanelBitmapPair();
   void onWake();
   void onRender( GFXSurface *sfc, Point2I offset, const Box2I &updateRect );
   void drawFourBorderEdges( GFXSurface *sfc, RectI box );
   void drawFocusFrame( GFXSurface *sfc, RectI box );
   void onMouseDown( const Event &event );
   void onMouseUp( const Event &event );
   void onKeyDown( const Event &event );
   void scrollSelectedRowIntoView();
   Persistent::Base::Error read( StreamIO &sio, int version, int user );
   Persistent::Base::Error write( StreamIO &sio, int version, int user );

   //    // the event text of the selected encyclopedia entry (not a tag: an entry field), null when
   // there are no entries.
   const char *selectedEntryEventText();
};


}  // namespace SimGui

#endif
