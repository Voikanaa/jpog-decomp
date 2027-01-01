// Functions of SimJP.exe that finished classes call but that are not written yet. jpog.exe and the tests compile this
// file, the library jpog_game does not, so nothing here counts as done. Remove a function when the real one exists.

#include "game/AAnimBreakpoint.h"
#include "game/ADissolveState.h"
#include "game/AGameState.h"
#include "game/ALoadSaveState.h"
#include "game/AParkManager.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAlbumDialog.h"
#include "game/APhotoAnalyserDialog.h"
#include "game/ARootState.h"
#include "game/ATreeManager.h"
#include "game/AUnit.h"
#include "game/AUnitProxy.h"
#include "game/AVisRideComponent.h"
#include "game/AVisSafariComponent.h"
#include "game/AVisibleUnit.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"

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

// ?CreateState@ALoadSaveState@@SGPAV1@I@Z
ALoadSaveState* ALoadSaveState::CreateState(unsigned int)
{
	NotWritten("ALoadSaveState::CreateState");
}
