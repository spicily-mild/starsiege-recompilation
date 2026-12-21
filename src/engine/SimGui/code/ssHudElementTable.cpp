//
// ssHudElementTable.cpp -- the HUD element table and the one function beside it (original, 100 B), a module of their own:
// its data opens the HUD's run (the 18 rows, then its string pool: ".sae .dtb .dtf", the rows' strings, "simCanvas"),
// and the HudLayout module (ssHudLayout.cpp) follows with its tag object.
//
#include <simAction.h>
#include <grdFile.h>
#include <console.h>
#include <simBase.h>
#include <simGuiCanvas.h>
#include <ssTags.h>
#include <ssHudControls.h>
#include <ssHudManager.h>

namespace SimGui
{

//---------------------------------------------------------------------------------------------
// read out of the image (tmp_hudtable: 18 rows of 0x1c).  Rows 0, 10, 11 and 17 are
// unused: tag 0 and the empty string.
const HudManager::ElementRow HudManager::ElementTable[ 18 ] =
{
   {  0, 0x00000, 1, 0.0f,  0, 0x00000, "" },
   {  1, IDHUD_GEN_RADAR, 2, 0.25f, 3, IDSTR_RADAR, "SimGui::HudMtrRadar" },
   {  2, IDHUD_AIM_RET, 0, 0.0f,  0, IDSTR_AIM_RET, "SimGui::HudMtrAimReticle" },
   {  3, IDHUD_WEAPON, 1, 0.0f,  0, IDSTR_WEAPON, "SimGui::HudMtrWeapDisplay" },
   { SS_HUD_SELECT_POPUP_ELEMENT_ID, IDHUD_SELECT, 1, 0.0f, 0, IDSTR_SELECT, "SimGui::HudMtrSelectPopUp" },
   {  5, IDHUD_SHIELD, 1, 0.0f,  0, IDSTR_SHIELD, "SimGui::HudMtrShields" },
   {  6, IDHUD_DAMAGE, 2, 0.1f,  3, IDSTR_SELF_DAMAGE, "SimGui::HudMtrDamage" },
   {  7, IDHUD_TARGET, 2, 0.1f,  3, IDSTR_TARGET_DAMAGE, "SimGui::HudMtrTarget" },
   {  8, IDHUD_SIM_PREF, 1, 0.0f,  0, IDSTR_SIM_PREFS, "SimGui::HudDlgPrefPopUp" },
   {  9, IDHUD_CHAT_RECIEVE, 1, 0.0f,  0, IDSTR_CHAT_RECIEVE, "SimGui::HudMtrChatRecieve" },
   { 10, 0x00000, 1, 0.0f,  0, 0x00000, "" },
   { 11, 0x00000, 1, 0.0f,  0, 0x00000, "" },
   { 12, IDHUD_INTERNALS, 1, 0.0f,  0, IDSTR_INTERNALS, "SimGui::HudMtrIntDamage" },
   { 13, IDHUD_TIMER1, 1, 0.0f,  0, IDSTR_TIMER1, "SimGui::HudMtrTimer" },
   { 14, IDHUD_TIMER2, 1, 0.0f,  0, IDSTR_TIMER2, "SimGui::HudMtrTimer" },
   { 15, IDHUD_TIMER3, 1, 0.0f,  0, IDSTR_TIMER3, "SimGui::HudMtrTimer" },
   { 16, IDHUD_COMMAND, 1, 0.0f,  0, IDSTR_COMMAND, "SimGui::HudMtrCommand" },
   { 17, 0x00000, 1, 0.0f,  0, 0x00000, "" },
};

}

//---------------------------------------------------------------------------------------------
// The play screen's canvas ("simCanvas", cast to SimGui::Canvas)
// is at least 600 x 380: 1 when it is, 0 when it is not or there is none.
//@WRITTEN 0x0050ad98 hudCanvasMeetsMinResolution
Int32 hudCanvasMeetsMinResolution( SimManager *manager )
{
   SimGui::Canvas *canvas = dynamic_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   if( !canvas )
      return 0;
   Point2I size = canvas->getClientSize();
   Int32 meets = 0;
   if( size.x >= 0x258 && size.y >= 0x17c )
      meets++;
   return meets;
}
