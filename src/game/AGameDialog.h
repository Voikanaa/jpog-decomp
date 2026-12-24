#pragma once

#include "toshi/kernel/TObject.h"

// The base of the dialogs in the game (SimJP.exe). Not written yet: only what finished code uses.
class AGameDialog : public Toshi::TObject
{
public:
	static Toshi::TClass m_sClass;
};
