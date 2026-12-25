#pragma once

#include "toshi/kernel/TObject.h"

// The base of the dialogs in the game (SimJP.exe). Not written yet: only what finished code uses.
class AGameDialog : public Toshi::TObject
{
	friend class AUnitBuilding;

public:
	static Toshi::TClass m_sClass;

protected:
	virtual void UpdateFields() = 0; // not pure in the original
};
