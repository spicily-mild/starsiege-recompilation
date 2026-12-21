//
// ssDelegateRegistrations.cpp -- the original translation unit that registers the shell's SimGui delegates (their persistent tags).
//
// The original file name is unknown; this name is descriptive.
//
// Original extent (Starsiege.exe): 27 getClass stubs (Host, Join, Splash, Options, MainMenu, Play, Dedicated,
// WaitRoom, RecPlayer, SPMain, Intro, Loading, VehLab, VehDepot, Omniweb, Profile, SaveLoad, Recruit, Debrief, SmkCin, MapView,
// InputConfig, Training, IRC, Scramble, TheTeam , Tutorial), the static-init/registration function
// (27 AbstractTaggedClass constructions in that order, then the 27 destructor calls in reverse), the RTTI records, the
// compiler's implicit destructors (Tutorial, TheTeam, Scramble, Training, InputConfig, SmkCin, Debrief, SaveLoad,
// Omniweb, VehDepot, VehLab, Loading, SPMain, RecPlayer, Dedicated, MainMenu, Options, Splash, Join, Host), the TaggedClass<> create/dump/
// initFields bodies and the TaggedClass<> destructors.
//
// This file holds all 27 registrations, in the original order (the order of the getClass stubs and of the static-init stores).
//
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include "hostDelegate.h"
#include <grdFile.h>
#include "joinDelegate.h"
#include "splashDelegate.h"
#include "optionsDelegate.h"
#include "mainMenuDelegate.h"
#include "playDelegate.h"
#include "dedicatedDelegate.h"
#include "waitRoomDelegate.h"
#include "introDelegate.h"
#include "profileDelegate.h"
#include "inputConfigDelegate.h"
#include "ircDelegate.h"
#include "ssSPMainDelegate.h"
#include "loadingDelegate.h"
#include "vehDepotDelegate.h"
#include "debriefDelegate.h"
#include "smkCinDelegate.h"
#include "ssMapViewDelegate.h"
#include "trainingDelegate.h"
#include "tutorialDelegate.h"
#include "vehLabDelegate.h"
#include "theTeamDelegate.h"
#include "recPlayerDelegate.h"
#include "saveLoadDelegate.h"
#include "recruitDelegate.h"
#include "omniwebDelegate.h"

//@WRITTEN 0x0052f284 SimGui::HostDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::HostDelegate, FOURCC( 'D', 'G', 'h', 'o' ) );

//@WRITTEN 0x0052f28c SimGui::JoinDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::JoinDelegate, FOURCC( 'D', 'G', 'j', 'o' ) );

//@WRITTEN 0x0052f294 SimGui::SplashDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::SplashDelegate, FOURCC( 'D', 'G', 's', 'p' ) );

//@WRITTEN 0x0052f29c SimGui::OptionsDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::OptionsDelegate, FOURCC( 'D', 'G', 'o', 'p' ) );

//@WRITTEN 0x0052f2a4 SimGui::MainMenuDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::MainMenuDelegate, FOURCC( 'D', 'G', 'm', 'm' ) );

//@WRITTEN 0x0052f2ac SimGui::PlayDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::PlayDelegate, FOURCC( 'D', 'G', 'p', 'y' ) );

//@WRITTEN 0x0052f2b4 SimGui::DedicatedDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::DedicatedDelegate, FOURCC( 'D', 'G', 'd', 'd' ) );

//@WRITTEN 0x0052f2bc SimGui::WaitRoomDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::WaitRoomDelegate, FOURCC( 'D', 'G', 'w', 'r' ) );

//@WRITTEN 0x0052f2c4 SimGui::RecPlayerDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::RecPlayerDelegate, FOURCC( 'D', 'G', 'r', 'p' ) );

//@WRITTEN 0x0052f2cc SimGui::SPMainDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::SPMainDelegate, FOURCC( 'D', 'G', 's', 's' ) );

//@WRITTEN 0x0052f2d4 SimGui::IntroDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::IntroDelegate, FOURCC( 'D', 'G', 'i', 'n' ) );

//@WRITTEN 0x0052f2dc SimGui::LoadingDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::LoadingDelegate, FOURCC( 'D', 'G', 'l', 'd' ) );

//@WRITTEN 0x0052f2e4 SimGui::VehLabDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::VehLabDelegate, FOURCC( 'D', 'G', 'v', 'l' ) );

//@WRITTEN 0x0052f2ec SimGui::VehDepotDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::VehDepotDelegate, FOURCC( 'D', 'G', 'v', 'p' ) );

//@WRITTEN 0x0052f2f4 SimGui::OmniwebDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::OmniwebDelegate, FOURCC( 'D', 'G', 'o', 'w' ) );

//@WRITTEN 0x0052f2fc SimGui::ProfileDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::ProfileDelegate, FOURCC( 'D', 'G', 'p', 'f' ) );

//@WRITTEN 0x0052f304 SimGui::SaveLoadDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::SaveLoadDelegate, FOURCC( 'D', 'G', 's', 'l' ) );

//@WRITTEN 0x0052f30c SimGui::RecruitDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::RecruitDelegate, FOURCC( 'D', 'G', 'r', 'c' ) );

//@WRITTEN 0x0052f314 SimGui::DebriefDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::DebriefDelegate, FOURCC( 'D', 'G', 'd', 'b' ) );

//@WRITTEN 0x0052f31c SimGui::SmkCinDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::SmkCinDelegate, FOURCC( 'D', 'G', 's', 'c' ) );

//@WRITTEN 0x0052f324 SimGui::MapViewDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::MapViewDelegate, SS_MAP_VIEW_DELEGATE_TAG );

//@WRITTEN 0x0052f32c SimGui::InputConfigDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::InputConfigDelegate, FOURCC( 'D', 'G', 'i', 'c' ) );

//@WRITTEN 0x0052f334 SimGui::TrainingDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TrainingDelegate, FOURCC( 'D', 'G', 't', 'n' ) );

//@WRITTEN 0x0052f33c SimGui::IRCDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::IRCDelegate, FOURCC( 'D', 'G', 'i', 'r' ) );

//@WRITTEN 0x0052f344 SimGui::ScrambleDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::ScrambleDelegate, FOURCC( 'D', 'G', 's', 'b' ) );

//@WRITTEN 0x0052f34c SimGui::TheTeamDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TheTeamDelegate, FOURCC( 'D', 'G', 't', 't' ) );

//@WRITTEN 0x0052f354 SimGui::TutorialDelegate::getClass
IMPLEMENT_PERSISTENT_TAG( SimGui::TutorialDelegate, FOURCC( 'D', 'G', 't', 'u' ) );

// The compiler's implicit destructors, emitted at the end of this unit (no source body).  Each marker is followed by comments only, so it
// binds to no definition; original order and address:
//@WRITTEN 0x005304b8 SimGui::TutorialDelegate::~TutorialDelegate
// 37 bytes: SimObject's destructor and the deleting-flag test.
//
//@WRITTEN 0x005304e0 SimGui::TheTeamDelegate::~TheTeamDelegate
// 49 bytes: the picture vector, SimObject's destructor and the deleting-flag test.
//
//@WRITTEN 0x00530514 SimGui::ScrambleDelegate::~ScrambleDelegate
// 67 bytes: the palette release (Resource<GFXPalette>::unlock inline), SimObject's destructor and the deleting-flag test.
//
//@WRITTEN 0x00530558 SimGui::TrainingDelegate::~TrainingDelegate
// 50 bytes: the mission vector, SimObject's destructor and the deleting-flag test.
//
//@WRITTEN 0x005306f0 SimGui::SmkCinDelegate::~SmkCinDelegate
// 37 bytes.
//
//@WRITTEN 0x005307e8 SimGui::SaveLoadDelegate::~SaveLoadDelegate
// 37 bytes.
//
//@WRITTEN 0x00530810 SimGui::OmniwebDelegate::~OmniwebDelegate
// 37 bytes.
//
//@WRITTEN 0x00530838 SimGui::VehDepotDelegate::~VehDepotDelegate
// 37 bytes.
//
//@WRITTEN 0x00530860 SimGui::VehLabDelegate::~VehLabDelegate
// 37 bytes.
//
//@WRITTEN 0x00530888 SimGui::LoadingDelegate::~LoadingDelegate
// 37 bytes.
//
//@WRITTEN 0x005308b0 SimGui::SPMainDelegate::~SPMainDelegate
// 67 bytes: the palette release (Resource<GFXPalette>::unlock inline), SimObject's destructor and the deleting-flag test.
//
//@WRITTEN 0x005308f4 SimGui::RecPlayerDelegate::~RecPlayerDelegate
// 37 bytes.
//
//@WRITTEN 0x0053091c SimGui::DedicatedDelegate::~DedicatedDelegate
// 37 bytes.
