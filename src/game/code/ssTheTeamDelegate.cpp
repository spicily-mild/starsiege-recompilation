//
// ssTheTeamDelegate.cpp -- SimGui::TheTeamDelegate, the delegate of TheTeam.gui (the credits screen with the team's photographs).
// RTTI, base Delegate, persistent tag 'DGtt' (registered in ssDelegateRegistrations.cpp).
//
// Layout: Delegate ends at 0x58; the canvas, the vector of picture names and the index of the picture shown.
// The constructor (inline in the creation function) and the destructor are the compiler's.
//
// Entering the screen collects every teamPic*.bmp resource, interns the names, and starts at a random picture.  The two arrow buttons step
// the index forward or back around the list.
//
#include <grdFile.h>
#include "theTeamDelegate.h"
#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simGuiCtrl.h"
#include "guiBitmapCtrl.h"
#include "resManager.h"
#include "simResource.h"
#include "stringTable.h"
#include <windows.h>

#define THETEAM_CANVAS_NAME "simCanvas"
#define THETEAM_PICTURE_PATTERN "teamPic*.bmp"
#define THETEAM_PICTURE_LIMIT 0x100                // the most pictures the search returns

namespace SimGui
{

// The arrow buttons: forward and back step the index around the list and show that picture.  Everything goes on to the base class.
//@WRITTEN 0x0054d284 SimGui::TheTeamDelegate::onMessage
DWORD TheTeamDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case MsgNextPicture:
         m_index++;
         if( m_index >= m_pictures.size() )
            m_index = 0;
         advanceTeamPictureFrame();
         break;
      case MsgPreviousPicture:
         m_index--;
         if( m_index < 0 )
            m_index = m_pictures.size() - 1;
         advanceTeamPictureFrame();
         break;
   }
   return Parent::onMessage( sender, msg );
}

//@WRITTEN 0x0054d2e0 SimGui::TheTeamDelegate::onAdd
bool TheTeamDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   m_canvas = static_cast<Canvas *>( manager->findObject( THETEAM_CANVAS_NAME ) );
   m_index = 0;
   return true;
}

// Entering the screen: every teamPic*.bmp the resource manager knows is interned and listed, and a random one is shown first.
//@WRITTEN 0x0054d320 SimGui::TheTeamDelegate::onNewContentControl
void TheTeamDelegate::onNewContentControl( Control *, Control * )
{
   FindMatch match( THETEAM_PICTURE_PATTERN, THETEAM_PICTURE_LIMIT );
   ResourceManager *resources = SimResource::get( manager );
   resources->findMatches( &match );
   for( Int32 i = 0; i < match.numMatches(); i++ )
      m_pictures.push_back( stringTable.insert( match.matchList[ i ] ) );
   m_index = GetTickCount() % m_pictures.size();
   advanceTeamPictureFrame();
}

// Loads the picture at the index into the screen's bitmap control.  An index past the end starts over at the first picture.
//@WRITTEN 0x0054d3c8 SimGui::TheTeamDelegate::advanceTeamPictureFrame
void TheTeamDelegate::advanceTeamPictureFrame()
{
   GuiBitmapCtrl *picture = dynamic_cast<GuiBitmapCtrl *>( m_canvas->getContentControl()->findControlWithTag( TagPicture ) );
   if( m_index >= m_pictures.size() )
      m_index = 0;
   picture->load( m_pictures[ m_index ] );
}

} // namespace SimGui

// The persistent tag of this delegate is registered in ssDelegateRegistrations.cpp, as the original game does.

