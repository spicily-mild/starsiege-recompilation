%{
#define YYLMAX 4096

#include <stdio.h>
#include "console.h"
#include "ast.h"
#include "gram.h"
#include "filstrm.h"
#include "talgorithm.h"
#include "resManager.h"
#include "consoleInternal.h"

static int Sc_ScanString();
static int Sc_ScanChar();
static int Sc_ScanNum();
static int Sc_ScanVar();
static int Sc_ScanHex();

#ifdef SS_BORLANDC
#pragma option -w-rch
#endif

#define FLEX_DEBUG 1

//#undef input
//#undef unput
#undef CMDgetc;
int CMDgetc();
static int lineIndex;

%}

DIGIT	[0-9]
INTEGER	{DIGIT}+
FLOAT	({INTEGER}\.{INTEGER})|({INTEGER}(\.{INTEGER})?[eE][+-]?{INTEGER})
LETTER	[A-Za-z_]
FILECHAR [A-Za-z_\.]
IDTAIL	[:A-Za-z0-9_]
VAR	[$%]{LETTER}{IDTAIL}*
ID	{LETTER}{IDTAIL}*
ILID [$%]{DIGIT}+{LETTER}{IDTAIL}*
FILENAME {FILECHAR}+
SPACE	[ \t\v\f]
HEXDIGIT [a-fA-F0-9]
TTAG "ID"{IDTAIL}+

%%
			;
{SPACE}+	{ }
"//"[^\n\r]*	;
"#"[^\n\r]*   ;
[\r]        ;
[\n]		{lineIndex++;}
\"(\\.|[^\\"\n\r])*\"		{ return(Sc_ScanString()); }
'([^'\n]|("\\".))*'	{ return(Sc_ScanChar()); }
"=="        return(CMDlval.i = opEQ);
"!="        return(CMDlval.i = opNE);
">="        return(CMDlval.i = opGE);
"<="        return(CMDlval.i = opLE);
"&&"        return(CMDlval.i = opAND);
"||"        return(CMDlval.i = opOR);
"::"        return(CMDlval.i = opCOLONCOLON);
"--"        return(CMDlval.i = opMINUSMINUS);
"++"        return(CMDlval.i = opPLUSPLUS);
"$+"        return(CMDlval.i = opCAT);
"<<"        return(CMDlval.i = opSHL);
">>"        return(CMDlval.i = opSHR);
"+="        return(CMDlval.i = opPLASN);
"-="        return(CMDlval.i = opMIASN);
"*="        return(CMDlval.i = opMLASN);
"/="        return(CMDlval.i = opDVASN);
"%="        return(CMDlval.i = opMODASN);
"&="        return(CMDlval.i = opANDASN);
"^="        return(CMDlval.i = opXORASN);
"|="        return(CMDlval.i = opORASN);
"<<="       return(CMDlval.i = opSLASN);
">>="       return(CMDlval.i = opSRASN);
"@" |
"[" |
"]" |
"(" | 
")" | 
"+" | 
"-" | 
"*" | 
"/" |
"<" | 
">" | 
"|" | 
"." | 
"!" |
":" | 
";" |
"{" | 
"}" | 
"," |
"&" |
"%" |
"^" |
"~" |
"=" {       return(CMDlval.i = CMDtext[0]); }

"break"     { return(rwBREAK); }
"nil"       { return(rwNIL); }
"class"     { return(rwCLASS); }
"return"    { return(rwRETURN); }
"else"      { return(rwELSE); }
"global"    { return(rwGLOBAL); }
"while"     { return(rwWHILE); }
"if"        { return(rwIF); }
"for"       { return(rwFOR); }
"continue"  { return(rwCONTINUE); }
"function"  { return(rwDEFINE); }
"instant"   { return(rwDECLARE); }
{VAR}       return(Sc_ScanVar());
{TTAG}      { CMDtext[CMDleng] = 0; CMDlval.s = stringTable.insert(CMDtext); return(TTAG); }
{ID}        { CMDtext[CMDleng] = 0; CMDlval.s = stringTable.insert(CMDtext); return(IDENT); }
0[xX]{HEXDIGIT}+ return(Sc_ScanHex());
{INTEGER}   { CMDtext[CMDleng] = 0; CMDlval.i = atoi(CMDtext); return INTCONST; }
{FLOAT}     return Sc_ScanNum();
{ILID}      return(ILLEGAL_TOKEN);
.           return(ILLEGAL_TOKEN);
%%

/*
 * Scan character constant.
 */

/*
 * Scan identifier.
 */

// stable build: the lex skeleton in scan.cpp (hand-edited, not regenerated) sets this when a token fills the
// YYLMAX buffer, instead of returning -2 to the parser (0xC0000005 in a test); CMDConsole::evaluate tests it.
int gCMDScanOverflow = 0;
#line 133
static const char *scanBuffer;
static const char *fileName;
static int scanIndex;
 
// Shipped 0x005e749c: one unconditional print through CMDConsole::getLocked() of the
// string at 0x00714b8e (66 asterisks), the file name and the line; no NULL-file-name branch.
//@WRITTEN 0x005e749c CMDerror
void CMDerror(char * s, ...)
{
   CMDConsole::getLocked()->printf(
      "******************************************************************"
      " %s Line: %d - SYNTAX ERROR.",
      fileName, lineIndex);
}

//@WRITTEN 0x005e74c4 SetScanBuffer
void SetScanBuffer(const char *sb, const char *fn)
{
   scanBuffer = sb;
   fileName = fn;
   scanIndex = 0;
   lineIndex = 1;
}

int CMDgetc()
{
   int ret = scanBuffer[scanIndex];
   if(ret)
      scanIndex++;
   else
      ret = -1;
   return ret;
}

//@WRITTEN 0x005e7504 CMDwrap
int CMDwrap()
{
   return 1;
}

//@WRITTEN 0x005e750c Sc_ScanVar
static int Sc_ScanVar()
{
   CMDtext[CMDleng] = 0;
	CMDlval.s = stringTable.insert(CMDtext);
	return(VAR);
}
/*
 * Scan string constant.
 */

//@WRITTEN 0x005e7534 charConv
static int charConv(int in)
{
   switch(in)
   {
      case 'n':
         return '\n';
      case 't':
         return '\t';
      default:
         return in;
   }
}

//@WRITTEN 0x005e7550 getHexDigit
static int getHexDigit(char c)
{
   if(c >= '0' && c <= '9')
      return c - '0';
   if(c >= 'A' && c <= 'F')
      return c - 'A' + 10;
   if(c >= 'a' && c <= 'f')
      return c - 'a' + 10;
   if(c >= 'K' && c <= 'P')
      return c - 'K' + 10;   // stable build: as the old expandEscape wrote 10 to 15
#line 207
   return -1;
}

//@WRITTEN 0x005e7590 Sc_ScanString
static int Sc_ScanString()
{
	CMDtext[CMDleng - 1] = 0;
   int len = CMDleng - 1;
   int i;
   for(i = 1; i < len;)
   {
      if(CMDtext[i] == '\\')
      {
         if(CMDtext[i+1] == 'x')
         {
            int dig1 = getHexDigit(CMDtext[i+2]);
            if(dig1 == -1)
               return -1;

            int dig2 = getHexDigit(CMDtext[i+3]);
            if(dig2 == -1)
               return -1;
            CMDtext[i] = dig1 * 16 + dig2;
            memmove(CMDtext + i + 1, CMDtext + i + 4, len - i - 3);
            len -= 3;
            i++;
         }
         else
         {
            CMDtext[i] = charConv(CMDtext[i+1]);
            memmove(CMDtext + i + 1, CMDtext + i + 2, len - i - 1);
            len--;
            i++;
         }
      }
      else
         i++;
   }


	CMDlval.str = new char[strlen(CMDtext)];
   strcpy(CMDlval.str, CMDtext + 1);
	return(STRATOM);
}

//@WRITTEN 0x005e76ac Sc_ScanChar
static int Sc_ScanChar()
{
   CMDtext[CMDleng-1] = 0;
	CMDlval.str = new char[strlen(CMDtext)];
   strcpy(CMDlval.str, CMDtext + 1);
	return(STRATOM);
}

//@WRITTEN 0x005e7704 Sc_ScanNum
static int Sc_ScanNum()
{
   CMDtext[CMDleng] = 0;
	CMDlval.f = atof(CMDtext);
	return(FLTCONST);
}

//@WRITTEN 0x005e7728 Sc_ScanHex
static int Sc_ScanHex()
{
   int val = 0;
   sscanf(CMDtext, "%x", &val);
   CMDlval.i = val;
   return INTCONST;
}

