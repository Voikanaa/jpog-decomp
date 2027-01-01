#pragma once

#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"

namespace jpog
{

// The unit that a part of the HUD tells about: the selected one or, without one, what the pointer is at.
class FollowedUnit
{
public:
	void SetSelected(Toshi::TManagedPtr<AUnitProxy> unit)
	{
		m_pSelected = unit;
		Choose();
	}
	void SetTarget(Toshi::TManagedPtr<AUnitProxy> unit)
	{
		m_pTarget = unit;
		Choose();
	}
	AUnit* Get() const { return m_pShown ? m_pShown->GetUnit() : nullptr; } // null if it doesn't exist any more

private:
	void Choose() { m_pShown = m_pSelected ? m_pSelected : m_pTarget; }

	Toshi::TManagedPtr<AUnitProxy> m_pShown;
	Toshi::TManagedPtr<AUnitProxy> m_pSelected;
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
};

} // namespace jpog
