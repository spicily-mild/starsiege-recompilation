#include <hudDlgChat.h>
#include <grdFile.h>
#include <ssActionCoordinator.h>
#include <ssChatFlood.h>
#include <ssPlayerRep.h>
#include <simGame.h>

namespace SimGui {

enum HudChatTags {
   HudChatLowFont = IDFNT_HUD_LOW_RES,
   HudChatHighFont = IDFNT_HUD_HIGH_RES,
   HudChatLowDimFont = IDFNT_HUD_LOW_RES_DIM,
   HudChatHighDimFont = IDFNT_HUD_HIGH_RES_DIM,
   HudChatEditMessage = IDSTR_EDIT,   // the message the edit sends
   HudChatEditBitmaps = IDPBA_HUD_TEXT_EDIT
};

enum HudChatMetrics {
   HudChatLowWidth = 280,
   HudChatLowHeight = 50,
   HudChatHighWidth = 330,
   HudChatHighHeight = 64,
   HudChatLowEditLeft = 10,
   HudChatLowEditTop = 20,
   HudChatLowEditWidth = 260,
   HudChatLowEditHeight = 24,
   HudChatHighEditLeft = 15,
   HudChatHighEditTop = 30,
   HudChatHighEditWidth = 300,
   HudChatHighEditHeight = 24,
   HudChatTextCopyLimit = 80,
   HudChatMaxLineBytes = 256,
   HudChatEnterKeyCode = 0x1c                  // DirectInput DIK_RETURN, the code GuiTextEdit keeps of its last key down
};

// The HUD text colour escapes <F1>..<F8> (the 0xF0..0xF9 range); GuiTextEdit::setColors takes four of them.
enum HudTextColor {
   HudTextColorF1 = 0xf1,
   HudTextColorF4 = 0xf4,
   HudTextColorF5 = 0xf5,
   HudTextColorF7 = 0xf7,
   HudTextColorF8 = 0xf8
};

// The implicit destructor releases the HudSimpleText resource sets and then ~Control.
//@WRITTEN 0x004cccd4 SimGui::HudDlgChat::~HudDlgChat
//@WRITTEN 0x0052a5c4 SimGui::HudDlgChat::HudDlgChat
HudDlgChat::HudDlgChat()
{
   m_edit = NULL;
   m_isInteractive = true;
   m_layoutElementId = Hud::MeterNone10;
   m_resourceSets[0].extent.set(HudChatLowWidth, HudChatLowHeight);
   m_resourceSets[0].fontTag = HudChatLowFont;
   m_layout[0].editHighlightFontTag = HudChatLowDimFont;
   m_layout[0].editPosition.set(HudChatLowEditLeft, HudChatLowEditTop);
   m_layout[0].editExtent.set(HudChatLowEditWidth, HudChatLowEditHeight);
   m_resourceSets[1].extent.set(HudChatHighWidth, HudChatHighHeight);
   m_resourceSets[1].fontTag = HudChatHighFont;
   m_layout[1].editHighlightFontTag = HudChatHighDimFont;
   m_layout[1].editPosition.set(HudChatHighEditLeft, HudChatHighEditTop);
   m_layout[1].editExtent.set(HudChatHighEditWidth, HudChatHighEditHeight);
}

//@WRITTEN 0x0052a6b0 SimGui::HudDlgChat::onAdd
bool HudDlgChat::onAdd()
{
   if (!HudSimpleText::onAdd()) return false;
   m_edit = new GuiTextEdit;
   m_edit->message = HudChatEditMessage;
   m_edit->setColors(HudTextColorF4, HudTextColorF5, HudTextColorF8, HudTextColorF7);
   manager->addObject(m_edit);
   addObject(m_edit);
   m_edit->setText("");
   m_edit->loadBitmapArray(HudChatEditBitmaps);
   m_edit->setCursorColor(HudTextColorF1);
   m_edit->setHighlightColor(HudTextColorF1);
   setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
   setPositionFraction(m_positionFraction);
   return true;
}

//@WRITTEN 0x0052a7a0 SimGui::HudDlgChat::setCanvasMeetsMinimumResolution
void HudDlgChat::setCanvasMeetsMinimumResolution(Int32 resolution)
{
   Parent::setCanvasMeetsMinimumResolution(resolution);
   if (m_edit) {
      m_edit->position = m_layout[m_canvasMeetsMinimumResolution].editPosition;
      m_edit->extent.x = m_layout[m_canvasMeetsMinimumResolution].editExtent.x;
      m_edit->setFont(m_resourceSets[m_canvasMeetsMinimumResolution].fontTag);
      m_edit->setFontHL(m_layout[m_canvasMeetsMinimumResolution].editHighlightFontTag);
   }
}

//@WRITTEN 0x0052a82c SimGui::HudDlgChat::onWake
void HudDlgChat::onWake()
{
   m_tellType = Console->getIntVariable("Tell::Type", IDSTR_TELL_ALL);
   switch (m_tellType) {
   case IDSTR_TELL_PLAYER:
      break;
   case IDSTR_TELL_TARGET:
      m_tellTarget = Console->getIntVariable("Tell::Target", 0);
      break;
   case IDSTR_TELL_TEAM:
      break;
   case IDSTR_TELL_ALL:
      break;
   default:
      break;
   }
   const char *title = SimTagDictionary::getString(manager, m_tellType);
   strncpy(m_text, title, HudChatTextCopyLimit);
   Parent::onWake();
}

// The quote loop has its own pointer: with p and q both above `this` in the allocator's table (`this` third), the
// post's `manager` is loaded before its other register arguments, as in the original; one pointer for both loops (`this`
// second) loads it last, with every register the same.
//@WRITTEN 0x0052a8a0 SimGui::HudDlgChat::onKeyDown
void HudDlgChat::onKeyDown(const Event &event)
{
   char line[HudChatMaxLineBytes];
   char *p;
   Int32 recipient;
   if (m_edit && m_edit->m_lastKeyDown == HudChatEnterKeyCode) {
      m_edit->getText(line);
      p = line;
      while (*p && isspace(*p))
         p++;
      if (*p) {
         for (char *q = p; *q; q++)
            if (*q == '"')
               *q = '\'';
         switch (m_tellType) {
         case IDSTR_TELL_PLAYER:
         case IDSTR_TELL_TARGET:
            recipient = m_tellTarget;
            break;
         case IDSTR_TELL_TEAM: {
            SimManager *local = SimGame::get()->getManager(SimGame::CLIENT);
            PlayerRep *rep = PlayerManager::get(local)->findEntryById(local->getId());
            recipient = rep->team;
            break;
         }
         case IDSTR_TELL_ALL:
            recipient = SS_CHAT_TO_ALL_TEAMS;
            break;
         }
         ActionCoordinator *coordinator = findHudObject(manager);
         if (!coordinator->checkChatFloodLimit())
            ssPostChatMessage(manager, recipient, 0, line, 0, 0.0f);
         root->onMessage(0, IDDLG_CANCEL);
         return;
      }
   }
   Parent::onKeyDown(event);
}

}
