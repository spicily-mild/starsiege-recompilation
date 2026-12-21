#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <hudDlgPrefPopUp.h>
#include <ssHudButton.h>
#include <fearGuiSlider.h>
#include <ssShellControls.h>
#include <console.h>
#include <FearPlayerPSC.h>
#include <ssCampaignSquadState.h>
#include <ssActionCoordinator.h>
#include <ssCpuPreferences.h>


namespace SimGui {

void createActionMaps();

enum HudPrefsTags {
   HudPrefsControl = IDHUD_SIM_PREF,
   HudPrefsTitle = IDSTR_SIM_PREFS,
   HudPrefsKeymapLabel = IDSTR_INPUT_CONFIG_COLON,
   HudPrefsKeymapCombo = IDSTR_INPUT_CONFIG,
   HudPrefsModifyInputButton = IDSTR_EDIT,
   HudPrefsInputConfigGui = IDGUI_INPUT_CONFIG,
   HudPrefsDefaultKeymap = IDADN_DEFAULT_KEY_MAP,
   HudPrefsLowScrollFrames = IDPBA_HUD_SCROLL_LOW,
   HudPrefsHighScrollFrames = IDPBA_HUD_SCROLL,
   HudPrefsSliderFrames = IDPBA_HUD_SLIDER,
   HudPrefsSliderTickColor = 0xf5,
   HudPrefsAudio2DLabel = IDSTR_2D_AUDIO_VOLUME,
   HudPrefsAudio3DLabel = IDSTR_3D_AUDIO_VOLUME,
   HudPrefsAudioCDLabel = IDSTR_CD_AUDIO_VOLUME,
   HudPrefsGammaLabel = IDSTR_PREF_GAMMA,
   HudPrefsSceneryDetailLabel = IDSTR_PREF_SCENERY_DETAIL,
   HudPrefsVehicleDetailLabel = IDSTR_PREF_VEHICLE_DETAIL,
   HudPrefsEffectsDetailLabel = IDSTR_PREF_FX_DETAIL,
   HudPrefsAutoDetailLabel = IDSTR_PREF_AUTO_DETAIL
};

// The slider rows are gSsPreferenceSliders, a table of that module.

//@WRITTEN 0x0052ad68 SimGui::HudDlgPrefPopUp::HudDlgPrefPopUp
HudDlgPrefPopUp::HudDlgPrefPopUp()
{
   tag = HudPrefsControl;
   m_layoutElementId = Hud::MeterDlgPrefPopUp;
   m_isInteractive = true;
   m_textTag = HudPrefsTitle;
   m_scroll = NULL;
   m_content = NULL;
   m_resourceSets[0].extent.set(160, 140);
   m_resourceSets[0].fontTag = IDFNT_HUD_LOW_RES;
   m_layout[0].padding = 1;
   m_layout[0].scrollBitmapTag = HudPrefsLowScrollFrames;
   m_layout[0].buttonWidth = 30;
   m_layout[0].sliderHeight = 24;
   m_layout[0].labelHeight = 8;
   m_layout[0].buttonHeight = 21;
   m_layout[0].comboTextDelta = 5;
   m_layout[0].buttonTextDelta = -1;
   m_resourceSets[1].extent.set(280, 250);
   m_resourceSets[1].fontTag = IDFNT_HUD_HIGH_RES;
   m_layout[1].padding = 2;
   m_layout[1].scrollBitmapTag = HudPrefsHighScrollFrames;
   m_layout[1].buttonWidth = 80;
   m_layout[1].sliderHeight = 24;
   m_layout[1].labelHeight = 11;
   m_layout[1].buttonHeight = 21;
   m_layout[1].comboTextDelta = 3;
   m_layout[1].buttonTextDelta = -2;
}

//@WRITTEN 0x0052aeb0 SimGui::HudDlgPrefPopUp::onAdd
bool HudDlgPrefPopUp::onAdd()
{
   if (!HudSimpleText::onAdd()) return false;
   m_layout[0].scrollPosition.set(m_layout[0].padding, titleHeight(0) + m_layout[0].padding);
   m_layout[0].scrollExtent.set(m_resourceSets[0].extent.x - 2 * m_layout[0].padding,
                                m_resourceSets[0].extent.y - titleHeight(0) - 2 * m_layout[0].padding);
   m_layout[1].scrollPosition.set(m_layout[1].padding, titleHeight(1) + m_layout[1].padding);
   m_layout[1].scrollExtent.set(m_resourceSets[1].extent.x - 2 * m_layout[1].padding,
                                m_resourceSets[1].extent.y - titleHeight(1) - 2 * m_layout[1].padding);
   if (Console->getBoolVariable("$Gui::NoAutoCreate", false)) {
      setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
      setPositionFraction(m_positionFraction);
      return true;
   }
   {
      m_scroll = new GuiScrollCtrl;
      m_scroll->willFirstRespond = true;
      m_scroll->pbaTag = HudPrefsHighScrollFrames;
      m_scroll->forceVScrollBar = ScrollCtrl::ScrollBarAlwaysOn;
      m_scroll->forceHScrollBar = ScrollCtrl::ScrollBarAlwaysOff;
      manager->addObject(m_scroll);
      addObject(m_scroll);
      m_content = new ActiveCtrl;
      manager->addObject(m_content);
      m_scroll->addObject(m_content);
      SimpleText *label = new SimpleText;
      manager->addObject(label);
      m_content->addObject(label);
      label->setText(SimTagDictionary::getString(HudPrefsKeymapLabel));
      HudComboBox *combo = new HudComboBox;
      manager->addObject(combo);
      m_content->addObject(combo);
      combo->setTag(HudPrefsKeymapCombo);
      combo->message = HudPrefsKeymapCombo;
      HudButton *button = new HudButton;
      manager->addObject(button);
      m_content->addObject(button);
      button->setTag(HudPrefsModifyInputButton);
      button->message = HudPrefsModifyInputButton;
      button->setText(SimTagDictionary::getString(HudPrefsModifyInputButton));
      for (int j = 0; j < 8; ++j) {
         label = new SimpleText;
         GuiSlider *slider = new GuiSlider;
         manager->addObject(label);
         manager->addObject(slider);
         m_content->addObject(label);
         m_content->addObject(slider);
         slider->reloadFramesFromTag(HudPrefsSliderFrames);
         slider->bindSliderToPreference(gSsPreferenceSliders[j].minimum, gSsPreferenceSliders[j].initial,
                                        gSsPreferenceSliders[j].maximum, gSsPreferenceSliders[j].variable);
         slider->m_tickColor = HudPrefsSliderTickColor;
         label->setText(SimTagDictionary::getString(gSsPreferenceSliders[j].label));
      }
   }
   setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
   setPositionFraction(m_positionFraction);
   return true;
}

//@WRITTEN 0x0052b25c SimGui::HudDlgPrefPopUp::onWake
void HudDlgPrefPopUp::onWake()
{
   Parent::onWake();
   populateKeyMapList();
}

//@WRITTEN 0x0052b270 SimGui::HudDlgPrefPopUp::onMessage
DWORD HudDlgPrefPopUp::onMessage(SimObject *sender, DWORD message)
{
   switch (message) {
   case HudPrefsKeymapCombo: {
      createActionMaps();
      HudComboBox *combo = (HudComboBox *)findControlWithTag(HudPrefsKeymapCombo);
      GuiTextList *list = combo->getContentTextList();
      const char *selection = list->getSelectedText();
      if (selection && *selection) {
         Console->setVariable("$client::InputConfig", list->getSelectedText());
         Console->evaluate("exec(strcat(\"keymaps\\\\\", $client::InputConfig));", true);
      }
      findHudObject(manager)->mapDefaultBindings();
      return message;
   }
   case HudPrefsModifyInputButton: {
      bool playback = ((PlayerPacketStreamClient *)manager->findObject(PlayerPSCId))->ssIsPlaybackView();
      if (playback)
         return message;
      Console->setBoolVariable("$Gui::InputConfigFromSim", true);
      Console->evaluate("GoToShellRes();", false);
      if (gCampaignRoster.saveGameLoaded)
         Console->setBoolVariable("$Gui::DoNotLosePause", true);
      Console->setVariable("$Gui::ModifyInputConfig", Console->getVariable("$client::InputConfig"));
      root->onMessage(NULL, HudPrefsInputConfigGui);
      return message;
   }
   }
   return Responder::onMessage(sender, message);
}

//@WRITTEN 0x0052b3b4 SimGui::HudDlgPrefPopUp::onRemove
void HudDlgPrefPopUp::onRemove()
{
   findHudObject(manager)->mapDefaultBindings();
   Console->evaluate("saveDefaultPrefs();", false);
   Console->evaluate("export(\"$client::*\",\"playerPrefs.cs\");", false);
   HudBaseCtrl::onRemove();
}

//@WRITTEN 0x0052b3f8 SimGui::HudDlgPrefPopUp::setCanvasMeetsMinimumResolution
void HudDlgPrefPopUp::setCanvasMeetsMinimumResolution(Int32 resolution)
{
   Parent::setCanvasMeetsMinimumResolution(resolution);
   if (m_scroll) {
      m_scroll->extent = m_layout[m_canvasMeetsMinimumResolution].scrollExtent;
      m_scroll->position = m_layout[m_canvasMeetsMinimumResolution].scrollPosition;
      m_scroll->pbaTag = m_layout[m_canvasMeetsMinimumResolution].scrollBitmapTag;
      m_scroll->loadBitmapArray();
      m_scroll->onWake();
      if (m_content) {
         m_content->position.set(0, 0);
         m_content->extent.x = m_scroll->getScrollContentCtrl()->extent.x - 1;
         m_content->extent.y = 100;
         m_content->vLineScroll = m_layout[m_canvasMeetsMinimumResolution].sliderHeight + m_layout[m_canvasMeetsMinimumResolution].padding;
         if (m_content->size()) {
            Int32 y = m_layout[m_canvasMeetsMinimumResolution].padding;
            for (SimSet::iterator it = m_content->begin(); it < m_content->end(); ++it) {
               GuiSlider *slider = dynamic_cast<GuiSlider *>(*it);
               if (slider) {
                  slider->position.set(m_layout[m_canvasMeetsMinimumResolution].padding, y);
                  slider->extent.set(m_content->extent.x - 2 * m_layout[m_canvasMeetsMinimumResolution].padding, m_layout[m_canvasMeetsMinimumResolution].sliderHeight);
                  y += m_layout[m_canvasMeetsMinimumResolution].sliderHeight + m_layout[m_canvasMeetsMinimumResolution].padding;
               } else {
                  HudComboBox *combo = dynamic_cast<HudComboBox *>(*it);
                  if (combo) {
                     combo->position.set(m_layout[m_canvasMeetsMinimumResolution].padding, y);
                     combo->extent.set(m_content->extent.x - 3 * m_layout[m_canvasMeetsMinimumResolution].padding - m_layout[m_canvasMeetsMinimumResolution].buttonWidth, m_layout[m_canvasMeetsMinimumResolution].buttonHeight);
                     combo->setFont(m_canvasMeetsMinimumResolution == 1 ? IDFNT_HUD_HIGH_RES : IDFNT_HUD_LOW_RES);
                     combo->setFontHL(m_canvasMeetsMinimumResolution == 1 ? IDFNT_HUD_HIGH_RES : IDFNT_HUD_LOW_RES);
                     combo->setTextVDelta(m_layout[m_canvasMeetsMinimumResolution].comboTextDelta);
                  } else {
                     HudButton *button = dynamic_cast<HudButton *>(*it);
                     if (button) {
                        button->position.set(m_content->extent.x - m_layout[m_canvasMeetsMinimumResolution].buttonWidth - m_layout[m_canvasMeetsMinimumResolution].padding, y);
                        button->extent.set(m_layout[m_canvasMeetsMinimumResolution].buttonWidth, m_layout[m_canvasMeetsMinimumResolution].buttonHeight);
                        button->setFont(m_canvasMeetsMinimumResolution == 1 ? IDFNT_HUD_HIGH_RES : IDFNT_HUD_LOW_RES);
                        button->setFontHL(m_canvasMeetsMinimumResolution == 1 ? IDFNT_HUD_HIGH_RES : IDFNT_HUD_LOW_RES);
                        button->setTextVDelta(m_layout[m_canvasMeetsMinimumResolution].buttonTextDelta);
                        y += m_layout[m_canvasMeetsMinimumResolution].sliderHeight + m_layout[m_canvasMeetsMinimumResolution].padding;
                     } else {
                        SimpleText *label = dynamic_cast<SimpleText *>(*it);
                        if (label) {
                           label->setFont(m_canvasMeetsMinimumResolution == 1 ? IDFNT_HUD_HIGH_RES : IDFNT_HUD_LOW_RES);
                           label->position.set(m_layout[m_canvasMeetsMinimumResolution].padding, y);
                           label->extent.set(m_content->extent.x - 2 * m_layout[m_canvasMeetsMinimumResolution].padding, m_layout[m_canvasMeetsMinimumResolution].labelHeight);
                           y += m_layout[m_canvasMeetsMinimumResolution].labelHeight + m_layout[m_canvasMeetsMinimumResolution].padding;
                        }
                     }
                  }
               }
            }
            m_content->extent.y = y;
         }
      }
      m_scroll->onWake();
   }
}

//@WRITTEN 0x0052b970 SimGui::HudDlgPrefPopUp::populateKeyMapList
void HudDlgPrefPopUp::populateKeyMapList()
{
   HudComboBox *combo = (HudComboBox *)findControlWithTag(HudPrefsKeymapCombo);
   GuiTextList *list = combo->getContentTextList();
   WIN32_FIND_DATAA found;
   HANDLE handle = FindFirstFileA("KeyMaps\\*.cs", &found);
   if (handle != INVALID_HANDLE_VALUE) {
      do {
         if (found.cFileName[0] != '_') list->addEntryBack(found.cFileName);
      } while (FindNextFileA(handle, &found));
   }
   const char *name = Console->getVariable("$client::InputConfig");
   Int32 selected = list->findEntry((name && *name) ? name : SimTagDictionary::getString(HudPrefsDefaultKeymap));
   if (selected < 0) selected = 0;
   list->setSelectedIndex(selected);
   combo->updateTextFromListSelection();
}

} // namespace SimGui
