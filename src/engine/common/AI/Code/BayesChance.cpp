//------------------------------------------------------------------------------
//
// Description:   Base class for Bayesian Network Node object used in AI
//    
// $Workfile$     Bayes.cpp
// $Revision$
// $Author  $     Louie McCrady
// $Modtime $
//               (c) Copyright 1997, 1998, Dynamix Inc.   All rights reserved.
//
//------------------------------------------------------------------------------

#include "BayesChance.h"

//------------------------------------------------------------------------

//@WRITTEN 0x006b4c78 ChanceNode::ChanceNode
ChanceNode::ChanceNode()
  : BayesNode()
{
   cpt = NULL;   
}   

//------------------------------------------------------------------------

//@WRITTEN 0x006b4c94 ChanceNode::~ChanceNode
ChanceNode::~ChanceNode()
{
   delete [] cpt;

//   for ( StateList::iterator itr=state.begin(); itr!=state.end(); itr++ )
//      delete (*itr);

   for ( iterator itr2=parents.begin(); itr2!=parents.end(); itr2++ )
      (*itr2)->delChild( this );

   for ( iterator itr3=children.begin(); itr3!=children.end(); itr3++ )
      (*itr3)->delParent( this );
}   

//------------------------------------------------------------------------

//@WRITTEN 0x006b4d10 ChanceNode::addChild
void ChanceNode::addChild( BayesNode *bn )
{
   children.push_back( bn );
   reset(false);
}

//------------------------------------------------------------------------

//@WRITTEN 0x006b4d44 ChanceNode::attachChild
void ChanceNode::attachChild( BayesNode *bn )
{
   children.push_back( bn );
}

//------------------------------------------------------------------------

//@WRITTEN 0x006b4d6c ChanceNode::attachParent
void ChanceNode::attachParent( BayesNode *bn )
{
   parents.push_back( bn );
}

//------------------------------------------------------------------------

//@WRITTEN 0x006b4d94 ChanceNode::delChild
void ChanceNode::delChild( BayesNode *bn )
{
   for ( iterator itr=children.begin(); itr!=children.end(); itr++ )
      if ( *itr == bn )
      {
         children.erase( itr );
         break;
      }
}

//------------------------------------------------------------------------

//@WRITTEN 0x006b4dfc ChanceNode::addParent
void ChanceNode::addParent( BayesNode *bn )
{
   parents.push_back( bn );
   reset(false);
}

//------------------------------------------------------------------------

//@WRITTEN 0x006b4e30 ChanceNode::delParent
void ChanceNode::delParent( BayesNode *bn )
{
   for ( iterator itr=parents.begin(); itr!=parents.end(); itr++ )
      if ( *itr == bn )
      {
         parents.erase( itr );
         reset(false);
         break;
      }
}

//------------------------------------------------------------------------

//@WRITTEN 0x006b4ea0 ChanceNode::setCP
void __cdecl ChanceNode::setCP( float val, ... )
{
   AssertFatal( parents.size(), avar("ChanceNode::setCP: Node has no CP table use setState for %s",name) );

   va_list  va;
   va_start( va, val );
   int index = va_arg( va,int );
   AssertFatal( index<state.size(), avar("ChanceNode::setCP:  Index state out of range for %s",name) );
   for ( iterator itr=parents.begin(); itr!=parents.end(); itr++ )
   {
      index *= ((ChanceNode*)(*itr))->numStates();
      int param = va_arg( va,int );
      AssertFatal( param<((ChanceNode*)(*itr))->numStates(), avar("ChanceNode::setCP:  Index state out of range for %s:%s",name,((ChanceNode*)*itr)->name) );
      index += param;
   }
   va_end( va );

   cpt[index] = val;
}   

//------------------------------------------------------------------------

//@WRITTEN 0x006b4ee8 ChanceNode::setCPVal
void ChanceNode::setCPVal( float val, int iState, int item )
{
   int numStates = parents.size()? 1:0;
   for ( iterator itr=parents.begin(); itr!=parents.end(); itr++ )
      numStates *= ((ChanceNode *)(*itr))->numStates();

   cpt[ iState*numStates + item ] = val;
}   

//------------------------------------------------------------------------

//@WRITTEN 0x006b4f3c ChanceNode::getCPVal
float ChanceNode::getCPVal( int iState, int item )
{
   int numStates = parents.size()? 1:0;
   for ( iterator itr=parents.begin(); itr!=parents.end(); itr++ )
      numStates *= ((ChanceNode *)(*itr))->numStates();

   return cpt[ iState*numStates + item ];
}   

//------------------------------------------------------------------------

//@WRITTEN 0x006b4f84 ChanceNode::evaluate
void ChanceNode::evaluate()
{
   pCPT = cpt;             // init ptr into the cpt      
   if ( parents.size() )   // is this node dependent?
      for ( int s=0; s<numStates(); s++ )
         if (!state[s]->flags.test(State::READ_ONLY) )
            setState( s, recursParent(0) );
         else
            recursParent(0);
}   

//------------------------------------------------------------------------

//@WRITTEN 0x006b4fe8 ChanceNode::recursParent
float ChanceNode::recursParent( int p )
{
   float ttl = 0;
   for ( int s=0; s<((ChanceNode*)parents[p])->numStates(); s++ )
      if ( p<parents.size()-1 )
         ttl += recursParent( p+1 ) * ((ChanceNode*)parents[p])->getState(s);
      else
         ttl += *pCPT++ *  ((ChanceNode*)parents[p])->getState(s);
   return ttl;
}   

//------------------------------------------------------------------------

//@WRITTEN 0x006b5074 ChanceNode::reset
bool ChanceNode::reset(bool notifyChildren)
{
   bool status = true;
   delete [] cpt;
   int nodes = state.size();  // number of states this node
   
   // for each parent node
   for ( iterator itr=parents.begin(); itr!=parents.end(); itr++ )
      nodes *= ((ChanceNode*)*itr)->numStates();

   cpt = new float[ nodes ];  // allocate a new CP table

   if ( cpt )
   {
      for ( int i=0; i<nodes; i++ )
         cpt[i] = 1.0;

      if ( notifyChildren )
         for ( iterator itr=children.begin(); itr!=children.end(); itr++ )
            status &= (*itr)->reset(false);
   }
   else
      status = false;

   return status;
}   

//------------------------------------------------------------------------

//@WRITTEN 0x006b5118 ChanceNode::read
Persistent::Base::Error ChanceNode::read(StreamIO &sio, int version, int user)
{
   Parent::read(sio,version,user);

   int   nodes;
   sio.read( &nodes );
   cpt = new float[ nodes ];  // allocate a new CP table
   sio.read( nodes*sizeof(float), cpt );

   // code here to read in conditional probability table
   return Persistent::Base::Ok;
}

//------------------------------------------------------------------------

//@WRITTEN 0x006b5174 ChanceNode::write
Persistent::Base::Error ChanceNode::write(StreamIO &sio, int version, int user)
{
   Parent::write(sio,version,user);

   int nodes = state.size();  // number of states this node
   
   // for each parent node
   for ( iterator itr=parents.begin(); itr!=parents.end(); itr++ )
      nodes *= ((ChanceNode*)*itr)->numStates();

   sio.write(nodes);
   sio.write( nodes*sizeof(float), cpt );

   // code here to write out conditional probability table
   return Persistent::Base::Ok;
} 
