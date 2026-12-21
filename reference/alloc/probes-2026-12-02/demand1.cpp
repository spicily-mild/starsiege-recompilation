// The statement demand (0x40f2dc, the word +6 the colouring reads as bits 6-9): run with nodes2 (scratch) or
// `ssm alloc --ranges`.  Each function links a list of node pointers through an index vector, the link loop of
// Vehicle::buildDamageRegionNodeTables, in one construct.
struct VI { int n; int cap; int x; int *data; int size() const { return n; } int &operator[]( int i ) { return data[ i ]; } };
struct Node { char pad[ 0x18 ]; Node *next; };
struct NL { int n; int c; int x; Node **data; };
struct SI { char pad[ 0x48 ]; NL nodes; Node *getNode( int i ) { return nodes.data[ i ]; } };
struct VV { int n; int cap; int x; VI **data; int size() const { return n; } VI *&operator[]( int i ) { return data[ i ]; } };
struct Def { char pad[ 0x184 ]; VV *aux; };
int ext( int );

struct V
{
   char pad[ 0x204 ];
   Def *def;
   char pad2[ 0x594 - 0x208 ];
   SI *si;
   void plain();
   void viaInline();
   inline void linkOne( VI *ids );
};

// the loop written in the function
void V::plain()
{
   Node *node;
   int id;
   for( int index = 0; def->aux->size() > index; index++ )
   {
      VI *ids = ( *def->aux )[ index ];
      id = ( *ids )[ 0 ];
      node = si->getNode( id );
      for( int i = 1; ids->size() > i; i++ )
      {
         id = ( *ids )[ i ];
         Node *next = si->getNode( id );
         node->next = next;
         node = next;
      }
   }
}

// the inner part an inline member: its parameter and locals are records of the inline's level
inline void V::linkOne( VI *ids )
{
   int id = ( *ids )[ 0 ];
   Node *node = si->getNode( id );
   for( int i = 1; ids->size() > i; i++ )
   {
      id = ( *ids )[ i ];
      Node *next = si->getNode( id );
      node->next = next;
      node = next;
   }
}

void V::viaInline()
{
   for( int index = 0; def->aux->size() > index; index++ )
      linkOne( ( *def->aux )[ index ] );
}
