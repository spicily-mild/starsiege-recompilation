#include <ircclient.h>
#include <fearguiircview.h>
#include <ssTags.h>
#include <ssHudResources.h>
#include <fearguiircactivetextformat.h>
#include <console.h>

#define SS_IRC_VIEW_EMPTY_HEIGHT 5
#define SS_IRC_VIEW_WRAP_RIGHT_MARGIN 15
#define SS_IRC_VIEW_ROW_SPACING 2
#define SS_IRC_VIEW_TEXT_LEFT_INSET 2
#define SS_IRC_VIEW_SCRIPT_BUFFER_CAPACITY 512

#define SIMGUI_TEXT_FORMAT_FONT_SET_COUNT 4
#define SIMGUI_TEXT_FORMAT_FONT_SLOTS_PER_SET 7

namespace SimGui
{
static Int32 textFormatFontSets[SIMGUI_TEXT_FORMAT_FONT_SET_COUNT][SIMGUI_TEXT_FORMAT_FONT_SLOTS_PER_SET] =
{
   { IDFNT_LUCIDA_7_3, IDFNT_LUCIDA_7_2, IDFNT_LUCIDA_7_1,
     IDFNT_LUCIDA_7_4, IDFNT_LUCIDA_7_5, IDFNT_LUCIDA_7_6,
     IDFNT_LUCIDA_7_3I },
   { IDFNT_LUCIDA_9_3, IDFNT_LUCIDA_9_2, IDFNT_LUCIDA_9_1,
     IDFNT_LUCIDA_9_4, IDFNT_LUCIDA_9_5, IDFNT_LUCIDA_9_6,
     IDFNT_LUCIDA_9_3I },
   { IDFNT_HUD_HIGH_RES, IDFNT_HUD_HIGH_RES_BLUE,
     IDFNT_HUD_HIGH_RES_PURPLE, IDFNT_HUD_HIGH_RES_DIM,
     IDFNT_HUD_HIGH_RES_GRAY, IDFNT_HUD_HIGH_RES_RED,
     IDFNT_HUD_HIGH_RES_I },
   { IDFNT_HUD_LOW_RES, IDFNT_HUD_LOW_RES_BLUE,
     IDFNT_HUD_LOW_RES_PURPLE, IDFNT_HUD_LOW_RES_DIM,
     IDFNT_HUD_LOW_RES_GRAY, IDFNT_HUD_LOW_RES_RED,
     IDFNT_HUD_LOW_RES_I }
};

//@WRITTEN 0x004c6048 SimGui::GuiIRCView::GuiIRCView
GuiIRCView::GuiIRCView()
: iMouseTag(0), fEnabled(true)
{
   active = true;
}

//@WRITTEN 0x004c608c SimGui::GuiIRCView::~GuiIRCView
GuiIRCView::~GuiIRCView()
{
}

//@WRITTEN 0x004c60c0 SimGui::GuiIRCView::getMouseCursorTag
Int32 GuiIRCView::getMouseCursorTag()
{
   return iMouseTag;
}

//@WRITTEN 0x004c60c8 SimGui::GuiIRCView::onMouseMove
void GuiIRCView::onMouseMove(const Event &event)
{
   Point2I loc_extent;
   Point2I loc_offset = getPosition();
   Point2I mouse = globalToLocalCoord(event.ptMouse);

   if (inHitArea(mouse))
   {
      iMouseTag    = 0;
      loc_offset.y = 0;

      for (const Message *current = messages.getHead();
           current; current = current->next)
      {
         loc_extent    = current->msg->getExtent();
         loc_extent.y -= SS_IRC_VIEW_ROW_SPACING;

         if (mouse.x >= loc_offset.x && mouse.y >= loc_offset.y &&
             mouse.x <= loc_offset.x + loc_extent.x && mouse.y <= loc_offset.y + loc_extent.y)
         {
            current->msg->setStateOver(true);

            if (current->msg->isClickable())
            {
               iMouseTag = IDCUR_HAND;
            }
            setHelpText(current->msg->getHelpText(0.0f));
         }
         else
         {
            current->msg->setStateOver(false);
         }

         loc_offset.y += loc_extent.y;
      }
   }
}

//@WRITTEN 0x004c61c8 SimGui::GuiIRCView::onMouseDown
void GuiIRCView::onMouseDown(const Event &event)
{
   Point2I loc_extent;
   Point2I loc_offset = getPosition();
   Point2I mouse = globalToLocalCoord(event.ptMouse);
   loc_offset.y = 0;

   if (inHitArea(mouse))
   {
      for (const Message *current = messages.getHead();
           current; current = current->next)
      {
         loc_extent    = current->msg->getExtent();
         loc_extent.y -= SS_IRC_VIEW_ROW_SPACING;

         // Can only MouseDown on one format ctrl
         if (mouse.x >= loc_offset.x && mouse.y >= loc_offset.y &&
             mouse.x <= loc_offset.x + loc_extent.x && mouse.y <= loc_offset.y + loc_extent.y)
         {
            current->msg->onMouseDown(event);
            break;
         }

         loc_offset.y += loc_extent.y;
      }
   }
}

//@WRITTEN 0x004c6288 SimGui::GuiIRCView::onMouseLeave
void GuiIRCView::onMouseLeave(const Event &)
{
   for (const Message *current = messages.getHead();
        current; current = current->next)
   {
      current->msg->setStateOver(false);
   }
}

//@WRITTEN 0x004c62a8 SimGui::GuiIRCView::enable
void GuiIRCView::enable(bool fEnable)
{
   fEnabled = fEnable;
}
static bool ircTextSafe(const char *p) { if (strlen(p) > 200) return false; for (; *p; p++) if (*p == '"' || *p == '\\' || (unsigned char) *p < ' ') return false; return true; }   // stable build: text of another person that goes inside a script string and a 256-byte field
//@WRITTEN 0x004c62b0 SimGui::GuiIRCView::parseEmbeddedCmds
void GuiIRCView::parseEmbeddedCmds(GuiIRCActiveTextFormat *msg, const char *lpszMsg)
{
   int   iDots;
   char  szBuf[SS_IRC_VIEW_SCRIPT_BUFFER_CAPACITY];
   bool  passwordAllowed, passwordRequired;
   char *lpszStart, *lpszEnd, *lpszTok, *lpszTmp, *lpszPort;
   char *lpszDup = strupr(strnew(lpszMsg));

   // Hypertext embedded commands
   if ((lpszStart = strstr(lpszDup, lpszTok = "HTTP://")) != NULL ||
       (lpszStart = strstr(lpszDup, lpszTok = "WWW."))    != NULL)
   {
      lpszEnd = lpszStart;

      while (*lpszEnd != ' ' && *lpszEnd != '\t' && *lpszEnd != '\0')
      {
         lpszEnd ++;
      }

      // Make sure there's more than the prefix on the line
      if ((lpszStart + strlen(lpszTok)) != lpszEnd)
      {

         // Get original format of string
         strcpy(lpszDup, lpszMsg);

         // Truncate at end of hypertext
         *lpszEnd = '\0'; if (!ircTextSafe(lpszStart)) { delete [] lpszDup; return; }   // stable build

         //if there is no "http://" prior to "www." insert it...
         if (strnicmp(lpszStart, "http://", 7))
         {
            sprintf(szBuf, "HTMLOpenAndGoWin(simCanvas, \"http://%s\");", lpszStart);
            msg->setClickAction(szBuf);
            sprintf(szBuf, "Click to go to http://%s", lpszStart);
         }
         else
         {
            sprintf(szBuf, "HTMLOpenAndGoWin(simCanvas, \"%s\");", lpszStart);
            msg->setClickAction(szBuf);
            sprintf(szBuf, "Click to go to %s", lpszStart);
         }
         msg->setHelpText(szBuf);
      }
   }

   // Join-server embedded commands
   else if ((lpszStart = strstr(lpszDup, lpszTok = "[IP:")) != NULL)
   {
      // Skip label
      lpszStart += strlen(lpszTok);
      lpszEnd    = lpszStart;

      // Seek end delimiter
      while (*lpszEnd != ']' && *lpszEnd != '\0' && *lpszEnd != ' ' && *lpszEnd != '\t')
      {
         lpszEnd ++;
      }

      // Make sure there's more than the delimiters, and that the delimiters
      // are correct
      if (lpszStart != lpszEnd && *lpszEnd == ']')
      {
         // First validate the IP address
         for (iDots = 0, lpszTok = lpszStart; lpszTok < lpszEnd; lpszTok ++, iDots ++)
         {
            lpszTmp = lpszTok;

            // Find the next dot
            if ((lpszTok = strchr(lpszTok, '.')) != NULL)
            {
               *lpszTok = '\0';

               // Check to be sure that this is a valid sub-IP
               if (atoi(lpszTmp) || *lpszTmp == '0')
               {
                  continue;
               }

               // If this was an invalid sub-IP, whole IP is invalid
               iDots = 0;
            }
            break;
         }

         // If we have three dots, IP is valid, now check port
         if (iDots == 3)
         {
            // Get rid of interim NULs
            strcpy(lpszDup, lpszMsg);

            // Terminate string at token and find port delimiter
            *lpszEnd = '\0'; if (!ircTextSafe(lpszStart)) { delete [] lpszDup; return; }   // stable build

            // See if a port was specified
            if ((lpszPort = strchr(lpszStart, ':')) != NULL)
            {
               *(lpszPort ++) = '\0';

               // Check for 'password may be required' boolean
               if ((lpszTok = strchr(lpszPort, ':')) != NULL)
               {
                  *(lpszTok ++) = '\0';

                  // Make sure port is valid
                  if (atoi(lpszPort))
                  {
                     passwordAllowed = (*lpszTok == '1');
                     // Make sure this isn't the end of the string ...
                     if (*lpszTok != '\0')
                     {
                        // And check for the 'password is required' boolean
                        if (*(++ lpszTok) != '\0')
                        {
                           passwordRequired = (*lpszTok == '1');
                           sprintf(szBuf, "Click to join server %s", lpszStart);
                           msg->setHelpText(szBuf);

                           if (passwordRequired)
                           {
                              sprintf(szBuf,
                                 "$Client::ConnectTo = \"IP:%s:%s\";"
                                 "$Dlg::Password = \"%s\";"
                                 "GuiPushDialog(simCanvas, \"password.dlg\");",
                                 lpszStart, lpszPort,
                                 SimTagDictionary::getString(manager,
                                    IDSTR_PASSWORD_REQUIRED));
                           }
                           else if (passwordAllowed)
                           {
                              sprintf(szBuf,
                                 "$Client::ConnectTo = \"IP:%s:%s\";"
                                 "$Dlg::Password = \"%s\";"
                                 "GuiPushDialog(simCanvas, \"password.dlg\");",
                                 lpszStart, lpszPort,
                                 SimTagDictionary::getString(manager,
                                    IDSTR_PASSWORD_PROMPT));
                           }
                           else
                           {
                              sprintf(szBuf,
                                 "$Dlg::Password = \"\";"
                                 "joinServer(\"IP:%s:%s\", \"\", \"irc.gui\");",
                                 lpszStart, lpszPort);
                           }
                           msg->setClickAction(szBuf);
                        }
                     }
                  }
               }
            }
         }
      }
   }

   delete [] lpszDup;
}

//@WRITTEN 0x004c6638 SimGui::TextFormat::applyFontSet
void TextFormat::applyFontSet(Int32 fontSetTag)
{
   // Original data selects a row by its first resource tag.
   for (int setIndex = 0; setIndex < SIMGUI_TEXT_FORMAT_FONT_SET_COUNT; setIndex++)
   {
      if (textFormatFontSets[setIndex][0] == fontSetTag)
      {
         for (int fontIndex = 0; fontIndex < SIMGUI_TEXT_FORMAT_FONT_SLOTS_PER_SET; fontIndex++)
            setFont(fontIndex, textFormatFontSets[setIndex][fontIndex]);
         return;
      }
   }
}

//@WRITTEN 0x004c667c SimGui::GuiIRCView::addMessage
void GuiIRCView::addMessage(const char *lpszMsg)
{
   Point2I desiredExtent = extent;
   Message *message = new Message;

   message->msg = new GuiIRCActiveTextFormat;

   // Check for "active" text
   parseEmbeddedCmds(message->msg, lpszMsg);

   // The native loader calls the existing seven-font set helper once.
   message->msg->applyFontSet(IDFNT_LUCIDA_7_3);

   // Format the string and size the control
   message->msg->formatControlString(lpszMsg, desiredExtent.x - SS_IRC_VIEW_WRAP_RIGHT_MARGIN);
   message->msg->resize(Point2I(0, 0), Point2I(desiredExtent.x, message->msg->getHeight()));

   // Add it to the vector and get our new needed size
   messages.push(message);

   // Step ahead
   desiredExtent.y += message->msg->getHeight() - SS_IRC_VIEW_ROW_SPACING;

   // If this fills up our buffer, pop the front and resize
   // the control
   while (messages.size() > objIRCClient->getHistorySize())
   {
      desiredExtent.y -= messages.getHead()->msg->getHeight() - SS_IRC_VIEW_ROW_SPACING;

      messages.pop();
   }

   // The native loader resizes at the existing position after every insertion.
   resize(getPosition(), desiredExtent);
}

//@WRITTEN 0x004c67ec SimGui::GuiIRCView::clear
void GuiIRCView::clear()
{
   // Delete everything
   while (messages.size())
   {
      messages.pop();
   }

   // Resize the control
   resize(getPosition(), Point2I(extent.x, SS_IRC_VIEW_EMPTY_HEIGHT));
}

//@WRITTEN 0x004c6860 SimGui::GuiIRCView::onWake
void GuiIRCView::onWake()
{
   objIRCClient = IRCClient::find(manager);
   resize(getPosition(), Point2I(extent.x, SS_IRC_VIEW_EMPTY_HEIGHT));
}

//@WRITTEN 0x004c68a4 SimGui::GuiIRCView::onRemove
void GuiIRCView::onRemove()
{
   clear();
   Parent::onRemove();
}

//@WRITTEN 0x004c68b8 SimGui::GuiIRCView::onRender
void GuiIRCView::onRender(GFXSurface *sfc, Point2I offset, const Box2I &updateRect)
{
   int            iHeight;
   const Message *current;

   Parent::onRender(sfc, offset, updateRect);

   offset.x += SS_IRC_VIEW_TEXT_LEFT_INSET;

   // Skip the messages we can't see
   for (current = messages.getHead(); current; current = current->next)
   {
      iHeight = current->msg->getHeight() - SS_IRC_VIEW_ROW_SPACING;

      // If any part of it is visible, we need to draw it
      if (offset.y >= (updateRect.fMin.y - iHeight))
      {
         break;
      }
      offset.y += iHeight;
   }

   // Render those we can see
   for (; current && offset.y < updateRect.fMax.y; current = current->next)
   {
      current->msg->onRender(sfc, offset, updateRect);
      offset.y += current->msg->getHeight() - SS_IRC_VIEW_ROW_SPACING;
   }
}

//@WRITTEN 0x004c695c SimGui::GuiIRCView::Message::Message
GuiIRCView::Message::Message()
{
   next = NULL;
   msg  = NULL;
}

//@WRITTEN 0x004c6968 SimGui::GuiIRCView::Message::~Message
GuiIRCView::Message::~Message()
{
   if (msg)
   {
      delete msg;
      msg = NULL;
   }
}

};
