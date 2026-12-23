#include <fearguiircactivetextformat.h>
#include <console.h>
#include <g_surfac.h>

#define SS_IRC_BORDER_COLOR 0xed
#define SS_IRC_BORDER_RIGHT_INSET 10
#define SS_IRC_BORDER_TOP_INSET 1
#define SS_IRC_BORDER_BOTTOM_INSET 1
#define SS_IRC_TEXT_X_INSET 4
#define SS_IRC_TEXT_Y_ADJUSTMENT 2
#define SS_IRC_BITMAP_Y_ADJUSTMENT 0   // the original code still adds it (`add [y],0`)

namespace SimGui
{

//@WRITTEN 0x004c48f4 SimGui::GuiIRCActiveTextFormat::GuiIRCActiveTextFormat
GuiIRCActiveTextFormat::GuiIRCActiveTextFormat()
{
   action[0] = '\0';
   active = true;
#if STARSIEGE_VERSION >= 1004
   mbSkipControlCodes = true;    // 1.004: IRC text is not read for control codes
#endif
}

GuiIRCActiveTextFormat::~GuiIRCActiveTextFormat()
{
}

//@WRITTEN 0x004c4960 SimGui::GuiIRCActiveTextFormat::setClickAction
void GuiIRCActiveTextFormat::setClickAction(const char *text)
{
   if (strlen(text) < sizeof(action)) strcpy(action, text); else action[0] = '\0';   // stable build: too long, no click
}

//@WRITTEN 0x004c4994 SimGui::GuiIRCActiveTextFormat::isClickable
bool GuiIRCActiveTextFormat::isClickable()
{
   return action[0] != '\0';
}

//@WRITTEN 0x004c49a8 SimGui::GuiIRCActiveTextFormat::setStateOver
void GuiIRCActiveTextFormat::setStateOver(bool over)
{
   stateOver = over;
}

//@WRITTEN 0x004c49b0 SimGui::GuiIRCActiveTextFormat::onMouseDown
void GuiIRCActiveTextFormat::onMouseDown(const Event &)
{
   if (stateOver && action[0] != '\0')
      Console->evaluate(action, false);   // stable build: not as a format
}

// Tribes' FGIRCActiveTextFormat::onRender, statement for statement: the border is a RectI temporary in the call.
//@WRITTEN 0x004c49dc SimGui::GuiIRCActiveTextFormat::onRender
void GuiIRCActiveTextFormat::onRender(GFXSurface *surface, Point2I offset, const Box2I &)
{
   GFXFont *font;

   if (mOrgTextPtr)
   {
      if (stateOver && action[0] != '\0')
      {
         surface->drawRect2d(&RectI(offset.x, offset.y + SS_IRC_BORDER_TOP_INSET,
            offset.x + extent.x - SS_IRC_BORDER_RIGHT_INSET, offset.y + extent.y - SS_IRC_BORDER_BOTTOM_INSET), SS_IRC_BORDER_COLOR);
      }

      offset.x += SS_IRC_TEXT_X_INSET;
      offset.y -= SS_IRC_TEXT_Y_ADJUSTMENT;

      char *localBuffer = strnew(mOrgTextPtr);

      Vector<msgFormat>::iterator i;
      for (i = msgLines.begin(); i != msgLines.end(); i++)
      {
         font = fontArray[i->fontType].font;

         AssertFatal(font, "what happened to the font?");

         Point2I textOffset = offset + i->offset;

         char *textPtr = localBuffer + i->startChar;
         if (i->length > 0)
         {
            char temp = textPtr[i->length];
            textPtr[i->length] = '\0';

            surface->drawText_p(font, &textOffset, textPtr);

            textPtr[i->length] = temp;
         }
      }

      delete [] localBuffer;

      for (int j = 0; j < mBitmapCount; j++)
      {
         Point2I bmpOffset = offset + mBitmaps[j].offset;
         bmpOffset.y += SS_IRC_BITMAP_Y_ADJUSTMENT;
         surface->drawBitmap2d(mBitmaps[j].bmp, &bmpOffset);
      }
   }
}
}
