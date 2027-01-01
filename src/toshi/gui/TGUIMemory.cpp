#include "toshi/gui/TGUIMemory.h"

#include "toshi/kernel/memory/TMemory.h"

namespace Toshi
{

bool TGUIMemory::ms_bAllocUsePile = false;
TPile TGUIMemory::ms_oMemoryPile(0x8000, 0x100000, 0);

TGUIMemory& TGUIMemory::operator=(const TGUIMemory&) = default;

void* TSTDCALL TGUINew(unsigned int size)
{
	if (TGUIMemory::ms_bAllocUsePile)
	{
		// The original returns null when the pile is full, and crashes then.
		if (void* memory = TGUIMemory::ms_oMemoryPile.RawAlloc(static_cast<int>(size), alignof(void*)))
			return memory;
	}
	return tmalloc(static_cast<int>(size), nullptr, -1);
}

void TSTDCALL TGUIDelete(void* memory)
{
	if (!TGUIMemory::ms_oMemoryPile.RawIsInside(memory))
		tfree(memory);
}

void TSTDCALL TGUISetUseMemoryPile(bool use)
{
	TGUIMemory::ms_bAllocUsePile = use;
}

} // namespace Toshi
