#pragma once

#include "game/ABuildingParticles.h"
#include "game/AInteriorNetworkNames.h"
#include "game/ATreeManager.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorTemptation.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

class ABuildingAnimation;
class ABuildingExit;
class ACommonBuildingComponent;
class AInteriorLink;
class AInteriorNetwork;
class AKinematicsObstructionArray;
class ALensFlareParticles;
class ARoadPoint;
struct ATerrainFootprintObstructionData;
class AUnitAestheticBoostEffect;
class AUnitStaff;
class AVisComponent;
class AVisitorInterface;
class PProperties;

namespace jpog
{

namespace test
{
struct BuildingAccess;
} // namespace test

struct Helipad
{
	Toshi::TVector3 m_vPosition;
	Toshi::TVector3 m_vForward;
};

} // namespace jpog

// A building (SimJP.exe). What it can do is in its components, of which the first is an ACommonBuildingComponent. Units
// come in from a road at one of its exits, and walk along the paths of its interior networks. A building can consist of
// two, which are linked: the slave is a part that stands somewhere else, such as the other end of a lift.
class AUnitBuilding : public AVisibleUnit
{
public:
	enum BuildingType : int // our names
	{
		BUILDING_NORMAL,
		BUILDING_SLAVE
	};

	enum FacingDirection : int // our names
	{
		FACING_NEGATIVE_Z,
		FACING_POSITIVE_X,
		FACING_POSITIVE_Z,
		FACING_NEGATIVE_X,
		FACING_STRAIGHT_COUNT,
		FACING_DIAGONAL_FIRST = FACING_STRAIGHT_COUNT,
		FACING_COUNT = 8
	};

	enum OverrideStatus : int // why a building stays closed; our names
	{
		OVERRIDE_PLAYER = 1,
		OVERRIDE_DAMAGED = 2,
		OVERRIDE_CLOSED = 7 // any of these
	};

	AUnitBuilding();
	~AUnitBuilding() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	AUnitOrders* GetOrders() override;
	AGameDialog* GetDialog() const override;
	void GetStats(Statistic* statistics, float* values, unsigned int* count, int max) const override;
	void InitialiseUnit(const Toshi::TVector3& position, const Toshi::TVector3& facing) override;
	bool LoadUnitVariables() override;
	bool DoesHaveUnitCountIdentifier() override;
	void SetUnitCountIdentifier(unsigned int identifier) override;
	unsigned int GetUnitCountIdentifier() override;
	bool IsUnitDead() const override;
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override; // less than 0 is everything
	void HealUnit(float amount, UnitHealType type, AUnit* healer) override;
	bool IsSerialiseable() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	void AddToTerrainScore() override;
	void SetLightingNode(Toshi::TLightingNode* node) override;
	bool OnCreate() override;
	void OnDestroy() override;
	AAccessorTable* GetAccessorTable() override;
	void SerialiseSteeringObject(ASaveData& data) override;
	void DeserialiseSteeringObject(ASaveData& data) override;
	void SetVisible(bool isVisible) override;
	void SetRender(bool isRendered) override;
	void FillAccessorCollection(AAccessorCollection& collection) override;

	// With the linked building.
	virtual bool IsBuildingFull() const;
	virtual bool IsBuildingComponentFull(AUnitComponent& component) const;
	virtual float GetBuildingComponentPopulationRatio(AUnitComponent& component) const;
	virtual float RespondToDrive(AUnit& unit, unsigned char& drive);
	virtual void SatisfiedDrive(unsigned char& drive);
	virtual void AssignStaff(AUnitStaff* staff);
	virtual void UnAssignStaff(AUnitStaff* staff);
	virtual bool AreVisitorsAllowed();
	virtual AKinematicsObstructionArray* GetKinematicsObstructionArray();
	virtual void ApplyVisitorAtBuildingEffect(AVisitorInterface* visitor); // who passes by
	// What the player has to do after placing the building.
	virtual bool HasPostCreatedGameState();
	virtual void SwitchToPostCreatedGameState();

	BuildingType GetBuildingType();
	AUnitBuilding* GetLinkedBuilding(); // or null
	AUnitBuilding* GetMasterBuilding(); // itself, or the one that it is a slave of
	static void TSTDCALL LinkBuildings(AUnitBuilding& first, AUnitBuilding& second);

	void SetPosition(const Toshi::TVector3& position); // these two do nothing
	void SetFacing(const Toshi::TVector3& facing);
	static const Toshi::TVector3& TSTDCALL ConvertFacingToVector(FacingDirection facing);
	static FacingDirection TSTDCALL ConvertVectorToFacing(const Toshi::TVector3& direction); // the closest
	const Toshi::TVector2& GetHalfFootPrint();
	Toshi::TVector2 GetFootPrintCentre();
	int GetUIFootPrintX(); // in blocks of the terrain, the way the building stands
	int GetUIFootPrintY();
	bool IsSteeringObstructed(unsigned int x, unsigned int z); // whether the cell of the building blocks units
	Toshi::TVector2 GetRestPoint();                            // where safari cars wait
	void GetHelipadPosition(Toshi::TVector3& position, Toshi::TVector3& forward, int index) const;
	bool IsBuildingOnFence();

	ACommonBuildingComponent* GetCommonBuildingComponent();
	const ACommonBuildingComponent* GetCommonBuildingComponent() const;
	float GetHealthRatio();
	bool IsPerfectHealth();
	bool IsDamagedStopWorking(); // below half of its health
	void SendDamageReminderEvent();
	void SendBuildingEvent(int event);
	static void TSTDCALL TriggerDamagedStopWorkingPopup();

	// Whether it is open.
	bool IsBuildingClosed();
	bool SetBuildingClosed(bool isClosed); // false if it has to stay closed
	bool IsForcedClosed();
	void SetOverrideFlag(OverrideStatus flag);
	void ClearOverrideFlag(OverrideStatus flag); // opens it if that was the last one
	bool IsOverrideFlagSet(OverrideStatus flag);
	unsigned char GetOverrideFlags();

	// Exits. These give null if there is none.
	int GetMaxBuildings(); // the number of exits
	ABuildingExit* GetBuildingExitForIndex(int index);
	ABuildingExit* GetBuildingExitForRoad(const ARoadPoint& point);
	int GetBuildingExitIndexForRoad(const ARoadPoint* point) const; // or -1
	const ARoadPoint* GetRoadPointForNetwork(AInteriorNetworkNames::NetworkTypes network);
	ARoadPoint* GetFirstRoadPoint() const;
	ARoadPoint* GetRandomRoadPoint() const;
	bool IsConnectedToRoad() const;
	bool ShouldAddTemptationForRoadPoint(ARoadPoint* point);

	// Units inside.
	AInteriorNetwork& GetInteriorNetworkForIndex(int index);
	AInteriorNetwork* GetInteriorNetworkForType(AInteriorNetworkNames::NetworkTypes type); // or null
	// Where the n-th path of the network that begins at an exit starts; false if there is none.
	bool GetPathStartOrientation(AInteriorNetworkNames::NetworkTypes network, int index, Toshi::TVector3& position,
	                             Toshi::TVector3& direction);
	bool UnitEnterBuildingFromRoad(AUnit& unit, AInteriorNetworkNames::NetworkTypes network);
	bool UnitEnterBuildingNetwork(AUnit& unit, AInteriorNetworkNames::NetworkTypes network, int index);
	bool UnitEnterBuildingNetworkPath(AUnit& unit, AInteriorNetworkNames::NetworkTypes network, int path);
	void UnitExitBuilding(AUnit& unit, LeaveBuildingReason reason);
	void RemoveAllUnitsFromBuilding(LeaveBuildingReason reason);
	void RemoveAllUnitsFromBuildingNetwork(LeaveBuildingReason reason, AInteriorNetworkNames::NetworkTypes network);
	// All except those in the network.
	void RemoveAllUnitsFromBuildingExempt(LeaveBuildingReason reason, AInteriorNetworkNames::NetworkTypes network);

	// Visitors.
	const AVisitorTemptation& GetTemptation() const;
	void UpdateBuildingTemptations();
	// How much the visitor wants to go in, and to which component; -1 if not at all.
	float ConsiderEnteringBuilding(AVisitorInterface& visitor, AVisComponent*& component);
	void VisitorRejectsBuilding(AVisitorInterface& visitor, AVisComponent* component);

	ABuildingAnimation& GetBuildingAnimation(int index);
	int GetBuildingAnimIndexForAnimName(const Toshi::TCString& name); // or -1
	Toshi::TQList<ATreeManager::ATreeNode>& GetTreeList();
	Toshi::TNodeList<ABuildingParticlesNode>& GetBuildingParticles();

	// Filters for AUnitHash.
	static bool TSTDCALL MatchIsBuilding(AUnit* unit);
	static bool TSTDCALL MatchIsNotBuilding(AUnit* unit);

	static AUnitOrders* TSTDCALL StaticGetOrders();
	bool IsOrderAllowed_StructureSummary();
	bool ExecuteOrder_StructureSummary();

	// For the accessors.
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	void GetBuildingHeading(PPropertyValue& value);
	void GetAestheticEffectMonthlyCost(PPropertyValue& value);
	void GetAestheticEffectActive(PPropertyValue& value);
	void SetAestheticEffectActive(const PPropertyValue& value);
	void JumpToLinkedBuilding(const PPropertyValue& value); // if the camera follows this one

protected:
	void Imp_UpdateControl(float time) override;
	void Imp_UpdateAesthetics(float time) override;
	Toshi::TLString Imp_GetScreenName() const override; // with its number
	ARootState* CreateJumpToUnitState() override;
	void OnRenderChange(bool isRendered) override;
	void GetSceneGraphType(bool& hasShadow, int& kind) override;

	virtual void InitialiseBuilding(const Toshi::TVector3& position, FacingDirection facing);
	virtual void InitialiseUnitSpecific();
	virtual void DenitialiseUnitSpecific(); // the original's spelling
	virtual void AttachPaths(FacingDirection facing);
	virtual void AttachSafariPaths(FacingDirection facing);
	virtual void DetermineRelativeRoadPosition(int exit, Toshi::TVector2& position, FacingDirection facing);
	virtual void PostBuildingClearRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	virtual void OnDamagedStopWorkingStateChanged(bool isWorking);
	// Takes up the place of the building in the terrain, or frees it.
	virtual void PlaceFootPrintUIFlags(bool isPlaced, FacingDirection facing);

private:
	virtual void DeInitialise();

protected:
	static void TSTDCALL InsertOrders();

	static AUnitOrders* ms_poUnitOrders;
	static AAccessorTable sm_oAccessorTable;

private:
	friend class ADemolishState;
	friend struct jpog::test::BuildingAccess;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void SetBuildingData(const PProperties* properties);
	void CreateComponents(const PProperties* properties);
	void CreateBuildingExits(const PProperties* properties);
	void CreateInteriorNetworks(const PProperties* properties);
	void CreateBuildingAnimations(const PProperties* properties);
	void CreateBuildingTrees(); // where the model has bones named "t_<kind of tree>"
	void CreateParticleInfo(const PProperties* properties);
	void DestroyBuildingTrees();
	void InitLensFlares(bool isNew); // new ones fade in
	void UpdateHelipadList(const Toshi::TVector3& position, const Toshi::TVector3& facing);
	// From the file, turned to the direction; null if it has none.
	ATerrainFootprintObstructionData* LoadObstructionMask(FacingDirection facing);
	void ChangeHealth(int change);
	bool UnitEnterBuilding(AUnit& unit, ABuildingExit& exit, AInteriorLink& link);
	void SetLightingNodeAux(Toshi::TLightingNode* node);
	void LinkBuilding(AUnitBuilding& building);

	static constexpr int MAX_HELIPADS = 2;

protected:
	AVisitorTemptation m_oTemptation;

private:
	ABuildingExit* m_pExits;
	int m_iNumExits;
	AInteriorNetwork* m_pNetworks;
	int m_iNumNetworks;
	ABuildingAnimation** m_apAnimations;
	int m_iNumAnimations;
	Toshi::TVector2 m_vHalfFootPrint;
	int m_iUIFootPrintX;
	int m_iUIFootPrintY;
	BuildingType m_eBuildingType;
	Toshi::TManagedPtr<AUnitProxy> m_pLinkedBuilding;
	Toshi::TQList<ATreeManager::ATreeNode> m_oTrees; // not counted
	bool m_bAreTreesAdded;
	Toshi::TNodeList<ABuildingParticlesNode> m_oParticles;
	ALensFlareParticles* m_pLensFlares; // the particle system owns it
	unsigned int m_uiUnitCountIdentifier;
	int m_aiHelipadLocators[MAX_HELIPADS]; // -1 for none
	Toshi::TVector2 m_vRestPoint;
	bool m_bIsClosed;
	bool m_bIsOnFence;
	bool m_bIsDeserialising;
	float m_fTemptationTime; // since the last update
	AUnitAestheticBoostEffect* m_pAestheticEffect;
	Toshi::TVector2 m_vCentreOffset; // of the footprint
	unsigned char m_uiOverrideFlags;
	bool m_bAreVisitorsAllowed;
	Toshi::TArray<jpog::Helipad> m_aHelipads;
	FacingDirection m_eFacing;
};
