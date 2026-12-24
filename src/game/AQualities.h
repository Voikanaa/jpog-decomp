#pragma once

// What makes a visitor enjoy the park (SimJP.exe). Only the types so far; the class itself is saved with the game.
class AQualities
{
public:
	enum QualityTypes : int // our names, after scm_aszQualityTypeNames
	{
		QUALITY_VIOLENT,
		QUALITY_NON_VIOLENT,
		QUALITY_ENVIRONMENTAL,
		QUALITY_COUNT
	};
};
