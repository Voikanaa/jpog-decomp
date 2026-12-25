#pragma once

#include "common/layout.h"
#include "game/AScrollingState.h"
#include "game/AUnitProxy.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AUnit;

// The camera follows a unit (SimJP.exe). It ends when the unit is gone.
class AFollowState : public AScrollingState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	explicit AFollowState(Toshi::TManagedPtr<AUnitProxy> unit);
	~AFollowState() override;

	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override; // goes on with the unit that is selected by now
	void OnDeactivate() override;
	void FlushUnitProxy() override;

	virtual void SetSelectedUnit(AUnit* unit); // not one that is about to go
	virtual AUnit* GetSelectedUnit();          // or null

protected:
	virtual void UpdateSelection(); // after another unit is selected

	int m_iUnused60 = 0; // our names; the original never sets these two
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
	int m_iUnused68 = 0;
};

JPOG_ASSERT_SIZE(AFollowState, 0x6C);
