#pragma once

#include "game/AInteriorPath.h"
#include "game/ASteer.h"
#include "game/ASteerInteraction.h"
#include "toshi/kernel/math/TVector3.h"

class ABuildingExit;
class AInteriorLink;

// Moves a unit inside a building (SimJP.exe): to the start of a path, along paths and to a road.
class ABuildingSteer : public ASteer
{
public:
	ABuildingSteer();
	~ABuildingSteer() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data, AUnit& unit, int lod) override;
	bool Deserialise(ASaveData& data, AUnit& unit, int lod) override;
	void PostDeserialiseLink() override;
	bool DoesSupportSteerInteraction() override;
	ASteerInteraction* GetCurrentSteerInteraction() override;
	bool AssignSteerInteraction(ASteerInteraction* interaction) override; // false if it already has one
	bool CancelSteerInteraction() override;
	ASteerKinematics* GetSteerKinematics() override;

	// For the path of the link, which starts at the exit. Continues the unit's movement, if it already has a steer.
	bool Create(AUnit& unit, int lod, AUnitBuilding& building, ABuildingExit& exit, AInteriorLink& link);

	AUnitBuilding& GetBuilding() const;
	AInteriorNetworkNames::NetworkTypes GetNetworkType();
	const ARoadPoint* GetExitRoadPoint() const; // to leave by; or null

protected:
	bool Imp_Update(float time) override;
	bool Imp_HasArrived() const override;
	bool Imp_Command_SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing) override;
	bool Imp_Command_WanderPathfindingSpecific() override;
	bool Imp_Command_WanderLines() override;
	bool Imp_Command_SeekRandomly() override;
	bool Imp_Command_StandStill() override;
	bool Imp_Command_None() override;
	bool Imp_Command_SetTargetUnit(AUnit& unit, bool, bool, bool) override;
	bool Imp_Command_SetAvoidUnit(AUnit& unit, float distance, bool) override;
	bool Imp_Command_MaintainDistance(AUnit& unit, float distance) override;
	bool Imp_Command_SeekActionPoint(const AUnit& unit, const AActionPoint& point, bool) override;
	bool Imp_Command_SeekDrive(unsigned char drive) override;
	bool Imp_Command_FaceDirection(const Toshi::TVector3& direction) override;
	void Imp_Draw() override;
	void Imp_ChangedLOD(int lod) override;
	float Imp_GetCollisionRadius() override;
	void Imp_ClearTarget() override;
	bool Imp_SetPosition(const Toshi::TVector3& position) override;
	bool Imp_Create(ASteer& other, int lod) override;
	void Imp_SetFacing(const Toshi::TVector3& facing) override;
	int Imp_GetMaxLOD() const override;
	void Imp_StartSteeringEffect() override;
	void Imp_StopSteeringEffect() override;
	bool Imp_IsInBuilding(const AUnit& building) const override;
	AUnitBuilding* Imp_GetCurrentlyInsideBuilding() const override;
	const ARoadPoint* Imp_GetCurrentRoadPoint() const override;

private:
	enum InteriorState : int // our names
	{
		STATE_ENTERING, // about to go to the start of the path
		STATE_TO_START,
		STATE_AT_START, // was put there
		STATE_WAITING,  // until the path is available
		STATE_ON_PATH,
		STATE_TO_ROAD,
		STATE_ON_ROAD
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool Imp_Create(const ASteerTraits& traits, const Toshi::TVector3& position, int lod) override;

	// Moves it along the path for `time`, which is then what was left at the end. `start` is where it was before.
	void UpdatePosition(float& time, const Toshi::TVector3& start);
	const Toshi::TClass* GetKinematicsClassForLod(int lod);
	void ProcessWander(float time); // does nothing

	static const Toshi::TClass& scm_rKinematicsLOD_0;
	static const Toshi::TClass& scm_rKinematicsLOD_1;
	static const int scm_iMaxLOD;
	static const float scm_fSpeedVariety; // not used

	ASteerKinematics* m_pKinematics;
	AUnitBuilding* m_pBuilding;
	ARoadPoint* m_pExitRoadPoint;
	AInteriorPath::AUserData m_oUser;
	InteriorState m_eState;
	Toshi::TVector3 m_vStartPosition; // where it was before the current path
	Toshi::TVector3 m_vStartDirection;
	Toshi::TManagedPtr<ASteerInteraction> m_pInteraction;
};

JPOG_ASSERT_SIZE(ABuildingSteer, 0x58);
