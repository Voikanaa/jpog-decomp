#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{
class TCString;
class TLightingNode;
class TVector3;
} // namespace Toshi

class AAccessorTable;
class AFlock;
class AGameDialog;
class AGeom;
class APerception;
class ARoadPoint;
class ARootState;
class ASaveData;
class ASteer;
class ASteerTraits;
class AUnit;
class AUnitBuilding;
class AUnitFactoryUnitType;
class AUnitHashRef;
struct AUnitIconNode;
class AUnitManager;
class AUnitNNPerception;
class AUnitOrders;
class PPropertyValue;

namespace jpog
{

// The proxy with which others refer to the unit.
const Toshi::TManagedPtr<AUnitProxy>& GetUnitProxy(const AUnit& unit);

} // namespace jpog

// Everything that is somewhere in the park and has a type from Data/Units (SimJP.exe): dinosaurs, visitors, vehicles,
// buildings, trees and more. Its steering says where it is.
class AUnit : public Toshi::TObject, public Toshi::TNodeList<AUnit>::TNode
{
	friend class AUnitFactory;
	friend class AUnitManager;

public:
	enum AUnitHashException : int;
	enum AUnitLOD : int; // level of detail; 0 is the nearest
	enum LeaveBuildingReason : int;
	enum LureType : int // our names, after the overrides in Units.dll
	{
		LURE_CARNIVORES,
		LURE_HERBIVORES,
		LURE_NONE
	};
	enum Statistic : int;
	enum UnitHealType : int;
	enum UnitHurtType : int;

	enum Flags : unsigned int // our names, after the functions; mostly from the types' "UnitFlags"
	{
		FLAG_DRINKABLE_WATER = 0x2,
		FLAG_WASTE = 0x4,
		FLAG_SELECTABLE = 0x8,
		FLAG_HASHING = 0x20,
		FLAG_CONTROL = 0x40,
		FLAG_MOVEMENT = 0x80,
		FLAG_AESTHETICS = 0x100,
		FLAG_DYING = 0x200,
		FLAG_TREE = 0x400,
		FLAG_DINOSAUR = 0x800,
		FLAG_HUMAN = 0x1000,
		FLAG_BUILDING = 0x2000,
		FLAG_STAFF = 0x4000,
		FLAG_VISITOR = 0x8000,
		FLAG_WALL = 0x10000,
		FLAG_VEHICLE = 0x20000,
		FLAG_FLATTEN_AT_TERRAIN = 0x40000,
		FLAG_LURE = 0x80000,
		FLAG_ACTIVE_UNIT = 0x200000,
		FLAG_WET_WEATHER_BIASED = 0x800000,
		FLAG_DRY_WEATHER_BIASED = 0x1000000,
		FLAG_STEERS_AS_VEHICLE = 0x2000000,
		FLAG_CANNOT_RUN = 0x4000000,
		FLAG_HELICOPTER = 0x8000000,
		FLAG_DEAD_COLLISION = 0x10000000
	};

	AUnit();
	AUnit(const AUnit&) = delete;
	AUnit& operator=(const AUnit&) = delete;
	~AUnit() override;

	Toshi::TClass& GetClass() const override;

	virtual AUnitOrders* GetOrders();
	virtual void SetSimLOD(AUnitLOD lod) = 0;
	virtual AUnitLOD GetSimLOD() const = 0;
	virtual AGameDialog* GetDialog() const; // from the type, or null

	// The values of the dialogs.
	virtual void GetStats(Statistic* statistics, float* values, unsigned int* count, int max) const;
	virtual void GetStatsEx(Statistic* statistics, float* values, unsigned int* count, int max) const;
	virtual bool GetIconType(unsigned int& icon, Toshi::TVector3& position, int& x, int& y, AUnitIconNode& node);
	virtual bool ShowDetailsIfInfoState();

	virtual void InitialiseUnit(const Toshi::TVector3& position, const Toshi::TVector3& facing);
	virtual const ASteerTraits* GetUnitSteerTraits();
	virtual unsigned char GetCurrentDrive() const = 0;
	// Whether the unit helps others with the drive, such as food against hunger.
	virtual bool DoesSatisfyDrive(unsigned char drive) const = 0;
	virtual bool DoesSatisfyAnyDrives(unsigned char drives) const = 0;
	virtual bool EatUnit(float amount);

	virtual void SetAnimatableTranslateDirect(const Toshi::TVector3& position);
	virtual void SetSize(float size);
	virtual void SetSizeDeltaIncr(float delta, float limit);
	virtual void SetSizeDeltaDecr(float delta, float limit);

	virtual APerception* GetPerception() const;
	virtual float GetVisibility() const;
	virtual float GetKillExpScore() const;
	virtual AFlock* GetFlock() const;
	virtual void SetFlock(AFlock* flock);
	virtual bool WantFlockImpulse() const;
	virtual unsigned short GetUnitFlagID() const;
	virtual bool IsPlaymate(unsigned short flagId) const;
	virtual bool IsPreferredPrey(unsigned short flagId) const;
	virtual bool WantThreatScale() const;

	virtual void SetUnitHashRef(AUnitHashRef* ref) = 0;
	virtual void SetHashTimeStamp(unsigned int time) = 0;
	virtual JPOG_CONST_RESULT unsigned int GetHashTimeStamp() const = 0;
	virtual AUnitHashRef* GetUnitHashRef() const = 0;
	virtual AUnitNNPerception* GetNNPerception() const = 0;
	virtual bool IsHashExclude() const = 0;
	virtual AUnitHashException SetHashException(AUnitHashException exception) = 0;
	virtual bool IsHashException() const = 0;

	virtual bool LoadUnitVariables();
	virtual JPOG_CONST_RESULT float GetVar(unsigned int index) const;
	virtual void SetVar(unsigned int index, float value);
	virtual const char* GetVarName(unsigned int index) const;
	virtual int GetTraitIndex(const Toshi::TCString& name); // -1 if there is none
	virtual int GetNumTraits() const;
	virtual void SetTrait(unsigned int index, float value);
	virtual float GetTrait(unsigned int index) const;

	// The number of the unit among those of its type, which some have.
	virtual bool DoesHaveUnitCountIdentifier();
	virtual void SetUnitCountIdentifier(unsigned int identifier);
	virtual unsigned int GetUnitCountIdentifier();
	virtual unsigned int GetUnitCountMaximum();

	virtual bool IsUnitDead() const;
	virtual const AGeom* GetCollisionGeom();
	virtual void RefreshCollisionGeom();
	virtual void UnitExitPark();
	virtual void UnitHasEnteredBuilding(AUnit& building);
	virtual void UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason);
	virtual void HurtUnit(float amount, UnitHurtType type, AUnit* attacker);
	virtual void HealUnit(float amount, UnitHealType type, AUnit* healer);
	virtual bool ChooseUnitToDie(AUnit* killer);
	virtual void UndoChooseUnitToDie();
	virtual bool IsUnitWaitingToDie() const;
	virtual bool IsUnitAttached() const;
	virtual void SetUnitIsAttached(bool isAttached);
	virtual float GetMusterRange();
	virtual void MakePanic(AUnit* cause);
	virtual void StopPanic();
	virtual bool IsWaitingToBeRescued();
	virtual bool SetBeingRescued();
	virtual bool IsBeingRescued();
	virtual bool SetRescued();
	virtual bool HasBeenRescued();

	virtual bool IsSerialiseable();
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);
	virtual void PostDeserialiseLink();
	virtual bool SerialiseTest();

	virtual bool MakeSick(unsigned int disease, float severity);
	virtual bool IsSick() const;
	virtual bool UpdateSickness(float time);
	virtual void BreakWall(const Toshi::TVector3& position, const Toshi::TVector3& direction);
	virtual bool IsCarnivoreLure();
	virtual bool IsHerbivoreLure();
	virtual void SetLureType(LureType type);
	virtual void AddToTerrainScore();
	virtual bool CanCheckForSteerInteraction();
	virtual void HaveAssignedSteerInteraction();
	virtual void SetUnitStuck(bool isStuck);
	virtual bool TransferControlJumpToUnit(); // selects the unit and moves the camera there; false if it is dying
	virtual void OnParkEmergencyModeChange(bool isEmergency);
	virtual void OnParkClosingChange(bool isClosing);
	virtual void SetLightingNode(Toshi::TLightingNode* node);
	virtual void RoadPointInvalidated(ARoadPoint* point);

protected:
	virtual bool OnCreate();
	virtual void OnPostCreate();
	virtual void OnDestroy();
	virtual void OnLODChange();
	virtual void Imp_UpdateControl(float time);
	virtual bool Imp_UpdateMovement(float time);
	virtual void Imp_UpdateAesthetics(float time);
	virtual Toshi::TLString Imp_GetScreenName() const;
	virtual void Imp_GetSteeringEffect(float time, Toshi::TVector3& velocity, Toshi::TVector3& force);
	virtual AAccessorTable* GetAccessorTable();
	virtual Toshi::TClass& GetSteerClass() const; // of the default steering
	virtual void LoadTraits();
	virtual void SerialiseSteeringObject(ASaveData& data);
	virtual void DeserialiseSteeringObject(ASaveData& data);
	virtual ARootState* CreateJumpToUnitState();
	virtual void DeleteComponents() = 0;

public:
	unsigned int GetUID() const;
	AUnitManager* GetUnitManager() const;
	AUnitFactoryUnitType* GetTypeInfo() const;
	void SetTypeInfo(AUnitFactoryUnitType* type);
	Toshi::TLString GetScreenName() const;
	void GetUnitCountIdentifierString(PPropertyValue& value);                             // "2/5"
	static AUnit* TSTDCALL GetUnitFromProxy(const Toshi::TManagedPtr<AUnitProxy>& proxy); // can be null

	void UpdateControl(float time);
	bool UpdateMovement(float time);
	void UpdateAesthetics(float time);

	ASteer* GetSteerPointer();
	ASteer& GetSteer();
	void SwitchToSteering(ASteer* steer); // takes it over
	void SwitchToDefaultSteering();
	bool SwitchSteeringClass(const Toshi::TClass& steerClass);
	void GetSteeringEffect(float time, Toshi::TVector3& velocity, Toshi::TVector3& force);
	void SetPosition(const Toshi::TVector3& position);
	void SetFacing(const Toshi::TVector3& facing);
	bool SetTargetPoint(const Toshi::TVector3& target, const Toshi::TVector3* facing);

	bool IsUnitInBuilding();
	AUnitBuilding* GetCurrentlyInsideBuilding(); // or null
	bool IsSameSpecies(const AUnit& unit) const;
	bool FlattenAtTerrainHeight() const;
	bool IsHelicopter() const;
	bool IsWetWeatherBiased() const;
	bool IsDryWeatherBiased() const;
	bool IsActiveUnit() const;
	bool IsLure() const;
	bool IsVehicle() const;
	bool IsWall() const;
	bool IsVisitor() const;
	bool IsStaff() const;
	bool IsBuilding() const;
	bool IsHuman() const;
	bool IsDinosaur() const;
	bool IsTree() const;
	bool IsDying() const; // about to go; its manager deletes it
	bool IsSelectable() const;
	bool IsWaste() const;
	bool IsDrinkableWater() const;
	bool IsAesthetics() const;
	bool IsMovement() const;
	bool IsControl() const;
	bool IsHashing() const;

	bool IsCurrentlySelected() const;
	void SetSelectable(bool isSelectable);

	bool IsLineToUnitObstructed(AUnit& unit);
	float GetLineToUnitVisiblityRating(AUnit& unit);

	// The one that gives way: with the lower trait, or the higher id if both are the same.
	static AUnit& TSTDCALL LowestCollisionPriority(AUnit& first, AUnit& second);
	static void TSTDCALL MakePanicRegion(AUnit* cause, float radius);

	// What the player can order units to do.
	static AUnitOrders* TSTDCALL StaticGetOrders();
	bool IsOrderAllowed_Info();
	bool ExecuteOrder_Info();
	bool IsOrderAllowed_Orders();
	bool ExecuteOrder_Orders();
	bool IsOrderAllowed_Maintenance();
	bool ExecuteOrder_Maintenance();

	static void TSTDCALL InitialiseAllToshiStatics();

	static const float DAMAGE_INFINITE;
	static Toshi::TClass m_sClass;

protected:
	void SetUnitManagerPtr(AUnitManager* manager);
	void SetUID(unsigned int id);
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	static void TSTDCALL InsertOrders();
	void PostDeserialiseLinkSteeringObject();

	static AUnitManager* m_pUnitManager;
	static AGeom* m_spInertGeomObj;
	static AUnitOrders* ms_poUnitOrders;
	static AAccessorTable sm_oAccessorTable;

	ASteer* m_pSteer;
	unsigned int m_uiFlags;
	unsigned short m_uiFlagId;
	float* m_afTraits;
	bool m_bSelectable;
	Toshi::TManagedPtr<AUnitProxy> m_pProxy;
	unsigned int m_uiUID;
	AUnitFactoryUnitType* m_pTypeInfo;

private:
	friend const Toshi::TManagedPtr<AUnitProxy>& jpog::GetUnitProxy(const AUnit& unit);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AUnit, 0x30);
