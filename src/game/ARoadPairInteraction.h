#pragma once

#include "game/ANamedAnimation.h"
#include "game/ASteerInteraction.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"

// Two units that meet on a road, turn to each other and both play an animation (SimJP.exe). Both steers have the
// interaction; only the first one's updates move it on.
class ARoadPairInteraction : public ASteerInteraction
{
public:
	ARoadPairInteraction(ASteerInteractionNode* node, ASteer* steer, ASteer* other);
	ARoadPairInteraction(const ARoadPairInteraction&) = delete;
	ARoadPairInteraction& operator=(const ARoadPairInteraction&) = delete;
	~ARoadPairInteraction() override;

	Toshi::TClass& GetClass() const override;
	void Update(float time, ASteer* steer) override;
	bool IsFinished(ASteer* steer) override;

	// False if the other unit can't join. The caller gives the interaction to the first steer.
	bool Create(ASteer* steer, ASteer* other, const ANamedAnimation& animation, const ANamedAnimation& otherAnimation);

	static Toshi::TClass m_sClass;

protected:
	void CancelInteraction(ASteer* steer) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	enum State : int // our names
	{
		STATE_MEETING,
		STATE_PLAYING,
		STATE_FINISHED
	};

	State m_eState = STATE_MEETING;
	ANamedAnimation m_oAnimation;
	ANamedAnimation m_oOtherAnimation;
	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
	Toshi::TManagedPtr<AUnitProxy> m_pOtherUnit;
};
JPOG_ASSERT_SIZE(ARoadPairInteraction, 0x30);
