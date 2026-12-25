#pragma once

#include "game/AGameDialog.h"

class AUnit;

// The list of all buildings (SimJP.exe). Not written yet: only what finished code uses.
class AStructureSummaryDialog : public AGameDialog
{
public:
	void SelectStructure(const AUnit* structure);

	static Toshi::TClass m_sClass;
};
