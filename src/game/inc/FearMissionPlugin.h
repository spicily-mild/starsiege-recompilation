#ifndef _FEARMISSIONPLUGIN_H_
#define _FEARMISSIONPLUGIN_H_

#include <simConsolePlugin.h>

class FearMissionPlugin : public SimConsolePlugin
{
	enum CallbackID
	{
		Create,
      RegisterType,
      SetGrabMask,
      SetPlaceMask,
      SetDefaultPlaceMask,
      GetConsoleOptions,
      ObjectToCamera,
      CameraToObject,
      ObjectToSC,
      CreateObject,

      onSelected,
      onUnselected,
      onSelectionCleared,
      onUseTerrainGrid,

      //
      PlaceBookmark,
      GotoBookmark,

      //
      DeleteSelection,
      CopySelection,
      CutSelection,
      PasteSelection,
      PasteFile,
      DuplicateSelection,
      CreateGroup,
      DropSelection,

      Undo,
      Redo,
      Save,

      MissionLight,
      RebuildCommandMap,
	};

public:
	void init();
	const char * consoleCallback( CMDConsole *, int id, int argc, const char *argv[] );
};

#endif
