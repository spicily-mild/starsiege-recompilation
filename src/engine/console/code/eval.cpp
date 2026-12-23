#include "console.h"
#include "ast.h"
#include "consoleInternal.h"
#include "gram.h"
#include "stdlib.h"
#include "stdio.h"
#include "tagDictionary.h"

// Starsiege's evaluator has no script-debugger hooks, and the original StmtNode is 0x8 bytes (RTTI).

enum { ExecNormal, ExecContinue, ExecBreak, ExecReturn };
extern void createFunction(const char *fnName, StmtNode *statements);

int serrors;

typedef int (*cplFunc)(DWORD *, int &, ExprEvalState *);
cplFunc cplTable[512];

int cplExecuteBlock(DWORD *code, int &eip, ExprEvalState *state)
{
   DWORD tok;
   while((tok = code[eip]) != 0)
   {
      eip++;
      int ret = cplTable[tok](code, eip, state);
      if(ret != ExecNormal)
         return ret;
   }
   return ExecNormal;
}

//@WRITTEN 0x005e5314 cplExecuteBreak
int cplExecuteBreak(DWORD *code, int &eip, ExprEvalState *state)
{
   code;
   eip;
   state;

   return ExecBreak;
}

//@WRITTEN 0x005e531c cplExecuteContinue
int cplExecuteContinue(DWORD *code, int &eip, ExprEvalState *state)
{
   code;
   eip;
   state;

   return ExecContinue;
}

int cplExecuteReturn(DWORD *code, int &eip, ExprEvalState *state)
{
   DWORD tok = code[eip];
   eip++;
   if(tok)
      cplTable[tok](code, eip, state);
   else
      state->baseAddr[state->curIndex] = 0;
   return ExecReturn;
}

int cplExecuteIf(DWORD *code, int &eip, ExprEvalState *state)
{
   DWORD ifBlockEIP = code[eip];
   DWORD elseBlockEIP = code[eip+1];
   DWORD nextStmtEIP = code[eip+2];
   DWORD tok = code[eip+3];
   int ret = ExecNormal;

   eip += 4;
   cplTable[tok](code, eip, state);
   if(state->getBoolValue())
   {
      eip = ifBlockEIP;
      ret = cplExecuteBlock(code, eip, state);
   }
   else if(elseBlockEIP)
   {
      eip = elseBlockEIP;
      ret = cplExecuteBlock(code, eip, state);
   }
   eip = nextStmtEIP;
   return ret;
}

int cplExecuteLoop(DWORD *code, int &eip, ExprEvalState *state)
{
   DWORD nextStmtEIP = code[eip++];
   DWORD endLoopEIP = code[eip++];
   DWORD tok = code[eip++];

   if(tok)
   {
      cplTable[tok](code, eip, state);
   }
   DWORD startEIP = eip;
   for(;;)
   {
      // test expression:
      tok = code[eip++];
      cplTable[tok](code, eip, state);
      if(!state->getBoolValue())
      {
         eip = nextStmtEIP;
         return ExecNormal;
      }
      int ret = cplExecuteBlock(code, eip, state);
      if(ret == ExecNormal || ret == ExecContinue)
      {
         tok = code[endLoopEIP];
         eip = endLoopEIP + 1;
         cplTable[tok](code, eip, state);
         eip = startEIP;
      }
      else if(ret == ExecBreak)
      {
         eip = nextStmtEIP;
         return ExecNormal;
      }
      else
      {
         eip = nextStmtEIP;
         return ExecReturn;
      }
   }
}

//@WRITTEN 0x005e54c0 ASTNode::append
void ASTNode::append(ASTNode *next)
{
   ASTNode *walk = this;
   while(walk->next)
      walk = walk->next;
   walk->next = next;
}

//@WRITTEN 0x005e54d0 StmtNode::execute
int StmtNode::execute(ExprEvalState *state)
{
   state;
   return ExecNormal;
}

//@WRITTEN 0x005e54d4 executeBlock
int executeBlock(StmtNode *block, ExprEvalState *state)
{
   while(block)
   {
      int ret = block->execute(state);
      if(ret == ExecNormal)
         block = (StmtNode *) block->getNext();
      else
         return ret;
   }
   return ExecNormal;
}

//@WRITTEN 0x005e54f8 BreakStmtNode::execute
int BreakStmtNode::execute(ExprEvalState *state)
{
   state;
   return ExecBreak;
}

//@WRITTEN 0x005e5500 ContinueStmtNode::execute
int ContinueStmtNode::execute(ExprEvalState *state)
{
   state;
   return ExecContinue;
}

//@WRITTEN 0x005e5508 ReturnStmtNode::execute
int ReturnStmtNode::execute(ExprEvalState *state)
{
   if(expr)
      expr->eval(state);
   else
      state->baseAddr[state->curIndex] = 0;

   return ExecReturn;
}

//@WRITTEN 0x005e5528 ExprNode::execute
int ExprNode::execute(ExprEvalState *state)
{
   eval(state);
   return ExecNormal;
}

//@WRITTEN 0x005e5530 IfStmtNode::execute
int IfStmtNode::execute(ExprEvalState *state)
{
   if(testExpr->evalFloat(state))
      return executeBlock(ifBlock, state);
   else if(elseBlock)
      return executeBlock(elseBlock, state);
   else
      return ExecNormal;
}

//@WRITTEN 0x005e5574 LoopStmtNode::execute
int LoopStmtNode::execute(ExprEvalState *state)
{
   if(initExpr)
      initExpr->eval(state);

   for(;;)
   {
      if(!testExpr->evalFloat(state))
         break;
      int ret = executeBlock(loopBlock, state);
      if(ret == ExecBreak)
         return ExecNormal;
      else if(ret == ExecNormal || ret == ExecContinue)
      {
         if(endLoopExpr)
            endLoopExpr->eval(state);
      }
      else // it was ExecReturn
         return ExecReturn;
   }
   return ExecNormal;
}

//@WRITTEN 0x005e55dc TTagSetStmtNode::execute
int TTagSetStmtNode::execute(ExprEvalState *state)
{
   valueExpr->eval(state);
   int value = atoi(state->baseAddr + state->curIndex);
   
   if(stringExpr)
      stringExpr->eval(state);
   else
      state->baseAddr[state->curIndex] = 0;

   StringTableEntry stringPtr = stringTable.insert(state->baseAddr + state->curIndex, true);

   tagDictionary.addEntry(value, tag, stringPtr);
   return ExecNormal;
}

//@WRITTEN 0x005e5640 TTagExprNode::evalInt
int TTagExprNode::evalInt(ExprEvalState *)
{
   if(!value)
      value = tagDictionary.defineToId(tag);
   return value;
}

//@WRITTEN 0x005e5660 TTagExprNode::evalFloat
double TTagExprNode::evalFloat(ExprEvalState *state)
{
   return evalInt(state);
}

//@WRITTEN 0x005e567c TTagExprNode::eval
void TTagExprNode::eval(ExprEvalState *state)
{
   state->alloc(32);
   state->setIntValue(evalInt(state));
}

//@WRITTEN 0x005e56a4 TTagDerefNode::eval
void TTagDerefNode::eval(ExprEvalState *state)
{
   StringTableEntry str = tagDictionary.idToString(expr->evalInt(state));
   if(!str)
      str = stringTable.insert("<INVALID TAG>");
   state->alloc(strlen(str)+1);
   strcpy(state->baseAddr + state->curIndex, str);
}

//@WRITTEN 0x005e571c ExprNode::evalInt
int ExprNode::evalInt(ExprEvalState *state)
{
   eval(state);
   if(!stricmp(state->baseAddr + state->curIndex, "True"))
      return 1;
   return atoi(state->baseAddr + state->curIndex);
}

//@WRITTEN 0x005e575c ExprNode::evalFloat
double ExprNode::evalFloat(ExprEvalState *state)
{
   eval(state);
   if(!stricmp(state->baseAddr + state->curIndex, "True"))
      return 1;
   return atof(state->baseAddr + state->curIndex);
}

//@WRITTEN 0x005e57a0 ExprNode::eval
void ExprNode::eval(ExprEvalState *state)
{
   // do nothing...
   state;
}

bool isFloat(const char *s)
{
   if(!*s)
      return false;

   while(*s)
   {
      char c = *s++;
      if(!( (c >= '0' && c <= '9') || (c == '.') || c == 'e' || c == 'E' || c == '-' || c == '+'))
         return false;
   }
   return true;
}

//@WRITTEN 0x005e57e4 compare
static double compare(ExprNode *left, ExprNode *right, ExprEvalState *state)
{
   int lFlags = left->getNodeFlags();
   int rFlags = right->getNodeFlags();
   int andFlags = lFlags & rFlags;
   int orFlags = lFlags | rFlags;

   if(andFlags & ExprNode::ExprIsFloat)
      return left->evalFloat(state) - right->evalFloat(state);
   if(andFlags & ExprNode::ExprIsInt)
      return left->evalInt(state) - right->evalInt(state);
   if(orFlags & ( ExprNode::ExprIsInt | ExprNode::ExprIsFloat ) )
      return left->evalFloat(state) - right->evalFloat(state);

   int lStart = state->curIndex;
   left->eval(state);
   state->advance();
   right->eval(state);
   const char *s1 = state->baseAddr + lStart;
   const char *s2 = state->baseAddr + state->curIndex;
   state->curIndex = lStart;

   float arg1 = 0, arg2 = 0;
   bool boolchk = false;

   if(!stricmp(s1, "True"))
   {
      arg1 = 1;
      boolchk = true;
   }
   else if(isFloat(s1))
      arg1 = atof(s1);
   else if(stricmp(s1, "False"))
      return strcmp(s1, s2);
   else
      boolchk = true;

   if(!stricmp(s2, "True"))
   {
      arg2 = 1;
      boolchk = true;
   }
   else if(isFloat(s2))
      arg2 = atof(s2);
   else if(stricmp(s2, "False"))
      return strcmp(s1, s2);
   else
      boolchk = true;

   if(boolchk)
      return (arg1 == 0 && arg2 != 0) || (arg1 != 0 && arg2 == 0);
   else
      return arg1 - arg2;
}

//@WRITTEN 0x005e5a0c StrcatExprNode::eval
void StrcatExprNode::eval(ExprEvalState *state)
{
   int start = state->curIndex;
   left->eval(state);
   state->curIndex = state->curIndex + strlen(state->baseAddr + state->curIndex);
   right->eval(state);
   state->curIndex = start;
}

//@WRITTEN 0x005e5a48 CommaCatExprNode::eval
void CommaCatExprNode::eval(ExprEvalState *state)
{
   int start = state->curIndex;
   left->eval(state);
   state->curIndex = state->curIndex + strlen(state->baseAddr + state->curIndex) + 1;
   state->baseAddr[state->curIndex - 1] = '_';
   right->eval(state);
   state->curIndex = start;
}

//@WRITTEN 0x005e5a90 FloatBinaryExprNode::eval
void FloatBinaryExprNode::eval(ExprEvalState *state)
{
   state->alloc(32);
   sprintf(state->baseAddr + state->curIndex, "%g", evalFloat(state));
}

//@WRITTEN 0x005e5acc FloatBinaryExprNode::evalFloat
double FloatBinaryExprNode::evalFloat(ExprEvalState *state)
{
   switch(op)
   {
      case '+':
         return left->evalFloat(state) + right->evalFloat(state);
      case '-':
         return left->evalFloat(state) - right->evalFloat(state);
      case '*':
         return left->evalFloat(state) * right->evalFloat(state);
      case '/':
         return left->evalFloat(state) / right->evalFloat(state);
   }
   return 0;
}

//@WRITTEN 0x005e5b70 FloatBinaryExprNode::evalInt
int FloatBinaryExprNode::evalInt(ExprEvalState *state)
{
   return (int) evalFloat(state);
}

//@WRITTEN 0x005e5b88 IntBinaryExprNode::evalInt
int IntBinaryExprNode::evalInt(ExprEvalState *state)
{
   switch(op)
   {
      case '%':
      {
         int rv = right->evalInt(state);
         return rv && rv != -1 ? left->evalInt(state) % rv : 0;   // stable build: by -1 the lowest number faults
      }
      case '|':
         return left->evalInt(state) | right->evalInt(state);
      case '&':
         return left->evalInt(state) & right->evalInt(state);
      case '^':
         return left->evalInt(state) ^ right->evalInt(state);
      case opSHL:
         return left->evalInt(state) << right->evalInt(state);
      case opSHR:
         return left->evalInt(state) >> right->evalInt(state);
      case '>':
         return compare(left, right, state) > 0;
      case '<':
         return compare(left, right, state) < 0;
      case opGE:
         return compare(left, right, state) >= 0;
      case opLE:
         return compare(left, right, state) <= 0;
      case opEQ:
         return compare(left, right, state) == 0;
      case opNE:
         return compare(left, right, state) != 0;
      case opOR:
         return left->evalFloat(state) || right->evalFloat(state);
      case opAND:
         return left->evalFloat(state) && right->evalFloat(state);
   }
   return 0;
}

//@WRITTEN 0x005e5e10 IntBinaryExprNode::evalFloat
double IntBinaryExprNode::evalFloat(ExprEvalState *state)
{
   return (double) evalInt(state);
}

//@WRITTEN 0x005e5e2c IntBinaryExprNode::eval
void IntBinaryExprNode::eval(ExprEvalState *state)
{
   sprintf(state->baseAddr + state->curIndex, "%d", evalInt(state));
}

//@WRITTEN 0x005e5e54 FloatUnaryExprNode::evalFloat
double FloatUnaryExprNode::evalFloat(ExprEvalState *state)
{
   if(op == '-')
      return -expr->evalFloat(state);
   return 0;
}

//@WRITTEN 0x005e5e80 FloatUnaryExprNode::evalInt
int FloatUnaryExprNode::evalInt(ExprEvalState *state)
{
   return (int) evalFloat(state);
}

//@WRITTEN 0x005e5e98 FloatUnaryExprNode::eval
void FloatUnaryExprNode::eval(ExprEvalState *state)
{
   state->alloc(32);
   sprintf(state->baseAddr + state->curIndex, "%g", evalFloat(state));
}

//@WRITTEN 0x005e5ed4 IntUnaryExprNode::evalInt
int IntUnaryExprNode::evalInt(ExprEvalState *state)
{
   switch(op)
   {
      case '!':
         return !expr->evalFloat(state);
      case '~':
         return ~expr->evalInt(state);
   }
   return 0;
}

//@WRITTEN 0x005e5f20 IntUnaryExprNode::evalFloat
double IntUnaryExprNode::evalFloat(ExprEvalState *state)
{
   return evalInt(state);
}

//@WRITTEN 0x005e5f3c IntUnaryExprNode::eval
void IntUnaryExprNode::eval(ExprEvalState *state)
{
   state->alloc(32);
   sprintf(state->baseAddr + state->curIndex, "%d", evalInt(state));
}

//@WRITTEN 0x005e5f70 VarNode::eval
void VarNode::eval(ExprEvalState *state)
{
   if(!arrayIndex)
      state->lookupVariable(varName);
   else
   {
      int curIndex = state->curIndex;
      int vl = strlen(varName);

      state->alloc(vl + 1);
      strcpy(state->baseAddr + state->curIndex, varName);
      state->curIndex += vl;
      arrayIndex->eval(state);
      state->curIndex = curIndex;
      StringTableEntry e = stringTable.insert(state->baseAddr + state->curIndex);
      state->lookupVariable(e);
   }
}

//@WRITTEN 0x005e6004 StrConstNode::eval
void StrConstNode::eval(ExprEvalState *state)
{
   state->alloc(strlen(str) + 1);
   strcpy(state->baseAddr + state->curIndex, str);
}

//@WRITTEN 0x005e6050 FloatNode::eval
void FloatNode::eval(ExprEvalState *state)
{
   state->alloc(32);
   sprintf(state->baseAddr + state->curIndex, "%g", value);
}

//@WRITTEN 0x005e6080 FloatNode::evalInt
int FloatNode::evalInt(ExprEvalState *)
{
   return value;
}

//@WRITTEN 0x005e6090 FloatNode::evalFloat
double FloatNode::evalFloat(ExprEvalState *)
{
   return value;
}

//@WRITTEN 0x005e6094 IntNode::eval
void IntNode::eval(ExprEvalState *state)
{
   state->alloc(32);
   sprintf(state->baseAddr + state->curIndex, "%d", value);
}

//@WRITTEN 0x005e60c4 IntNode::evalInt
int IntNode::evalInt(ExprEvalState *)
{
   return value;
}

//@WRITTEN 0x005e60c8 IntNode::evalFloat
double IntNode::evalFloat(ExprEvalState *)
{
   return value;
}

//@WRITTEN 0x005e60cc ConstantNode::eval
void ConstantNode::eval(ExprEvalState *state)
{
   state->alloc(strlen(value) + 1);
   strcpy(state->baseAddr + state->curIndex, value);
}

//@WRITTEN 0x005e6118 AssignExprNode::eval
void AssignExprNode::eval(ExprEvalState *state)
{
   StringTableEntry e = varName;
   if(arrayIndex)
   {
      int curIndex = state->curIndex;
      int vl = strlen(varName);

      state->alloc(vl + 1);
      strcpy(state->baseAddr + state->curIndex, varName);
      state->curIndex += vl;
      arrayIndex->eval(state);
      state->curIndex = curIndex;
      e = stringTable.insert(state->baseAddr + state->curIndex);
   }
   expr->eval(state);
   state->assignVariable(e);
}

//@WRITTEN 0x005e61b0 AssignOpExprNode::eval
void AssignOpExprNode::eval(ExprEvalState *state)
{
   StringTableEntry e = varName;
   if(arrayIndex)
   {
      int curIndex = state->curIndex;
      int vl = strlen(varName);

      state->alloc(vl + 1);
      strcpy(state->baseAddr + state->curIndex, varName);
      state->curIndex += vl;
      arrayIndex->eval(state);
      state->curIndex = curIndex;
      e = stringTable.insert(state->baseAddr + state->curIndex);
   }
   VarNode v(e);
   if(integer)
   {
      IntBinaryExprNode b(op, &v, expr);
      b.eval(state);
      b.left = NULL; // so the destructor won't mess us up.
      b.right = NULL;
   }
   else
   {
      FloatBinaryExprNode b(op, &v, expr);
      b.eval(state);
      b.left = NULL;
      b.right = NULL;
   }
   state->assignVariable(e);
}

//@WRITTEN 0x005e63ec FuncCallExprNode::FuncCallExprNode
FuncCallExprNode::FuncCallExprNode(const char *in_funcName, ExprNode *in_args, ExprNode *in_dot)
{
   funcName = in_funcName;
   args = in_args;

   if(in_dot)
   {
      char buf[256];
      sprintf(buf, "dot_op_%s", funcName);
      funcName = stringTable.insert(buf);
      in_dot->append(in_args);
      args = in_dot;
   }
}


#line 661
//@WRITTEN 0x005e6470 FuncCallExprNode::eval
void FuncCallExprNode::eval(ExprEvalState *state)
{
   int argo[512];
   int argtos = 0;
   const char *argv[512];

   VarNode *argList;
   
   // evaluate all the arguments first:
   int argc = 1;
   int stStart = state->curIndex;
   int stargtos = argtos;

   ExprNode *walk = args;
   while(walk && argc < 511)   // stable build: argo and argv hold 512
   {
      walk->eval(state);
      argo[stargtos + argc] = state->curIndex;
      argc++;
      argtos = stargtos + argc;
      state->advance();
      walk = (ExprNode *) walk->getNext();
   }
   argtos = stargtos;

   Dictionary::Entry *ent;
   ent = state->frames[0]->lookup(funcName);
   if(!ent)
   {
      state->curIndex = stStart;
      state->alloc(6);
      strcpy(state->baseAddr + state->curIndex, "False");
      state->console->printf("%s: Unknown command.", funcName);
   }
   else if(ent->func)
   {
      FunctionDecl *f = ent->func;

      // stable build: script call depth limit (engine fix; the stack reserve is raised in the link, ssm/link.py
      // FLAGS -S:, so stock depths still run).  Stock (1 MB reserve) ran lmRecursion(200), at least 202 frames,
      // and ended with 0xC00000FD at 300 (a test on builds 1.000 and 1.003r-2021).
      // Each frame of this function holds argo[512] + argv[512] = 4096 bytes plus about 200 bytes of the statement
      // nodes around it (read from the source; 1 MB / ~4.3 KB = ~240 frames, between the 202 that ran and the 300
      // that did not).  With the 32 MB reserve a limit of SCRIPT_MAX_CALL_FRAMES (1000) costs about 4.3 MB, a
      // margin of 7 for the eval frames that interleave (CMDConsole::evaluate's limit is 500).  The depth is the
      // evaluator's own frame count, which CMDConsole::execute/executef raise as well (console.cpp), so every
      // route into a script function is counted by the same number.  A refused call prints a line and returns "".
      if(state->frameCount > SCRIPT_MAX_CALL_FRAMES)
      {
         state->curIndex = stStart;
         state->alloc(1);
         state->baseAddr[state->curIndex] = 0;
         state->console->printf("%s: script call depth limit (%d) reached; call ignored.", funcName, SCRIPT_MAX_CALL_FRAMES);
         return;
      }
#line 699

      int argNum = 1;
      state->pushFrame(funcName);
      argList = f->args;

      f->refCount++;
      while(argList)
      {
         if(argNum >= argc)
            break;
         state->curIndex = argo[argtos + argNum];
         argNum++;
         state->assignVariable(argList->getVarName());
         argList = (VarNode *) argList->getNext();
      }
      state->curIndex = stStart;

      executeBlock(f->stmts, state);
      state->popFrame();
      f->refCount--;
      if(!f->refCount)
         delete f;
   }
   else if(ent->callbackFunc || ent->callbackObj)
   {
      int i;
      argv[argtos] = ent->name;
      for(i = 1; i < argc; i++)
         argv[argtos + i] = state->baseAddr + argo[argtos + i];
      for(i = argc; i < argc + 32 && argtos + i < 512; i++) argv[argtos + i] = ""; const char *ret;   // stable build: an argument the caller left out reads as empty text, not NULL
      if(ent->callbackFunc)
         ret = ent->callbackFunc(state->console, ent->id, argc, (const char **) argv + argtos);
      else
         ret = ent->callbackObj->consoleCallback(state->console, ent->id, argc, (const char **) argv + argtos);
      state->curIndex = stStart;
      if(!ret)
         ret = "False";
      if(ret)
      {
         state->alloc(strlen(ret) + 1);
         strcpy(state->baseAddr + state->curIndex, ret);
      }
   }
}

//@WRITTEN 0x005e66d8 StructDeclNode::execute
int StructDeclNode::execute(ExprEvalState *state)
{
   state;
   Console->getDataManager()->declareDataBlock(className, objectName);
   SlotAssignListNode *walk = assigns;
   while(walk)
   {
      walk->eval(state, objectName);
      walk = (SlotAssignListNode *) walk->getNext();
   }
   return ExecNormal;
}

//@WRITTEN 0x005e6714 SlotAccessNode::eval
void SlotAccessNode::eval(ExprEvalState *state)
{
   objectExpr->eval(state);
   StringTableEntry obj = stringTable.insert(state->baseAddr + state->curIndex);
   const char *a1 = NULL;
   int stStart = state->curIndex;
   if(array1Expr)
   {
      array1Expr->eval(state);
      a1 = state->baseAddr + state->curIndex;
      state->advance();
   }
   const char *ret = Console->getDataManager()->getDataField(obj, slotName, a1);
   if(!ret)
      ret = "";
   state->curIndex = stStart;
   state->alloc(strlen(ret) + 1);
   strcpy(state->baseAddr + state->curIndex, ret);
}

//@WRITTEN 0x005e67c8 SlotAssignNode::eval
void SlotAssignNode::eval(ExprEvalState *state)
{
   const char *a1 = NULL;
   int stStart = state->curIndex;
   objectExpr->eval(state);
   StringTableEntry obj = stringTable.insert(state->baseAddr + state->curIndex);

   if(array1Expr)
   {
      array1Expr->eval(state);
      a1 = state->baseAddr + state->curIndex;
      state->advance();
   }
   ExprNode *walk = valueExpr;
   const char *argv[128];
   
   // evaluate all the arguments first:
   int argc = 0;

   while(walk && argc < 128)
   {
      walk->eval(state);
      argv[argc++] = state->baseAddr + state->curIndex;
      state->advance();
      walk = (ExprNode *) walk->getNext();
   }
   Console->getDataManager()->setDataField(obj, slotName, a1, argc, argv);
   state->curIndex = stStart;
}

//@WRITTEN 0x005e6898 SlotAssignOpNode::eval
void SlotAssignOpNode::eval(ExprEvalState *state)
{
   objectExpr->eval(state);
   StringTableEntry obj = stringTable.insert(state->baseAddr + state->curIndex);
   const char *a1 = NULL;
   int stStart = state->curIndex;

   if(array1Expr)
   {
      array1Expr->eval(state);
      a1 = state->baseAddr + state->curIndex;
      state->advance();                     
   }
   const char *val = Console->getDataManager()->getDataField(obj, slotName, a1);
   if(!val)
      val = "0";
   if(integer)
   {
      IntNode i(atoi(val));
      IntBinaryExprNode b(op, &i, valueExpr);
      b.eval(state);
      b.left = NULL;
      b.right = NULL;
   }
   else
   {
      FloatNode f(atof(val));
      FloatBinaryExprNode b(op, &f, valueExpr);
      b.eval(state);
      b.left = NULL;
      b.right = NULL;
   }
   const char *argv0 = state->baseAddr + state->curIndex;
   Console->getDataManager()->setDataField(obj, slotName, a1, 1, &argv0);
   state->curIndex = stStart;
}

//@WRITTEN 0x005e6b40 SlotAssignListNode::eval
void SlotAssignListNode::eval(ExprEvalState *state, StringTableEntry objectName)
{
   const char *a1 = NULL;
   int stStart = state->curIndex;
      
   if(array1Expr)
   {
      array1Expr->eval(state);
      a1 = state->baseAddr + state->curIndex;
      state->advance();
   }
   ExprNode *walk = valueExpr;
   const char *argv[128];
   
   // evaluate all the arguments first:
   int argc = 0;

   while(walk && argc < 128)
   {
      walk->eval(state);
      argv[argc++] = state->baseAddr + state->curIndex;
      state->advance();
      walk = (ExprNode *) walk->getNext();
   }
   Console->getDataManager()->setDataField(objectName, slotName, a1, argc, argv);
   state->curIndex = stStart;
}

//@WRITTEN 0x005e6bf0 ObjectDeclNode::execute
int ObjectDeclNode::execute(ExprEvalState *state)
{
   int stOffset = state->curIndex;
   char *objName = NULL;
   if(objectNameExpr)
   {
      objectNameExpr->eval(state);
      objName = state->baseAddr + state->curIndex;
      state->advance();
   }
   Console->getDataManager()->beginObject(className, objName);
   
   for(SlotAssignListNode *walk = slotDecls; walk; walk = (SlotAssignListNode *) walk->getNext())
      walk->eval(state, NULL);

   for(ObjectDeclNode *ow = subObjects; ow; ow = (ObjectDeclNode *) ow->getNext())
      ow->execute(state);

   state->curIndex = stOffset;
   Console->getDataManager()->endObject();
   return ExecNormal;
}


//@WRITTEN 0x005e6c7c FunctionDeclStmtNode::execute
int FunctionDeclStmtNode::execute(ExprEvalState *state)
{
   state->frames[0]->addFunction(f);
   return ExecNormal;
}