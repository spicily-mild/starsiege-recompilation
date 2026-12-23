// fstore.py: float constant stores that might leave a request and no code (a store the optimizer drops), and the
// pick after them (the zero `g.z = 0.0f` shows where the round is).
struct G { int a; float f; float f2; float z; int b; };
extern G g;
static float sUnused;
void ext();

void dBase()      { ext(); g.f = 5.4f; g.z = 0.0f; }
void dTwice()     { ext(); g.f = 5.4f; g.f = 5.4f; g.z = 0.0f; }
void dOverwrite() { ext(); g.f = 1.0f; g.f = 5.4f; g.z = 0.0f; }
void dDeadLocal() { ext(); float t = 5.4f; g.f = 5.4f; g.z = 0.0f; }
void dDeadConst() { ext(); const float t = 5.4f; g.f = 5.4f; g.z = 0.0f; }
void dStatic()    { ext(); sUnused = 1.0f; g.f = 5.4f; g.z = 0.0f; }
void dLocalUsed() { ext(); float t = 5.4f; g.f = t; g.z = 0.0f; }
void dIf0()       { ext(); if( 0 ) g.f2 = 1.0f; g.f = 5.4f; g.z = 0.0f; }
void dTwoInt()    { ext(); g.a = 5; g.a = 6; g.z = 0.0f; }
// a float copied from a field just stored with a constant (the optimizer forwards integer stores to later loads)
void dCopy()      { ext(); g.f = 5.4f; g.f2 = g.f; g.z = 0.0f; }
void dCopyTwice() { ext(); g.f = 150.0f; g.f2 = g.f * 2; g.z = 0.0f; }
void dIntCopy()   { ext(); g.a = 5; g.f = g.a; g.z = 0.0f; }
