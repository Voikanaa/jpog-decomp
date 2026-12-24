#pragma once

#include "common/layout.h"
#include "game/AAnimationStates.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"

// A place on an object, relative to it, where others can do something with it, and from which side (SimJP.exe).
class AActionPoint : public Toshi::TNodeList<AActionPoint>::TNode
{
public:
	explicit AActionPoint(float maxApproachAngle = Toshi::TMath::PI,
	                      const Toshi::TVector3& relativePos = Toshi::TVector3::VEC_ZERO,
	                      const Toshi::TQuaternion& approach = Toshi::TQuaternion::IDENTITY);
	// Copies aren't in a list.
	AActionPoint(const AActionPoint& other);
	AActionPoint& operator=(const AActionPoint& other);
	virtual ~AActionPoint();

	// Allows an action; `valid` = false doesn't take it away again, as in the original.
	void SetAction(OBJECT_ANIM_STATES action, bool valid);
	bool IsActionValid(OBJECT_ANIM_STATES action) const;
	float GetMaxApproachAngle() const;
	void GetApproachDirection(Toshi::TVector3& direction) const;
	const Toshi::TVector3& GetRelativePos() const;

private:
	unsigned int m_uiActions; // a bit for each
	float m_fMaxApproachAngle;
	Toshi::TVector3 m_oRelativePos;
	Toshi::TQuaternion m_oApproach;
};

JPOG_ASSERT_SIZE(AActionPoint, 0x34);
