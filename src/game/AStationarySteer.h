#pragma once

#include "common/layout.h"
#include "game/ASteer.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector3.h"

class AActionPoint;
class ASaveData;
class ASteerTraits;
class AUnit;

// Steers a unit that stays where it is, such as a building (SimJP.exe).
class AStationarySteer : public ASteer
{
public:
	AStationarySteer();
	~AStationarySteer() override;

	Toshi::TClass& GetClass() const override;

	bool Serialise(ASaveData& data, AUnit& unit, int index) override;
	bool Deserialise(ASaveData& data, AUnit& unit, int index) override;
	void SetPosition(Toshi::TVector3& position) override;
	void GetPosition(Toshi::TVector3& position) override;
	Toshi::TVector3 GetPosition() override;
	void GetFacingDir(Toshi::TVector3& direction) override;
	Toshi::TVector3 GetFacingDir() override;
	void GetVelocity(Toshi::TVector3& velocity) override;
	Toshi::TVector3 GetVelocity() override;
	void GetMovementDir(Toshi::TVector3& direction) override;
	Toshi::TVector3 GetMovementDir() override;
	float GetSpeed() override;
	float GetSpeedRatio() override;
	float GetAngularVelocity() override;
	bool SetSeekOffset(float seekOffset) override;
	float GetSpeedFromModifier(float value) override;
	bool IsAvoidanceSteer() override;
	void SetSpeed(float speed) override;
	void SetDesiredSpeed(float desiredSpeed) override;
	void SetFacingDir(Toshi::TVector3& facingDir) override;
	bool Imp_Update(float value) override;
	bool Imp_HasArrived() const override;
	bool Imp_Command_SetTargetPoint(const Toshi::TVector3& position, const Toshi::TVector3* position2) override;
	bool Imp_Command_WanderPathfindingSpecific() override;
	bool Imp_Command_WanderLines() override;
	bool Imp_Command_SeekRandomly() override;
	bool Imp_Command_StandStill() override;
	bool Imp_Command_None() override;
	bool Imp_Command_SetTargetUnit(AUnit& unit, bool isSet, bool isSet2, bool isSet3) override;
	bool Imp_Command_SetAvoidUnit(AUnit& unit, float value, bool isSet) override;
	bool Imp_Command_MaintainDistance(AUnit& unit, float value) override;
	bool Imp_Command_SeekActionPoint(const AUnit& unit, const AActionPoint& actionPoint, bool isSet) override;
	bool Imp_Command_SeekDrive(unsigned char unsignedchar) override;
	bool Imp_Command_FaceDirection(const Toshi::TVector3& position) override;
	void Imp_Draw() override;
	void Imp_ChangedLOD(int index) override;
	float Imp_GetCollisionRadius() override;
	void Imp_ClearTarget() override;
	bool Imp_SetPosition(const Toshi::TVector3& position) override;
	bool Imp_Create(ASteer& steer, int index) override;
	bool Imp_Create(const ASteerTraits& steerTraits, const Toshi::TVector3& position, int index) override;
	void Imp_SetFacing(const Toshi::TVector3& facing) override;
	int Imp_GetMaxLOD() const override;
	void Imp_StartSteeringEffect() override;
	void Imp_StopSteeringEffect() override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// A unit asks for these before its place is known; the original leaves them undefined.
	Toshi::TVector3 m_oPosition = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	Toshi::TVector3 m_oFacing = Toshi::TVector3(0.0f, 0.0f, 0.0f);
};

JPOG_ASSERT_SIZE(AStationarySteer, 0x30);
