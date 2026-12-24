// What only jpog.exe defines so far, so that the tests link. Remove a function when its class is in jpog_game.

#include "game/AGUISystem.h"
#include "game/ASoundManager.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/containers/TManagedPtr.h"

#include <cstdio>
#include <cstdlib>

#if defined(_MSC_VER)
#pragma warning(disable : 4722) // destructors that never return
#endif

namespace
{

[[noreturn]] void NotWritten(const char* name)
{
	std::fprintf(stderr, "%s is not written yet\n", name);
	std::abort();
}

} // namespace

// ?GetGUISystem@AGUISystem@@SGPAV1@XZ
AGUISystem* AGUISystem::GetGUISystem()
{
	NotWritten("AGUISystem::GetGUISystem");
}

// ?GetScreen@AGUISystem@@QBEPAVTGUIScreen@Toshi@@XZ
Toshi::TGUIScreen* AGUISystem::GetScreen() const
{
	NotWritten("AGUISystem::GetScreen");
}

// ?GetGUIInterface@AGUISystem@@QBE?AV?$TManagedPtr@VTGUIInterface@Toshi@@@Toshi@@XZ
Toshi::TManagedPtr<Toshi::TGUIInterface> AGUISystem::GetGUIInterface() const
{
	NotWritten("AGUISystem::GetGUIInterface");
}

// ?FindSampleByEnumName@ASoundManager@@SGHPBD@Z
int ASoundManager::FindSampleByEnumName(const char*)
{
	NotWritten("ASoundManager::FindSampleByEnumName");
}

// ?PlaySound@ASoundManager@@QAEHH@Z
int ASoundManager::PlaySound(int)
{
	NotWritten("ASoundManager::PlaySound");
}
