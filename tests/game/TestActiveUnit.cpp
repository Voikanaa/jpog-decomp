#include "game/TestActiveUnit.h"

const jpog::ActiveUnitInfo& jpog::GetActiveUnitInfo(const AActiveUnit& unit)
{
	return unit;
}

const jpog::ActiveUnitInfo* jpog::FindDinosaur(unsigned int id)
{
	return test::g_pRival != nullptr && test::g_pRival->m_oUnit.GetUID() == id ? test::g_pRival : nullptr;
}
