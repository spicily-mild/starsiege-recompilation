#include "simGuiTestCtrl.h"
#include "simGuiBitmapCtrl.h"
#include "simGuiPaletteCtrl.h"
#include "simGuiTSCtrl.h"
#include "simGuiTestRadial.h"
#include "simGuiTestCheck.h"
#include "simGuiTextEdit.h"
#include "simGuiTimerCtrl.h"
#include "simGuiBitmapBox.h"
#include "simGuiTextList.h"
#include "simGuiSlider.h"
#include "simGuiComboBox.h"
#include "simGuiMatrixCtrl.h"
#include "simGuiTextWrap.h"
#include "simGuiTextFormat.h"
#include "simguiprogressctrl.h"
#include "SimGuiAnimateBMA.h"
#include "SimGuiHelpCtrl.h"
#include "SimGuiEditCtrl.h"
#include "simGuiTestButton.h"

//@WRITTEN 0x005d12ec SimGui::Control::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::Control,     FOURCC('S','G','c','t') );

//@WRITTEN 0x005d12f4 SimGui::ArrayCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::ArrayCtrl,   FOURCC('S','G','A','c') );

//@WRITTEN 0x005d12fc SimGui::TestControl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TestControl, FOURCC('S','G','t','c') );

//@WRITTEN 0x005d1304 SimGui::BitmapCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::BitmapCtrl,  FOURCC('S','G','b','m') );

//@WRITTEN 0x005d130c SimGui::PaletteCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::PaletteCtrl, FOURCC('S','G','p','l') );

//@WRITTEN 0x005d1314 SimGui::ActiveCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::ActiveCtrl,  FOURCC('S','G','a','c') );

//@WRITTEN 0x005d131c SimGui::SimpleText::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::SimpleText,  FOURCC('S','G','s','t') );

//@WRITTEN 0x005d1324 SimGui::TestButton::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TestButton,  FOURCC('S','G','t','b') );

//@WRITTEN 0x005d132c SimGui::TestRadial::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TestRadial,  FOURCC('S','G','t','r') );

//@WRITTEN 0x005d1334 SimGui::TestCheck::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TestCheck,   FOURCC('S','G','t','k') );

//@WRITTEN 0x005d133c SimGui::TSControl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TSControl,   FOURCC('S','G','t','s') );

//@WRITTEN 0x005d1344 SimGui::TextEdit::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TextEdit,    FOURCC('S','G','t','e') );

//@WRITTEN 0x005d134c SimGui::TimerCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TimerCtrl,   FOURCC('S','G','t','m') );

//@WRITTEN 0x005d1354 SimGui::BitmapBox::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::BitmapBox,   FOURCC('S','G','b','b') );

//@WRITTEN 0x005d135c SimGui::TextList::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TextList,    FOURCC('S','G','t','l') );

//@WRITTEN 0x005d1364 SimGui::TextWrap::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TextWrap,    FOURCC('S','G','t','w') );

//@WRITTEN 0x005d136c SimGui::TextFormat::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TextFormat,  FOURCC('S','G','t','f') );

//@WRITTEN 0x005d1374 SimGui::Slider::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::Slider,      FOURCC('S','G','s','l') );

//@WRITTEN 0x005d137c SimGui::Canvas::getClass
IMPLEMENT_PERSISTENT(SimGui::Canvas);

//@WRITTEN 0x005d1384 SimGui::ComboBox::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::ComboBox,    FOURCC('S','G','c','b') );

//@WRITTEN 0x005d138c SimGui::ScrollCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::ScrollCtrl,         FOURCC('S','G','s','c') );

//@WRITTEN 0x005d1394 SimGui::ScrollContentCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::ScrollContentCtrl,  FOURCC('S','G','s','C') );

//@WRITTEN 0x005d139c SimGui::MatrixCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::MatrixCtrl,         FOURCC('S','G','m','c') );

//@WRITTEN 0x005d13a4 SimGui::ProgressCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::ProgressCtrl,       FOURCC('S', 'G', 'p', 'c') );

//@WRITTEN 0x005d13ac SimGui::AnimateBMA::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::AnimateBMA,         FOURCC('S', 'G', 'a', 'b') );

//@WRITTEN 0x005d13b4 SimGui::HelpCtrl::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::HelpCtrl,           FOURCC('S', 'G', 'h', 'c') );

//@WRITTEN 0x005d13bc SimGui::EditControl::getClass
IMPLEMENT_PERSISTENT(SimGui::EditControl);


// Referenced by GuiCanvas::GuiCanvas to keep this module linked, as simObjectPersTags.cpp's is.
namespace SimGui
{
int dummy_link;
};
