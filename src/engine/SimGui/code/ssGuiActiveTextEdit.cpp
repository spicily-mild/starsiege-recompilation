#include "ssGuiIRCDialogs.h"

namespace SimGui
{
// GuiTextEdit's constructor, no list, the timer, nothing filtered yet.
//@WRITTEN 0x004bfb00 SimGui::GuiActiveTextEdit::GuiActiveTextEdit
GuiActiveTextEdit::GuiActiveTextEdit()
 : m_list( 0 ), m_listShown( false )
{
}

// Nothing of its own: GuiTextEdit's two resources, SimpleText's three fonts and Control's go.
//@WRITTEN 0x004bfb38 SimGui::GuiActiveTextEdit::~GuiActiveTextEdit
GuiActiveTextEdit::~GuiActiveTextEdit()
{
}


//@WRITTEN 0x004bfc00 SimGui::GuiActiveTextEdit::onWake
void GuiActiveTextEdit::onWake()
{
   m_timer.reset();
}


//@WRITTEN 0x004bfc0c SimGui::GuiActiveTextEdit::associateList
void GuiActiveTextEdit::associateList( GuiIRCChannelFancyList *list )
{
   m_list = list;
}

// Half a second after the last key, once, the list is told to show the channels that match the text.
//@WRITTEN 0x004bfc14 SimGui::GuiActiveTextEdit::onPreRender
void GuiActiveTextEdit::onPreRender()
{
   if( m_timer.getElapsed() >= 0.5f && !m_listShown && m_list )
   {
      m_listShown = true;
      m_list->showMatches( text );
   }
}

// Every key restarts the wait and then goes to GuiTextEdit's.
//@WRITTEN 0x004bfc60 SimGui::GuiActiveTextEdit::onKeyDown
void GuiActiveTextEdit::onKeyDown( const Event &event )
{
   m_timer.reset();
   m_listShown = false;
   Parent::onKeyDown( event );
}
}
