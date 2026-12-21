#ifndef _SS_PLAY_DELEGATE_H_
#define _SS_PLAY_DELEGATE_H_

// SimGui::PlayDelegate -- Starsiege's play-screen delegate (see ssPlayDelegate.cpp for how the class was
// recovered).  The declaration lives here so the code that casts to it (PlayerManager::processEvent, the
// action coordinator's EXIT_SIM arm) can compile the __DynamicCast against the original type descriptor.

#include "simGuiDelegate.h"
#include "simGuiCanvas.h"
#include "simResource.h"
#include "simAction.h"

extern bool gSSSimGuiFirstPreRender;

namespace SimGui
{

class PlayDelegate : public Delegate
{
private:
   typedef Delegate Parent;

   // m_canvas in the original object: the canvas found by name in onAdd.
   Canvas *m_canvas;

   // measured. The original tpcDtorCount is 10 and decodes as 1 + Delegate(8) +
   // Resource<SimActionMap>; both the offset and the type name are read out of the
   // original destructible-member list. Corroborated by sizeof, and the corroboration is exact
   // rather than approximate: Resource<T> is 4 bytes in BOTH images, and original 0x60 less
   // this tree's 0x5c is 4.
   //
   // Which map it holds is not established and is deliberately not guessed at.  Nothing here
   // loads it yet; the member exists so the object's shape and its destructor-call count match
   // the original class.  An action map on the play screen's delegate is what the original
   // playDelegate did with `playMap.sae`, but that file does not exist in Starsiege and the
   // resource's name has not been traced, so no load is written.
   Resource<SimActionMap> m_actionMap;

public:
   DECLARE_PERSISTENT(PlayDelegate);
   PlayDelegate();                                   // the canvas is left to onAdd
   // The Responder's two take new slots of the primary vtable in declaration order: onKeyDown first.
   void onKeyDown( const Event &event );
   DWORD onMessage( SimObject *sender, DWORD msg );          // the Responder side's: forwards to Responder::onMessage

   bool onAdd();
   void preRender();
   void onRemove();
   bool processEvent( const SimEvent *event );
   void onDialogPush( Control *oldTopGui, Control *dialogGui, Int32 message );
   Int32 onDialogPop( Control *dialogGui, Int32 message );
   void onNewContentControl( Control *oldGui, Control *newGui );
   void updateCursorAndMissionDialogs();                   // the cursor / mission-dialog refresh PlayerManager's MissionEndNotifyEvent arm calls
};

// The layout now matches, which it did not before: Delegate ends at 0x58, m_canvas takes 0x58 and
// m_actionMap 0x5c, for the original 0x60.  Per-member widths as well as the total -- a wrong-width
// member could otherwise land on the right offset and let the total come out right under -a4.

}

#endif
