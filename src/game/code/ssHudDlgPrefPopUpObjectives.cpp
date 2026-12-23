// ssHudDlgPrefPopUpObjectives.cpp -- SimGui::HudDlgObjectives.  The original unit sits between the
// HudDlgPrefPopUp unit (ssHudDlgPrefPopUp.cpp) and ssIRCDelegate.cpp; its original object
// name is unknown, so this one is named to sort directly after ssHudDlgPrefPopUp.cpp.
#include <hudDlgObjectives.h>
#include <ssMissionBriefState.h>
#include <stringTable.h>
#include <console.h>
#include <ssTags.h>

#include <simTagDictionary.h>

namespace SimGui {

enum HudObjectivesTags {
   HudObjectivesControl = IDHUD_DLG_OBJECTIVE,
   HudObjectivesTitle = IDSTR_HUD_OBJECTIVES,
   HudObjectivesPrimaryHeading = IDSTR_PRIMARY_OBJECTIVES,
   HudObjectivesSecondaryHeading = IDSTR_SECONDARY_OBJECTIVES,
   HudObjectivesLowScrollFrames = IDPBA_HUD_SCROLL_LOW,
   HudObjectivesHighScrollFrames = IDPBA_HUD_SCROLL,
   HudObjectivesLowActiveFont = IDFNT_HUD_LOW_RES_YELLOW,
   HudObjectivesHighActiveFont = IDFNT_HUD_HIGH_RES_YELLOW
};

enum HudObjectivesMetrics {
   HudObjectivesLowMinimumHeight = 100,
   HudObjectivesLowMaximumHeight = 140,
   HudObjectivesHighMinimumHeight = 150,
   HudObjectivesHighMaximumHeight = 300,
   HudObjectivesLowWidth = 280,
   HudObjectivesHighWidth = 400,
   HudObjectivesScrollInitialHeight = 60,
   HudObjectivesContentInitialHeight = 100,
   HudObjectivesRowGap = 2
};

// The destructor is implicit: it releases m_wraps and m_texts, then the HudSimpleText resource sets, then ~Control.
//@WRITTEN 0x004ccb3c SimGui::HudDlgObjectives::~HudDlgObjectives
//@WRITTEN 0x0052ba70 SimGui::HudDlgObjectives::HudDlgObjectives
HudDlgObjectives::HudDlgObjectives()
{
   tag = HudObjectivesControl;
   m_layoutElementId = Hud::MeterNone17;
   m_isInteractive = true;
   m_textTag = HudObjectivesTitle;
   m_scroll = NULL;
   m_content = NULL;
   m_resourceSets[0].extent.set(HudObjectivesLowWidth, HudObjectivesLowMaximumHeight);
   m_resourceSets[0].fontTag = IDFNT_HUD_LOW_RES;
   m_layout[0].padding = 1;
   m_layout[0].scrollBitmapTag = HudObjectivesLowScrollFrames;
   m_layout[0].minimumHeight = HudObjectivesLowMinimumHeight;
   m_layout[0].maximumHeight = HudObjectivesLowMaximumHeight;
   m_resourceSets[1].extent.set(HudObjectivesHighWidth, HudObjectivesHighMaximumHeight);
   m_resourceSets[1].fontTag = IDFNT_HUD_HIGH_RES;
   m_layout[1].padding = 2;
   m_layout[1].scrollBitmapTag = HudObjectivesHighScrollFrames;
   m_layout[1].minimumHeight = HudObjectivesHighMinimumHeight;
   m_layout[1].maximumHeight = HudObjectivesHighMaximumHeight;
   m_visiblePrimaryCount = 0;
   m_visibleSecondaryCount = 0;
   m_objectiveCount = 0;
}

//@WRITTEN 0x0052bba0 SimGui::HudDlgObjectives::onAdd
bool HudDlgObjectives::onAdd()
{
   if (!HudSimpleText::onAdd()) return false;
   m_layout[0].activeFontTag = HudObjectivesLowActiveFont;
   m_layout[0].completedFontTag = IDFNT_HUD_LOW_RES_GRAY;
   m_layout[0].failedFontTag = IDFNT_HUD_LOW_RES_RED;
   m_layout[0].scrollPosition.set(m_layout[0].padding, titleHeight(0) + m_layout[0].padding);
   m_resourceSets[0].extent.set(HudObjectivesLowWidth, m_layout[0].minimumHeight);
   m_layout[1].activeFontTag = HudObjectivesHighActiveFont;
   m_layout[1].completedFontTag = IDFNT_HUD_HIGH_RES_GRAY;
   m_layout[1].failedFontTag = IDFNT_HUD_HIGH_RES_RED;
   m_layout[1].scrollPosition.set(m_layout[1].padding, titleHeight(1) + m_layout[1].padding);
   m_resourceSets[1].extent.set(HudObjectivesHighWidth, m_layout[0].minimumHeight);
   m_scroll = new GuiScrollCtrl;
   m_scroll->willFirstRespond = false;
   m_scroll->pbaTag = HudObjectivesHighScrollFrames;
   m_scroll->forceVScrollBar = ScrollCtrl::ScrollBarAlwaysOn;
   m_scroll->forceHScrollBar = ScrollCtrl::ScrollBarAlwaysOff;
   manager->addObject(m_scroll);
   addObject(m_scroll);
   m_content = new ActiveCtrl;
   m_content->position.set(0, 0);
   manager->addObject(m_content);
   m_scroll->addObject(m_content);
   ensureMissionBriefLoaded();
   buildHudTextBlock();
   return true;
}

// Adds one status text and one short-text wrap per objective of `objectives` and counts the ones whose status is not "Ignore".
//@WRITTEN 0x0052bd28 SimGui::HudDlgObjectives::buildHudTextBlock
void HudDlgObjectives::buildHudTextBlock()
{
   m_objectiveCount = 0;
   Int32 i;
   SimpleText *heading = new SimpleText;
   manager->addObject(heading);
   m_content->addObject(heading);
   heading->setText(SimTagDictionary::getString(HudObjectivesPrimaryHeading));
   m_texts.push_back(heading);
   for (i = 0; i < gSsPrimaryObjectives.size(); i++) {
      if (SimTagDictionary::getString(IDSTR_OBJ_IGNORE) != gSsPrimaryObjectives[i]->status)
         m_visiblePrimaryCount++;
      SimpleText *status = new SimpleText;
      GuiTextWrap *text = new GuiTextWrap;
      manager->addObject(status);
      manager->addObject(text);
      m_content->addObject(status);
      m_content->addObject(text);
      m_texts.push_back(status);
      m_wraps.push_back(text);
      text->active = false;
      text->setText(gSsPrimaryObjectives[i]->shortTxt);
      status->setText(gSsPrimaryObjectives[i]->status);
      status->alignment = SimpleText::RightJustify;
      m_objectiveCount++;
   }
   heading = new SimpleText;
   manager->addObject(heading);
   m_content->addObject(heading);
   heading->setText(SimTagDictionary::getString(HudObjectivesSecondaryHeading));
   m_texts.push_back(heading);
   for (i = 0; i < gSsSecondaryObjectives.size(); i++) {
      if (SimTagDictionary::getString(IDSTR_OBJ_IGNORE) != gSsSecondaryObjectives[i]->status)
         m_visibleSecondaryCount++;
      SimpleText *status = new SimpleText;
      GuiTextWrap *text = new GuiTextWrap;
      manager->addObject(status);
      manager->addObject(text);
      m_content->addObject(status);
      m_content->addObject(text);
      m_texts.push_back(status);
      m_wraps.push_back(text);
      text->active = false;
      text->setText(gSsSecondaryObjectives[i]->shortTxt);
      status->setText(gSsSecondaryObjectives[i]->status);
      status->alignment = SimpleText::RightJustify;
      m_objectiveCount++;
   }
   setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
   setPositionFraction(m_positionFraction);
}

// Removes and deletes every row, then builds them again from the current objective lists.
//@WRITTEN 0x0052c0b8 SimGui::HudDlgObjectives::rebuildHudTextBlock
void HudDlgObjectives::rebuildHudTextBlock()
{
   for (Int32 i = 0; i < m_texts.size(); i++) {
      m_content->removeObject(m_texts[i]);
      manager->deleteObject(m_texts[i]);
   }
   for (Int32 i = 0; i < m_wraps.size(); i++) {
      m_content->removeObject(m_wraps[i]);
      manager->deleteObject(m_wraps[i]);
   }
   m_wraps.setSize(0);
   m_texts.setSize(0);
   buildHudTextBlock();
}

//@WRITTEN 0x0052c168 SimGui::HudDlgObjectives::onRemove
void HudDlgObjectives::onRemove()
{
   m_wraps.setSize(0);
   m_texts.setSize(0);
   HudBaseCtrl::onRemove();
}

// Rebuilds the rows when the objective count changed, and re-lays them out when any status changed.
//@WRITTEN 0x0052c1b0 SimGui::HudDlgObjectives::onPreRender
void HudDlgObjectives::onPreRender()
{
   ensureMissionBriefLoaded();
   if (gSsPrimaryObjectives.size() + gSsSecondaryObjectives.size() != m_objectiveCount) {
      rebuildHudTextBlock();
      return;
   }
   Int32 t = 1;
   Int32 i;
   for (i = 0; i < gSsPrimaryObjectives.size(); i++) {
      if (stringTable.insert(m_texts[t++]->getText(), false) != gSsPrimaryObjectives[i]->status) {
         setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
         return;
      }
   }
   t++;
   for (i = 0; i < gSsSecondaryObjectives.size(); i++) {
      if (stringTable.insert(m_texts[t++]->getText(), false) != gSsSecondaryObjectives[i]->status) {
         setCanvasMeetsMinimumResolution(m_canvasMeetsMinimumResolution);
         return;
      }
   }
}

// Positions the scroll view, then lays the heading and the objective rows out inside its content, top to bottom, and sizes the window
// to fit them between its minimum and maximum height.
//@WRITTEN 0x0052c2a4 SimGui::HudDlgObjectives::setCanvasMeetsMinimumResolution
void HudDlgObjectives::setCanvasMeetsMinimumResolution(Int32 resolution)
{
   m_resourceSets[resolution].extent.y = m_layout[resolution].minimumHeight;
   if (m_scroll) {
      m_scroll->position = m_layout[resolution].scrollPosition;
      m_scroll->extent.x = m_resourceSets[resolution].extent.x - 2 * m_layout[resolution].padding;
      m_scroll->extent.y = HudObjectivesScrollInitialHeight;
      m_scroll->pbaTag = m_layout[resolution].scrollBitmapTag;
      m_scroll->loadBitmapArray();
      m_scroll->onWake();
      if (m_content) {
         m_content->extent.x = m_scroll->getScrollContentCtrl()->extent.x - 1;
         m_content->extent.y = HudObjectivesContentInitialHeight;
         Int32 t = 0;
         Int32 i;
         Point2I statusSize(m_resourceSets[resolution].font->getStrWidth(SimTagDictionary::getString(IDSTR_OBJ_COMPLETED)),
                            m_resourceSets[resolution].font->getHeight() + HudObjectivesRowGap);
         Int32 wrapWidth = m_content->extent.x - 5 * m_layout[resolution].padding - statusSize.x;
         if (m_content->size()) {
            Int32 y = m_layout[resolution].padding;
            if (m_visiblePrimaryCount) {
               m_texts[0]->position.set(m_layout[resolution].padding, y);
               m_texts[0]->extent.set(m_content->extent.x - 2 * m_layout[resolution].padding, statusSize.y);
               m_texts[0]->setFont(m_resourceSets[resolution].fontTag);
               m_texts[0]->setVisible(true);
               y += m_layout[resolution].padding + statusSize.y;
            } else {
               m_texts[0]->setVisible(false);
            }
            Int32 s = 1;
            m_visiblePrimaryCount = 0;
            for (i = 0; i < gSsPrimaryObjectives.size(); i++) {
               m_texts[s]->position.set(3 * m_layout[resolution].padding, y + 2);
               m_texts[s]->extent = statusSize;
               m_texts[s]->setText(gSsPrimaryObjectives[i]->status);
               m_texts[s]->setVisible(false);
               m_wraps[t]->setVisible(false);
               if (SimTagDictionary::getString(IDSTR_OBJ_IGNORE) == gSsPrimaryObjectives[i]->status) {
                  s++;
                  t++;
                  continue;
               }
               m_visiblePrimaryCount++;
               m_texts[s]->setVisible(true);
               m_wraps[t]->setVisible(true);
               if (SimTagDictionary::getString(IDSTR_OBJ_COMPLETED) == gSsPrimaryObjectives[i]->status)
                  m_texts[s]->setFont(m_layout[resolution].completedFontTag);
               else if (SimTagDictionary::getString(IDSTR_OBJ_FAILED) == gSsPrimaryObjectives[i]->status)
                  m_texts[s]->setFont(m_layout[resolution].failedFontTag);
               else
                  m_texts[s]->setFont(m_layout[resolution].activeFontTag);
               m_wraps[t]->position.set(m_layout[resolution].padding * 3 * 2 + statusSize.x, y);
               m_wraps[t]->extent.x = wrapWidth;
               m_wraps[t]->setFont(m_resourceSets[resolution].fontTag);
               y += m_wraps[t]->getMinYExtent() + m_layout[resolution].padding;
               s++;
               t++;
            }
            if (m_visibleSecondaryCount) {
               m_texts[s]->position.set(m_layout[resolution].padding, y);
               m_texts[s]->extent.set(m_content->extent.x - 2 * m_layout[resolution].padding, statusSize.y);
               m_texts[s]->setFont(m_resourceSets[resolution].fontTag);
               m_texts[s]->setVisible(true);
               y += m_layout[resolution].padding + statusSize.y;
            } else {
               m_texts[s]->setVisible(false);
            }
            s++;
            m_visibleSecondaryCount = 0;
            for (i = 0; i < gSsSecondaryObjectives.size(); i++) {
               m_texts[s]->position.set(3 * m_layout[resolution].padding, y + 2);
               m_texts[s]->extent = statusSize;
               m_texts[s]->setText(gSsSecondaryObjectives[i]->status);
               m_texts[s]->setVisible(false);
               m_wraps[t]->setVisible(false);
               if (SimTagDictionary::getString(IDSTR_OBJ_IGNORE) == gSsSecondaryObjectives[i]->status) {
                  s++;
                  t++;
                  continue;
               }
               m_visibleSecondaryCount++;
               m_texts[s]->setVisible(true);
               m_wraps[t]->setVisible(true);
               if (SimTagDictionary::getString(IDSTR_OBJ_COMPLETED) == gSsSecondaryObjectives[i]->status)
                  m_texts[s]->setFont(m_layout[resolution].completedFontTag);
               else if (SimTagDictionary::getString(IDSTR_OBJ_FAILED) == gSsSecondaryObjectives[i]->status)
                  m_texts[s]->setFont(m_layout[resolution].failedFontTag);
               else
                  m_texts[s]->setFont(m_layout[resolution].activeFontTag);
               m_wraps[t]->position.set(m_layout[resolution].padding * 3 * 2 + statusSize.x, y);
               m_wraps[t]->extent.x = wrapWidth;
               m_wraps[t]->setFont(m_resourceSets[resolution].fontTag);
               y += m_wraps[t]->getMinYExtent() + m_layout[resolution].padding;
               s++;
               t++;
            }
            m_content->extent.y = y;
            y += titleHeight(resolution) + 2 * m_layout[resolution].padding + 2;
            if (m_resourceSets[resolution].extent.y < y)
               m_resourceSets[resolution].extent.y = y;
            if (m_resourceSets[resolution].extent.y > m_layout[resolution].maximumHeight)
               m_resourceSets[resolution].extent.y = m_layout[resolution].maximumHeight;
            m_scroll->extent.y = m_resourceSets[resolution].extent.y - 2 * m_layout[resolution].padding - titleHeight(resolution);
         }
      }
      m_scroll->onWake();
   }
   HudTitleWin::setCanvasMeetsMinimumResolution(resolution);
}

} // namespace SimGui
