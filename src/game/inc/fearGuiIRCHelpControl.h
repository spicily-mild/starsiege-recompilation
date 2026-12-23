#ifndef _H_FEARGUIIRCHELPCONTROL
#define _H_FEARGUIIRCHELPCONTROL

#include <simGuiHelpCtrl.h>
#include <simGuiTextFormat.h>

namespace SimGui
{
class GuiIRCHelpCtrl : public HelpCtrl
{
   private :
      typedef HelpCtrl Parent;

      Resource<GFXFont>   rsFont;
      TextFormat  format;
      const char         *lpszHelpText;

   public :
       GuiIRCHelpCtrl();
      ~GuiIRCHelpCtrl();

      void setHelpText(const char *lpszText, float timeElapsed, bool mouseClicked = FALSE);
      void render(GFXSurface *);

      DECLARE_PERSISTENT(GuiIRCHelpCtrl);   // tag 'Sihc' (static init), registered in simGuiPersTags.cpp
};
};

#endif
