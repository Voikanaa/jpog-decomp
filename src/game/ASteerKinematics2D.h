#pragma once

#include "common/layout.h"
#include "game/ASteerKinematics.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector3.h"

class AKinematicsObstructionArray;
class ASaveData;
class ASteer;
class ASteerTraits;

// Moves a unit over the ground: it turns towards where it goes, and speeds up or slows down (SimJP.exe).
class ASteerKinematics2D : public ASteerKinematics
{
public:
	enum Flag : unsigned char // our names
	{
		FLAG_LOCKTOGROUND = 1,
		FLAG_PINNED = 2,
		FLAG_SEEKCONSTANT = 4
	};

	ASteerKinematics2D();
	~ASteerKinematics2D() override;

	Toshi::TClass& GetClass() const override;

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data, const ASteerTraits& steerTraits) override;
	bool Create(const Toshi::TVector3& position, const Toshi::TVector3& facing, const ASteerTraits& traits,
	            float speed) override;
	bool Create(ASteer& steer) override;
	const Toshi::TVector3& GetPosition() override;
	Toshi::TVector3 GetVelocity() override;
	const Toshi::TVector3& GetFacingDir() override;
	const Toshi::TVector3& GetMovementDir() override;
	float GetSpeed() override;
	float GetDesiredSpeed() override;
	float GetAngularVelocity() override;
	const Toshi::TVector3& GetSeekTarget() override;
	bool IsFacingAtDesiredFacing() override;
	void Halt() override;
	void Update(float time, AKinematicsObstructionArray* obstructions) override;
	bool Seek(const Toshi::TVector3& target) override;
	bool SeekFacing(const Toshi::TVector3& target, const Toshi::TVector3&, float toleranceSquared,
	                float minimumSquared) override;
	bool SetPosition(const Toshi::TVector3& position) override;
	void SetFacing(const Toshi::TVector3& facing) override;
	void SetSpeed(float speed) override;
	void SetDesiredSpeed(float desiredSpeed) override;
	void SetDesiredMovementDir(const Toshi::TVector3& desiredMovementDir) override;
	void SetLockToGround(bool isLocked) override;
	void SetPinnedPosition(bool isPinned) override;
	bool SetSeekOffset(float seekOffset) override;
	void SetSeekConstant(const Toshi::TVector3& target) override;
	void CancelSeekConstant() override;
	bool IsSeekingConstant() override;

	static Toshi::TClass m_sClass;

private:
	static const float scm_fConsistantTimeDelta;
	static const float scm_fMinTimeDelta;
	static const float scm_fSeekConstantMovementThreshold;
	static const float scm_fSplitTimeDelta;
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TVector3 m_oPosition;
	Toshi::TVector3 m_oFacing;
	float m_fSpeed;
	float m_fDesiredSpeed;
	Toshi::TVector3 m_oDesiredFacing;
	float m_fRemainingDelta; // time that the last update left over
	unsigned char m_uiFlags;
	float m_fSeekOffset; // how far to the side of a target to go
	Toshi::TVector3 m_oSeekTarget;
};

JPOG_ASSERT_SIZE(ASteerKinematics2D, 0x4C);
