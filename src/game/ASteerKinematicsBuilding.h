#pragma once

#include "toshi/kernel/math/TVector3.h"

class ASteerFacing;

// Only a few accessors are left of this class in SimJP.exe, and nothing uses them. Its base is unknown.
class ASteerKinematicsBuilding
{
protected:
	virtual void Imp_SetLockToGround(bool lockToGround);
	virtual float Imp_GetAngularVelocity() const;
	virtual ASteerFacing* Imp_GetFacing();
	virtual const Toshi::TVector3& Imp_GetPosition() const;
	virtual float Imp_GetSpeed() const;

private:
	Toshi::TVector3 m_oPosition;
	float m_fSpeed;
	bool m_bLockToGround;
};
