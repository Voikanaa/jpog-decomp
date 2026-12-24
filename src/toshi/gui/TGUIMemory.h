#pragma once

#include "common/abi.h"
#include "toshi/kernel/memory/TPile.h"

namespace Toshi
{

// The GUI's own allocator, for everything a TGUIInterface owns (TGuiInterface.dll).
void* TSTDCALL TGUINew(unsigned int size);
void TSTDCALL TGUIDelete(void* memory);
void TSTDCALL TGUISetUseMemoryPile(bool use);

class TGUIMemory
{
public:
	TGUIMemory& operator=(const TGUIMemory& other);

	// While set, TGUINew allocates from the pile, which is never freed (for the definition files).
	TGUI_DATA static bool ms_bAllocUsePile;
	TGUI_DATA static TPile ms_oMemoryPile;
};

} // namespace Toshi
