#pragma once

#include "game/AUnitComponent.h"

// A building that keeps dinosaurs away (SimJP.exe). Not written yet: only what finished code uses.
class AAvoidBeaconComponent : public AUnitComponent
{
public:
	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void SetInstantRecharge(bool isInstant);
	bool IsDamaged() const;
};
