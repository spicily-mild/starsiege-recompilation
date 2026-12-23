#ifndef _H_FEARGUIPOPUPMENU
#define _H_FEARGUIPOPUPMENU

#include <simGuiCtrl.h>
#include <simresource.h>

class GFXFont;

namespace SimGui
{
enum FLAGS
{
   MENU_STRING    = (1 << 0),
   MENU_CHECKED   = (1 << 1),
   MENU_DISABLED  = (1 << 2),
   MENU_SEPARATOR = (1 << 3),
};

class GuiPopUpMenu : public Control
{
   private :
      typedef Control Parent;

      class MenuEntry
      {
         public :
            DWORD       dwFlags;
            DWORD       dwTag;
            bool        fTargeted;
            const char *lpszText;
            Point2I     offset;
            Point2I     extent;

            MenuEntry();
            ~MenuEntry();
      };

      Resource<GFXBitmap> rsCheck;
      Resource<GFXBitmap> rsCheckHL;
      Resource<GFXBitmap> rsCheckDS;
      Resource<GFXFont>   rsFont;
      Resource<GFXFont>   rsFontHL;
      Resource<GFXFont>   rsFontDS;
      Point2I             pos;
      Point2I             ext;
      Vector<MenuEntry *> menuItems;

      bool inHitArea(const Point2I &point);

   public :
       GuiPopUpMenu();
      ~GuiPopUpMenu();

      void appendMenu(DWORD dwFlags, DWORD dwTag, LPCTSTR lpszText);
      void setPos(const Point2I &pos);

      void onMouseMove(const Event &event);
      void onMouseDragged(const Event &event);
      void onRightMouseDragged(const Event &event);
      void onMouseUp(const Event &event);
      void onRightMouseUp(const Event &event);

      void onWake();
      void onRender(GFXSurface *, Point2I, const Box2I &);

      DECLARE_PERSISTENT(GuiPopUpMenu);
};
};

#endif
