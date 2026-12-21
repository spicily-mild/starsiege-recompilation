//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#ifndef _MAIN_H_
#define _MAIN_H_

#include "gwMain.h"
#include "simGame.h"

class EarthSiegeGame: public SimGame
{
public:   
   void init();
   virtual void endFrame();
};

class ESMain: public GWMain
{
private:
	EarthSiegeGame *game;
   HANDLE hSem;
public:
	ESMain();
	~ESMain();
	bool initApplication();
	int  messageLoop();
	void onIdle();
	void onExit();
	bool initInstance();
   bool startGame();

};

#endif
