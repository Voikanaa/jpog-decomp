#pragma once

#include "game/ARootState.h"
#include "game/AUnitProxy.h"

class AGameDialog;

// Shows the dialog of the selected unit (SimJP.exe). Not written yet: only what finished code uses.
class AUnitInfoState : public ARootState
{
	friend class AUnit;
	friend class AUnitBuilding;

public:
	explicit AUnitInfoState(Toshi::TManagedPtr<AUnitProxy> unit);

	static Toshi::TClass m_sClass;

private:
	AGameDialog* m_pDialog; // can be null
};
