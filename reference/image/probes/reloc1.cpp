// How bcc32 refers to a global of its own unit (reference/image/README.md, "The relocation table's order"):
// declared extern first (as a header would) and used, then defined, then used again; a global defined
// before any use; a static; a function-local static; a struct global's fields.
extern int gLate;
extern int gLateBss;

int useLateBefore()       { return gLate + gLateBss; }

int gLate = 5;            // _DATA
int gLateBss;             // _BSS

int useLateAfter()        { return gLate + gLateBss; }

int gEarly = 7;
static int sFile = 3;
int useEarly()            { static int sLocal = 9; return gEarly + sFile + sLocal; }

struct Settings { int a; float b; char name[ 8 ]; };
extern Settings gSettings;
int useSettingsBefore()   { return gSettings.a + (int) gSettings.b; }
Settings gSettings = { 1, 2.0f, "x" };
int useSettingsAfter()    { return gSettings.a + gSettings.name[ 1 ]; }

// A global of a class with a constructor (a Vector), declared extern first, then defined.
struct Counted { int n; int *p; Counted() : n( 0 ), p( 0 ) {} ~Counted() { delete p; } };
extern Counted gCounted;
int useCountedBefore()    { return gCounted.n; }
Counted gCounted;
Counted gCountedLate;
int useCountedAfter()     { return gCounted.n + gCountedLate.n; }
// A pointer global with an initialiser, declared extern first.
extern int *gPtr;
int usePtrBefore()        { return *gPtr; }
int *gPtr = &gEarly;
