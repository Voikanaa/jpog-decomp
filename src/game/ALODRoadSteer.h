#pragma once

#include "game/ASteer.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class ARoadPath;

// Moves a visitor or a worker along the roads (SimJP.exe): from one road point to the next, either on a way to a
// building or without a goal. At each junction it has arrived, and the unit decides where to go.
class ALODRoadSteer : public ASteer
{
public:
	ALODRoadSteer();
	ALODRoadSteer(const ALODRoadSteer&) = delete;
	~ALODRoadSteer() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data, AUnit& unit, int lod) override;
	bool Deserialise(ASaveData& data, AUnit& unit, int lod) override;
	void PostDeserialiseLink() override;
	AUnit* GetTargetedUnit() const override; // the building it goes to
	bool DoesSupportSteerInteraction() override;
	ASteerInteraction* GetCurrentSteerInteraction() override;
	bool AssignSteerInteraction(ASteerInteraction* interaction) override; // false if it already has one
	bool CancelSteerInteraction() override;
	ASteerKinematics* GetSteerKinematics() override;

protected:
	bool Imp_Update(float time) override;
	bool Imp_HasArrived() const override;
	bool Imp_Command_SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing) override;
	bool Imp_Command_WanderPathfindingSpecific() override; // to a random neighbour
	bool Imp_Command_WanderLines() override;
	bool Imp_Command_SeekRandomly() override;
	bool Imp_Command_StandStill() override;
	bool Imp_Command_None() override;
	bool Imp_Command_SetTargetUnit(AUnit& unit, bool, bool, bool) override;
	bool Imp_Command_SetAvoidUnit(AUnit& unit, float distance, bool) override; // turns back; always returns false
	bool Imp_Command_MaintainDistance(AUnit& unit, float distance) override;
	bool Imp_Command_SeekActionPoint(const AUnit& unit, const AActionPoint& point, bool) override;
	bool Imp_Command_SeekDrive(unsigned char drive) override;
	bool Imp_Command_FaceDirection(const Toshi::TVector3& direction) override;
	bool Imp_Command_ConnectToRoadNetwork(ARoadPoint& point) override;
	bool Imp_Command_DisconnectFromRoadNetwork() override;
	bool Imp_Command_SetTargetRoadSegment(ARoadSegment& segment) override;
	bool Imp_Command_SetTargetBuilding(AUnitBuilding& building, AInteriorNetworkNames::NetworkTypes network) override;
	void Imp_Draw() override;
	void Imp_ChangedLOD(int lod) override;
	float Imp_GetCollisionRadius() override;
	void Imp_ClearTarget() override;
	bool Imp_SetPosition(const Toshi::TVector3& position) override; // to the closest road point, if there is one near
	bool Imp_Create(ASteer& other, int lod) override;
	bool Imp_Create(const ASteerTraits& traits, const Toshi::TVector3& position, int lod) override;
	void Imp_SetFacing(const Toshi::TVector3& facing) override;
	int Imp_GetMaxLOD() const override;
	void Imp_StartSteeringEffect() override;
	void Imp_StopSteeringEffect() override;
	bool Imp_IsOnRoadSegment(const ARoadSegment& segment) const override;
	void Imp_RoadSegmentInvalidated(const ARoadSegment* segment) override;
	void Imp_RoadPointInvalidated(const ARoadPoint* point) override;
	const ARoadPoint* Imp_GetCurrentRoadPoint() const override; // the last one
	const ARoadPoint* Imp_GetNextRoadPoint() const override;
	const ARoadSegment* Imp_GetCurrentRoadSegment() const override;

	const Toshi::TClass* GetKinematicsClassForLod(int lod);

private:
	enum Flags : unsigned char // our names
	{
		FLAG_ARRIVED = 1,
		FLAG_HAD_INTERACTION = 2, // it got one at the last road point, so not at the next one
		// Only for saving: what the steer has.
		FLAG_ROAD_POINT = 4,
		FLAG_SEGMENT = 8,
		FLAG_PATH = 0x10,
		FLAG_TARGET = 0x20,
		FLAG_INTERACTION = 0x40
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SeekRoadPoint(const ARoadPoint& point);
	void ProcessWanderNext();
	bool ProcessFollowPathNext(bool isNew); // false if the path is broken
	void Arrive();
	void PathBroken(bool isNew);
	static bool TSTDCALL IsDecisionPoint(const ARoadPoint& point);
	// The staff doesn't count.
	void DecrementSegmentPopulation(ARoadSegment* segment);
	void IncrementSegmentPopulation(ARoadSegment* segment);

	static const Toshi::TClass& scm_rKinematicsLOD_0;
	static const Toshi::TClass& scm_rKinematicsLOD_1;
	static const int scm_iMaxLOD;
	static const float scm_fSeekOffsetMin;
	static const float scm_fSeekOffsetVariety;

	ARoadSegment* m_pSegment;
	const ARoadPoint* m_pRoadPoint;
	ASteerKinematics* m_pKinematics;
	ARoadPath* m_pPath; // null while it wanders
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
	unsigned char m_uiFlags;
	Toshi::TManagedPtr<ASteerInteraction> m_pInteraction;
};

JPOG_ASSERT_SIZE(ALODRoadSteer, 0x34);
