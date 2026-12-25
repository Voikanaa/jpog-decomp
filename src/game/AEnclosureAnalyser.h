#pragma once

#include "game/AHQualities.h"

// Rates what visitors see of an enclosure (SimJP.exe). Not written yet: only what finished code uses.
class AEnclosureAnalyser
{
public:
	virtual ~AEnclosureAnalyser() = default;

	const AHQualities& GetCurrentQualities() const { return m_oQualities; }
	float GetExperienceScore();

protected:
	AHQualities m_oQualities;
};
