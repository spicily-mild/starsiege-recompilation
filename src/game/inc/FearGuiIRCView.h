
#ifndef _H_FEARGUIIRCVIEW
#define _H_FEARGUIIRCVIEW

#include <ircclient.h>
#include <simguiactivectrl.h>
#include <fearguiircactivetextformat.h>

namespace SimGui
{
class GuiIRCView : public ActiveCtrl
{
   private :
      typedef ActiveCtrl Parent;

      class Message
      {
         public :
            Message                *next;
            GuiIRCActiveTextFormat *msg;

            Message();
            ~Message();
      };

      IRCClient                *objIRCClient;       // manager object id 0x2e
      Int32                     iMouseTag;         // the cursor over a clickable message
      bool                      fEnabled;
      FIFO<Message>             messages;          // .0x1d3

      void parseEmbeddedCmds(GuiIRCActiveTextFormat *, const char *);

   public :
       GuiIRCView();
      ~GuiIRCView();

      Int32 getMouseCursorTag();
      void  onMouseMove(const Event &event);
      void  onMouseDown(const Event &event);
      void  onMouseLeave(const Event &event);
      void  onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect);
      void  addMessage(const char *lpszMsg);

      void  onWake();
      void  onRemove();
      void  clear();
      void  enable(bool);

      DECLARE_PERSISTENT(GuiIRCView);
};
};

#endif
