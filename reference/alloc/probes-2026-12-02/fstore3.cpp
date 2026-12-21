// fstore.py: a constant address in a const local (propagated like `const int n = 5;`?), and what a held register
// does to the float store's request (the free set: 0x41bace `cmp [0x4a01d0],0`).
struct G { int a; float f; float f2; float z; int b; };
extern G g;
void ext();
int val();

void cBase()       { ext(); g.f = 5.4f; g.z = 0.0f; }
void cConstPtr()   { ext(); G * const p = &g; p->f = 5.4f; p->z = 0.0f; }
void cConstPtrF()  { ext(); float * const c = &g.f; *c = 5.4f; g.z = 0.0f; }
void cRef()        { ext(); G &r = g; r.f = 5.4f; r.z = 0.0f; }
void cConstRef()   { ext(); const G &r = g; g.f = r.f2; g.z = 0.0f; }
void cHeld( int k ) { int v = val(); g.f = 5.4f; g.z = 0.0f; g.a = v + k; }
