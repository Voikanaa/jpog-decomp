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

	class MovieFinishedEvent;
};
