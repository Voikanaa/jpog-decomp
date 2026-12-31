#pragma once

// Runs the game around the park: its states and movies (SimJP.exe). Not written yet: only what finished code uses.
class AGameController
{
public:
	enum SCENEGRAPHMODELGROUPS : int; // see jpog::SceneLights
	enum MOVIE : int
	{
		MOVIE_NONE = 11 // our name
	};

	enum GAMESYSTEMS : int // that missions can switch off; our names
	{
		GAMESYSTEM_NONE = 0,
		GAMESYSTEM_DNA = 1,
		GAMESYSTEM_ECONOMY = 2,
		GAMESYSTEM_VISITORS = 4,
		GAMESYSTEM_CORPORATE = 8,
		GAMESYSTEM_BUILD_MENU = 0x10,
		GAMESYSTEM_ENCLOSURE_ANALYSER = 0x20,
		GAMESYSTEM_DNA_2 = 0x40,
		GAMESYSTEM_MAIL = 0x80
	};
	class MovieFinishedEvent;
};
