#pragma once

#include "game/AHQualities.h"

// Rates what visitors see of an enclosure (SimJP.exe). Not written yet: only what finished code uses.
class AEnclosureAnalyser
{
public:
	virtual ~AEnclosureAnalyser() = default;

	const AHQualities& GetCurrentQualities() const { return m_oQualities; }
	float GetExperienceScore();
	// Of what it sees, for each of the four classes of dinosaurs.
	void GetClassSpeciesCount(int* const counts);
	void GetClassIndividualCount(int* const counts);

protected:
	AHQualities m_oQualities;
};
