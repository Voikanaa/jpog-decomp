// The same as Unfinished.cpp, for functions of the park that the tests have doubles of (TestParkManagers.cpp).

#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "ppropertyparser/PPropertyValue.h"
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

// ?IsFossilGroundUnlocked@AMissionController@@QAE_NABVTPCString@Toshi@@@Z
bool AMissionController::IsFossilGroundUnlocked(const Toshi::TPCString&)
{
	NotWritten("AMissionController::IsFossilGroundUnlocked");
}

// ?IsMissionSiteB@AMissionController@@QBE_NH@Z
bool AMissionController::IsMissionSiteB(int) const
{
	NotWritten("AMissionController::IsMissionSiteB");
}

// ?IsWorldBuilderGame@AMissionController@@QAE_NXZ
bool AMissionController::IsWorldBuilderGame()
{
	NotWritten("AMissionController::IsWorldBuilderGame");
}

// ?GetParkEventSystem@AParkEventSystem@@SGPAV1@XZ
AParkEventSystem* AParkEventSystem::GetParkEventSystem()
{
	NotWritten("AParkEventSystem::GetParkEventSystem");
}

// ?AddEvent@AParkEventSystem@@QAEXH_NIM@Z
void AParkEventSystem::AddEvent(int, bool, unsigned int, float)
{
	NotWritten("AParkEventSystem::AddEvent");
}

// ?AddEvent@AParkEventSystem@@QAEXHABVPPropertyValue@@_NIM@Z
void AParkEventSystem::AddEvent(int, const PPropertyValue&, bool, unsigned int, float)
{
	NotWritten("AParkEventSystem::AddEvent");
}

// ?AddEvent@AParkEventSystem@@QAEXHABVPPropertyValue@@0_NIM@Z
void AParkEventSystem::AddEvent(int, const PPropertyValue&, const PPropertyValue&, bool, unsigned int, float)
{
	NotWritten("AParkEventSystem::AddEvent");
}

// ?AddEvent@AParkEventSystem@@QAEXHABVPPropertyValue@@00_NIM@Z
void AParkEventSystem::AddEvent(int, const PPropertyValue&, const PPropertyValue&, const PPropertyValue&, bool,
                                unsigned int, float)
{
	NotWritten("AParkEventSystem::AddEvent");
}

// ?GetCurrent10Rating@AParkInfo@@QBEHXZ
int AParkInfo::GetCurrent10Rating() const
{
	NotWritten("AParkInfo::GetCurrent10Rating");
}

// ?UpdateFinancialQuarter@AParkInfo@@QAEXXZ
void AParkInfo::UpdateFinancialQuarter()
{
	NotWritten("AParkInfo::UpdateFinancialQuarter");
}

// ?UpdateThroughput@AParkInfo@@QAEXXZ
void AParkInfo::UpdateThroughput()
{
	NotWritten("AParkInfo::UpdateThroughput");
}
