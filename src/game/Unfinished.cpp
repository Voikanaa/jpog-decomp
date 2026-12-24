// Functions of SimJP.exe that finished classes call but that are not written yet. jpog.exe and the tests compile this
// file, the library jpog_game does not, so nothing here counts as done. Remove a function when the real one exists.

#include "game/AFSM.h"
#include "game/AUnitBehaviour.h"

#include <cstdio>
#include <cstdlib>

namespace
{

[[noreturn]] void NotWritten(const char* name)
{
	std::fprintf(stderr, "%s is not written yet\n", name);
	std::abort();
}

} // namespace

// ?PopCall@AUnitBehaviour@@QAEPAUAFSMState@@XZ
AFSMState* AUnitBehaviour::PopCall()
{
	NotWritten("AUnitBehaviour::PopCall");
}

// ?PushCall@AUnitBehaviour@@QAEXPAUAFSM@@PAUAFSMState@@@Z
void AUnitBehaviour::PushCall(AFSM*, AFSMState*)
{
	NotWritten("AUnitBehaviour::PushCall");
}
