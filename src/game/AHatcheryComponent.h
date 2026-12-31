#pragma once

#include "game/AUnitComponent.h"

// The part of a building that hatches dinosaurs (SimJP.exe). Not written yet: only what finished code uses.
class AHatcheryComponent : public AUnitComponent
{
public:
	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool IsDinoProductionEnabled() const;

	// Our names; fields in the original.
	int GetSpeciesIndex() const;  // in the ADinoList, -1 for none
	int GetDinosaurCount() const; // that are still to hatch
};
