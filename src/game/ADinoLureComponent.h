#pragma once

#include "game/AUnitComponent.h"

// A building that attracts dinosaurs with gas (SimJP.exe). Not written yet: only what finished code uses.
class ADinoLureComponent : public AUnitComponent
{
public:
	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void Command_EmitGasNow();
};
