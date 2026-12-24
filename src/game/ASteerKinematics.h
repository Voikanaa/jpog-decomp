#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector3.h"

class AKinematicsObstructionArray;
class ASaveData;
class ASteer;
class ASteerTraits;

// Where a unit is and how it moves (SimJP.exe). This one never moves; ASteer decides where to go.
class ASteerKinematics : public Toshi::TObject
{
public:
	ASteerKinematics();
	~ASteerKinematics() override;

	Toshi::TClass& GetClass() const override;

	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data, const ASteerTraits& traits);
	virtual bool Create(ASteer& steer); // continues the movement of another steer
	virtual bool Create(const Toshi::TVector3& position, const Toshi::TVector3& facing, const ASteerTraits& traits,
	                    float speed);

	virtual const Toshi::TVector3& GetPosition();
	virtual Toshi::TVector3 GetVelocity();
	virtual const Toshi::TVector3& GetFacingDir();
	virtual const Toshi::TVector3& GetMovementDir();
	virtual float GetSpeed();
	virtual float GetDesiredSpeed();
	virtual float GetAngularVelocity();
	virtual const Toshi::TVector3& GetSeekTarget();
	virtual bool IsFacingAtDesiredFacing();
	virtual void ReconstructExactPosition(Toshi::TVector3& position);
	virtual void ReconstructExactFacing(Toshi::TVector3& facing);
	virtual void Halt();
	virtual void Update(float time, AKinematicsObstructionArray* obstructions);
	virtual bool Seek(const Toshi::TVector3& target);
	virtual bool SeekFacing(const Toshi::TVector3& target, const Toshi::TVector3& facing, float, float);
	virtual bool SetPosition(const Toshi::TVector3& position);
	virtual void SetFacing(const Toshi::TVector3& facing);
	virtual void SetSpeed(float speed);
	virtual void SetDesiredSpeed(float speed);
	virtual void SetDesiredMovementDir(const Toshi::TVector3& direction);
	virtual void SetLockToGround(bool isLocked);
	virtual void SetPinnedPosition(bool isPinned);
	virtual void SetMaxTurnRate(float rate);
	virtual float GetMaxTurnRate();
	virtual bool SetSeekOffset(float offset);
	// Goes straight to a point at the current speed.
	virtual void SetSeekConstant(const Toshi::TVector3& target);
	virtual void CancelSeekConstant();
	virtual bool IsSeekingConstant();

	const ASteerTraits& GetTraits();
	float GetSpeedRatio(); // of the maximum speed
	float GetSpeedFromModifier(float modifier);
	void SetFullSpeed();

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	const ASteerTraits* m_pTraits;
};

JPOG_ASSERT_SIZE(ASteerKinematics, 8);

// Moves only in a straight line, without looking where: for units that are far from the camera.
class ASteerKinematicsSimple2D : public ASteerKinematics
{
public:
	ASteerKinematicsSimple2D();
	~ASteerKinematicsSimple2D() override;

	Toshi::TClass& GetClass() const override;

	bool Create(ASteer& steer) override;
	bool Create(const Toshi::TVector3& position, const Toshi::TVector3& facing, const ASteerTraits& traits,
	            float speed) override;

	const Toshi::TVector3& GetPosition() override; // the target or where the movement began, see below
	Toshi::TVector3 GetVelocity() override;        // always 0
	const Toshi::TVector3& GetFacingDir() override;
	const Toshi::TVector3& GetMovementDir() override;
	float GetSpeed() override;
	float GetDesiredSpeed() override;
	float GetAngularVelocity() override;
	const Toshi::TVector3& GetSeekTarget() override;
	// The movement only counts down the remaining distance. These work out the real values.
	void ReconstructExactPosition(Toshi::TVector3& position) override;
	void ReconstructExactFacing(Toshi::TVector3& facing) override;
	void Halt() override;
	void Update(float time, AKinematicsObstructionArray* obstructions) override;
	bool Seek(const Toshi::TVector3& target) override; // is there at once
	bool SeekFacing(const Toshi::TVector3& target, const Toshi::TVector3& facing, float, float) override;
	bool SetPosition(const Toshi::TVector3& position) override;
	void SetFacing(const Toshi::TVector3& facing) override;
	void SetSpeed(float speed) override;
	void SetDesiredSpeed(float speed) override;
	void SetDesiredMovementDir(const Toshi::TVector3& direction) override;
	void SetSeekConstant(const Toshi::TVector3& target) override;
	void CancelSeekConstant() override;
	bool IsSeekingConstant() override;
	virtual class ASteerFacing* GetFacing(); // null

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void ProcessMovementToTarget(float time); // does nothing

	static const float scm_fMaxDTime;
	static const float scm_fDefaultSpeedRatio;

	float m_fRemainingDistance; // to the target
	float m_fSpeed;
	Toshi::TVector3 m_oPosition;
	Toshi::TVector3 m_oTarget;
};

JPOG_ASSERT_SIZE(ASteerKinematicsSimple2D, 0x28);
