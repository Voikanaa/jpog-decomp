#pragma once

#include "game/AGameDialog.h"

// A message with buttons (SimJP.exe). Not written yet: only what finished code uses.
class AMessagePopup : public AGameDialog
{
public:
	static Toshi::TClass m_sClass;
};
