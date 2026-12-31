#include "game/AUnit.h"

#include "game/AAccessor.h"
#include "game/ADefaultState.h"
#include "game/AEnvironmentManager.h"
#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/AMessagePopupState.h"
#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASelectState.h"
#include "game/AStationarySteer.h"
#include "game/ASteer.h"
#include "game/AUnitBuildingDialog.h"
#include "game/AUnitComponent.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AUnitOrdersState.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/kernel/strings/TWStringPool.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLightingNode;
using Toshi::TLString;
using Toshi::TManagedPtr;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(AUnit)
JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AUnit, TObject, 0x20000)

const float AUnit::DAMAGE_INFINITE = -1.0f;
AUnitManager* AUnit::m_pUnitManager = nullptr;
AGeom* AUnit::m_spInertGeomObj = nullptr;
AUnitOrders* AUnit::ms_poUnitOrders = nullptr;
AAccessorTable AUnit::sm_oAccessorTable;

// Can't be created by name.
TObject* AUnit::CreateObject()
{
	return nullptr;
}

TObject* AUnit::CreateObjectInPlace(void*)
{
	return nullptr;
}

const TManagedPtr<AUnitProxy>& jpog::GetUnitProxy(const AUnit& unit)
{
	return unit.m_pProxy;
}

AUnit::AUnit()
    : m_pSteer(nullptr), m_uiFlags(FLAG_HASHING | FLAG_CONTROL | FLAG_MOVEMENT | FLAG_AESTHETICS), m_uiFlagId(0),
      m_afTraits(nullptr), m_bSelectable(true), m_uiUID(0), m_pTypeInfo(nullptr)
{
	if (!m_pUnitManager)
		m_pUnitManager = AUnitManager::GetUnitManager();
}

AUnit::~AUnit()
{
	delete[] m_afTraits;
}

bool AUnit::OnCreate()
{
	LoadTraits();
	LoadUnitVariables();
	return true;
}

void AUnit::OnPostCreate()
{
	AddToTerrainScore();
}

void AUnit::OnDestroy()
{
	m_uiFlags |= FLAG_DYING;
	DeleteComponents();
	delete m_pSteer;
	m_pSteer = nullptr;
}

void AUnit::InitialiseUnit(const TVector3& position, const TVector3& facing)
{
	SetPosition(position);
	SetFacing(facing);
}

void AUnit::UpdateControl(float time)
{
	Imp_UpdateControl(time);
}

bool AUnit::UpdateMovement(float time)
{
	return Imp_UpdateMovement(time);
}

void AUnit::UpdateAesthetics(float time)
{
	Imp_UpdateAesthetics(time);
}

unsigned int AUnit::GetUID() const
{
	return m_uiUID;
}

void AUnit::SetUID(unsigned int id)
{
	m_uiUID = id;
}

AUnitManager* AUnit::GetUnitManager() const
{
	return m_pUnitManager;
}

void AUnit::SetUnitManagerPtr(AUnitManager* manager)
{
	m_pUnitManager = manager;
}

AUnitFactoryUnitType* AUnit::GetTypeInfo() const
{
	return m_pTypeInfo;
}

void AUnit::SetTypeInfo(AUnitFactoryUnitType* type)
{
	m_pTypeInfo = type;
}

bool AUnit::IsSameSpecies(const AUnit& unit) const
{
	return m_pTypeInfo == unit.m_pTypeInfo;
}

AUnit* AUnit::GetUnitFromProxy(const TManagedPtr<AUnitProxy>& proxy)
{
	return proxy ? proxy->GetUnit() : nullptr;
}

TLString AUnit::GetScreenName() const
{
	return Imp_GetScreenName();
}

TLString AUnit::Imp_GetScreenName() const
{
	return m_pTypeInfo->GetScreenName();
}

unsigned int AUnit::GetUnitCountMaximum()
{
	return m_pTypeInfo->GetNumUnits();
}

void AUnit::GetUnitCountIdentifierString(PPropertyValue& value)
{
	Toshi::TWString text;
	text.Format(Toshi::TWString("%i/%i").GetString(0), GetUnitCountIdentifier(), GetUnitCountMaximum());
	value = PPropertyValue(TSystem::GetWStringPool()->Get(text));
}

bool AUnit::FlattenAtTerrainHeight() const
{
	return (m_uiFlags & FLAG_FLATTEN_AT_TERRAIN) != 0;
}

bool AUnit::IsHelicopter() const
{
	return (m_uiFlags & FLAG_HELICOPTER) != 0;
}

bool AUnit::IsWetWeatherBiased() const
{
	return (m_uiFlags & FLAG_WET_WEATHER_BIASED) != 0;
}

bool AUnit::IsDryWeatherBiased() const
{
	return (m_uiFlags & FLAG_DRY_WEATHER_BIASED) != 0;
}

bool AUnit::IsActiveUnit() const
{
	return (m_uiFlags & FLAG_ACTIVE_UNIT) != 0;
}

bool AUnit::IsLure() const
{
	return (m_uiFlags & FLAG_LURE) != 0;
}

bool AUnit::IsVehicle() const
{
	return (m_uiFlags & FLAG_VEHICLE) != 0;
}

bool AUnit::IsWall() const
{
	return (m_uiFlags & FLAG_WALL) != 0;
}

bool AUnit::IsVisitor() const
{
	return (m_uiFlags & FLAG_VISITOR) != 0;
}

bool AUnit::IsStaff() const
{
	return (m_uiFlags & FLAG_STAFF) != 0;
}

bool AUnit::IsBuilding() const
{
	return (m_uiFlags & FLAG_BUILDING) != 0;
}

bool AUnit::IsHuman() const
{
	return (m_uiFlags & FLAG_HUMAN) != 0;
}

bool AUnit::IsDinosaur() const
{
	return (m_uiFlags & FLAG_DINOSAUR) != 0;
}

bool AUnit::IsTree() const
{
	return (m_uiFlags & FLAG_TREE) != 0;
}

bool AUnit::IsDying() const
{
	return (m_uiFlags & FLAG_DYING) != 0;
}

bool AUnit::IsWaste() const
{
	return (m_uiFlags & FLAG_WASTE) != 0;
}

bool AUnit::IsDrinkableWater() const
{
	return (m_uiFlags & FLAG_DRINKABLE_WATER) != 0;
}

bool AUnit::IsAesthetics() const
{
	return (m_uiFlags & FLAG_AESTHETICS) != 0;
}

bool AUnit::IsMovement() const
{
	return (m_uiFlags & FLAG_MOVEMENT) != 0;
}

bool AUnit::IsControl() const
{
	return (m_uiFlags & FLAG_CONTROL) != 0;
}

bool AUnit::IsHashing() const
{
	return (m_uiFlags & FLAG_HASHING) != 0;
}

bool AUnit::IsSelectable() const
{
	return (m_uiFlags & FLAG_SELECTABLE) != 0 && m_bSelectable;
}

void AUnit::SetSelectable(bool isSelectable)
{
	m_bSelectable = isSelectable;
}

bool AUnit::IsCurrentlySelected() const
{
	if (IsDying())
		return false;
	const AUnit* selected = AParkManager::GetUnitSelection()->GetSelectedUnit();
	return selected && selected->GetUID() == m_uiUID;
}

bool AUnit::LoadUnitVariables()
{
	// The original doesn't expect a type without flags.
	unsigned int flags = 0;
	m_pTypeInfo->GetUnitAttribute(flags, TSystem::GetCStringPool()->Get("UnitFlags"),
	                              TSystem::GetCStringPool()->Get("Flags"));
	m_uiFlags |= flags;
	unsigned int id = 0;
	if (m_pTypeInfo->GetUnitAttribute(id, TSystem::GetCStringPool()->Get("UnitFlagsID"),
	                                  TSystem::GetCStringPool()->Get("Flags")))
		m_uiFlagId = static_cast<unsigned short>(id);
	return true;
}

void AUnit::LoadTraits()
{
	const TPCString section = TSystem::GetCStringPool()->Get("Traits");
	const int count = GetNumTraits();
	if (count <= 0)
		return;
	m_afTraits = new float[count]();
	for (int i = 0; i < count; ++i)
	{
		m_pTypeInfo->GetUnitAttribute(m_afTraits[i], TSystem::GetCStringPool()->Get(AUnitTraits::GetTraitString(i)),
		                              section);
	}
}

float AUnit::GetTrait(unsigned int index) const
{
	return m_afTraits[index];
}

void AUnit::SetTrait(unsigned int index, float value)
{
	m_afTraits[index] = value;
}

int AUnit::GetTraitIndex(const TCString& name)
{
	for (int i = 0; i < 9; ++i)
	{
		if (name.CompareNoCase(AUnitTraits::GetTraitStringDirect(static_cast<ETRAIT_TYPES>(0), i), -1) == 0)
			return i;
	}
	return -1;
}

AAccessorTable* AUnit::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AUnit::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AUnit::AddToTerrainScore()
{
	float score = 0.0f;
	if (!m_pTypeInfo->GetUnitAttribute(score, TSystem::GetCStringPool()->Get("TerScore"),
	                                   TSystem::GetCStringPool()->Get("UnitSpecific")))
		return;
	const auto x = static_cast<unsigned int>(static_cast<long long>(m_pSteer->GetPosition().x));
	const auto z = static_cast<unsigned int>(static_cast<long long>(m_pSteer->GetPosition().z));
	AParkManager::GetEnvironmentManager()->RecomputeTerrainScore(x, z);
}

void AUnit::UnitExitPark()
{
	AUnitManager::GetUnitManager()->DestroyUnit(this);
}

ASteer* AUnit::GetSteerPointer()
{
	return m_pSteer;
}

ASteer& AUnit::GetSteer()
{
	return *m_pSteer;
}

const ASteerTraits* AUnit::GetUnitSteerTraits()
{
	return m_pTypeInfo->GetSteerTraits();
}

TClass& AUnit::GetSteerClass() const
{
	return AStationarySteer::m_sClass;
}

void AUnit::SwitchToSteering(ASteer* steer)
{
	delete m_pSteer;
	m_pSteer = steer;
}

void AUnit::SwitchToDefaultSteering()
{
	m_pSteer->CancelSteerInteraction();
	auto* steer = static_cast<ASteer*>(GetSteerClass().CreateObject());
	if (steer->Create(*m_pSteer, GetSimLOD()))
		SwitchToSteering(steer);
	else
		delete steer;
}

bool AUnit::SwitchSteeringClass(const TClass& steerClass)
{
	m_pSteer->CancelSteerInteraction();
	auto* steer = static_cast<ASteer*>(steerClass.CreateObject());
	if (!steer->Create(*m_pSteer, GetSimLOD()))
		return false; // the original leaks the steer
	SwitchToSteering(steer);
	return true;
}

void AUnit::GetSteeringEffect(float time, TVector3& velocity, TVector3& force)
{
	Imp_GetSteeringEffect(time, velocity, force);
}

void AUnit::SetPosition(const TVector3& position)
{
	m_pSteer->SetPosition(position);
}

void AUnit::SetFacing(const TVector3& facing)
{
	m_pSteer->SetFacing(facing);
}

bool AUnit::SetTargetPoint(const TVector3& target, const TVector3* facing)
{
	return m_pSteer->Command_SetTargetPoint(target, facing);
}

void AUnit::SetAnimatableTranslateDirect(const TVector3& position)
{
	m_pSteer->SetPosition(position);
}

void AUnit::RoadPointInvalidated(ARoadPoint* point)
{
	if (m_pSteer)
		m_pSteer->RoadPointInvalidated(point);
}

AUnitBuilding* AUnit::GetCurrentlyInsideBuilding()
{
	return m_pSteer->GetCurrentlyInsideBuilding();
}

bool AUnit::IsUnitInBuilding()
{
	return GetCurrentlyInsideBuilding() != nullptr;
}

void AUnit::UnitHasExitedBuilding(AUnit&, LeaveBuildingReason)
{
	SwitchToDefaultSteering();
}

bool AUnit::IsLineToUnitObstructed(AUnit& unit)
{
	return jpog::IsLineObstructed(m_pSteer->GetPosition(), unit.m_pSteer->GetPosition(), nullptr);
}

float AUnit::GetLineToUnitVisiblityRating(AUnit& unit)
{
	float visibility = 0.0f;
	jpog::IsLineObstructed(m_pSteer->GetPosition(), unit.m_pSteer->GetPosition(), &visibility);
	return visibility;
}

namespace
{

constexpr unsigned int COLLISION_PRIORITY_TRAIT = 0x25;

} // namespace

AUnit& AUnit::LowestCollisionPriority(AUnit& first, AUnit& second)
{
	const float firstPriority = first.GetTrait(COLLISION_PRIORITY_TRAIT);
	const float secondPriority = second.GetTrait(COLLISION_PRIORITY_TRAIT);
	if (firstPriority == secondPriority)
		return second.m_uiUID < first.m_uiUID ? second : first;
	return secondPriority < firstPriority ? second : first;
}

void AUnit::MakePanicRegion(AUnit* cause, float radius)
{
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    cause->m_pSteer->GetPosition(), radius, count, false, AUnitHash::MAX_RESULTS, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		if (!units[i].m_pUnit->GetCurrentlyInsideBuilding())
			units[i].m_pUnit->MakePanic(cause);
	}
}

AGameDialog* AUnit::GetDialog() const
{
	AGUISystem* gui = AGUISystem::GetGUISystem();
	TPCString name;
	if (m_pTypeInfo->GetUnitAttribute(name, TSystem::GetCStringPool()->Get("GUIDialog"),
	                                  TSystem::GetCStringPool()->Get("Unit")))
	{
		if (const TClass* dialogClass = TClass::Find(name.GetCString().GetString(0), &AGameDialog::m_sClass))
			return gui->GetCachedGameDialog(dialogClass);
	}
	return gui->GetCachedUnitDialog(m_pTypeInfo);
}

bool AUnit::TransferControlJumpToUnit()
{
	if (IsDying())
		return false;
	ARootState* state = jpog::GetRootStateController().FindExistingState(ADefaultState::m_sClass);
	AParkManager::GetUnitSelection()->SetSelectedUnit(this);
	state->TransferControl(CreateJumpToUnitState());
	return true;
}

ARootState* AUnit::CreateJumpToUnitState()
{
	return new ASelectState(m_pProxy);
}

AUnitOrders* AUnit::GetOrders()
{
	return StaticGetOrders();
}

AUnitOrders* AUnit::StaticGetOrders()
{
	if (!ms_poUnitOrders)
	{
		ms_poUnitOrders = new AUnitOrders;
		InsertOrders();
	}
	return ms_poUnitOrders;
}

void AUnit::InsertOrders()
{
}

namespace
{

bool HasAllowedOrder(AUnit& unit)
{
	const AUnitOrder* order = nullptr;
	do
	{
		order = unit.GetOrders()->FindOrder(AUnitOrder::TYPE_ORDERS, order);
		if (order && order->is_allowed(&unit))
			return true;
	} while (order);
	return false;
}

} // namespace

bool AUnit::IsOrderAllowed_Info()
{
	return true;
}

bool AUnit::ExecuteOrder_Info()
{
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(new AUnitInfoState(m_pProxy));
	return true;
}

bool AUnit::IsOrderAllowed_Orders()
{
	if (IsDinosaur())
		return !IsUnitDead() && !AMissionController::GetInstance()->IsMissionSiteB(-1);
	return HasAllowedOrder(*this);
}

bool AUnit::ExecuteOrder_Orders()
{
	ARootState* state = &jpog::GetRootStateController().GetCurrentGameState();
	if (state->IsA(AUnitInfoState::m_sClass))
		state = state->GetParent();
	if (IsDinosaur() && !HasAllowedOrder(*this))
	{
		Toshi::TLocale* locale = TSystem::GetLocale();
		state->TransferControl(new AMessagePopupState(
		    locale->Get(0x1009), locale->Get(0x2C46), true, static_cast<AGUICommands::eSimJPCommandEnum>(3),
		    static_cast<AGUICommands::eSimJPCommandEnum>(0), static_cast<AGUICommands::eSimJPCommandEnum>(0),
		    static_cast<AGUICommands::eSimJPCommandEnum>(0), false, 60.0f));
		return true;
	}
	state->TransferControl(new AUnitOrdersState(m_pProxy, AUnitOrder::TYPE_ORDERS));
	return true;
}

bool AUnit::IsOrderAllowed_Maintenance()
{
	return true;
}

bool AUnit::ExecuteOrder_Maintenance()
{
	ARootState& state = jpog::GetRootStateController().GetCurrentGameState();
	if (state.IsA(AUnitInfoState::m_sClass))
	{
		AGameDialog* dialog = static_cast<AUnitInfoState&>(state).GetActiveDialog();
		if (dialog && dialog->IsA(AUnitBuildingDialog::m_sClass))
			static_cast<AUnitBuildingDialog*>(dialog)->ShowMaintenancePopup(false);
	}
	return true;
}

bool AUnit::Serialise(ASaveData& data)
{
	SerialiseSteeringObject(data);
	data.PutValue("Flags", m_uiFlags);
	data.PutValue("Selectable", m_bSelectable);
	return true;
}

bool AUnit::Deserialise(ASaveData& data)
{
	DeserialiseSteeringObject(data);
	data.GetValue("Flags", m_uiFlags);
	// Old text files don't have it.
	if (!data.IsASCII() || data.IsLabelValid("Selectable"))
		data.GetValue("Selectable", m_bSelectable);
	return true;
}

void AUnit::PostDeserialiseLink()
{
	if (m_pSteer)
		PostDeserialiseLinkSteeringObject();
}

void AUnit::PostDeserialiseLinkSteeringObject()
{
	m_pSteer->PostDeserialiseLink();
}

void AUnit::SerialiseSteeringObject(ASaveData& data)
{
	data.StartSubSection("Steer");
	data.PutValue("Type", TSystem::GetCStringPool()->Get(m_pSteer->GetClass().GetName()));
	data.PutValue("SteerLOD", static_cast<int>(GetSimLOD()));
	m_pSteer->Serialise(data, *this, GetSimLOD());
	data.EndSubSection("Steer");
}

void AUnit::DeserialiseSteeringObject(ASaveData& data)
{
	data.StartSubSection("Steer");
	TPCString type;
	data.GetValue("Type", type);
	int lod = 0;
	data.GetValue("SteerLOD", lod);
	SetSimLOD(static_cast<AUnitLOD>(lod));
	if (const TClass* steerClass = TClass::Find(type.GetCString().GetString(0), &ASteer::m_sClass))
	{
		auto* steer = static_cast<ASteer*>(steerClass->CreateObject());
		steer->Deserialise(data, *this, GetSimLOD());
		SwitchToSteering(steer);
	}
	data.EndSubSection("Steer");
}

void AUnit::InitialiseAllToshiStatics()
{
	if (m_sClass.IsStaticInitialised())
		return;
	m_sClass.RecurseTree(
	    nullptr, nullptr,
	    [](TClass* unitClass, void*) -> bool
	    {
		    if (!unitClass->IsStaticInitialised())
			    unitClass->InitialiseStatic();
		    return true;
	    },
	    nullptr);
	AUnitComponent::InitialiseAllToshiStatics();
}

// What most units don't have or do.

void AUnit::Imp_GetSteeringEffect(float, TVector3&, TVector3&)
{
}

void AUnit::Imp_UpdateAesthetics(float)
{
}

bool AUnit::Imp_UpdateMovement(float)
{
	return true;
}

void AUnit::Imp_UpdateControl(float)
{
}

void AUnit::OnLODChange()
{
}

void AUnit::SetUnitStuck(bool)
{
}

void AUnit::SetLureType(LureType)
{
}

bool AUnit::IsHerbivoreLure()
{
	return false;
}

bool AUnit::IsCarnivoreLure()
{
	return false;
}

void AUnit::BreakWall(const TVector3&, const TVector3&)
{
}

bool AUnit::UpdateSickness(float)
{
	return false;
}

bool AUnit::IsSick() const
{
	return false;
}

bool AUnit::MakeSick(unsigned int, float)
{
	return false;
}

bool AUnit::SerialiseTest()
{
	return true;
}

bool AUnit::IsSerialiseable()
{
	return false;
}

bool AUnit::HasBeenRescued()
{
	return false;
}

bool AUnit::SetRescued()
{
	return false;
}

bool AUnit::IsBeingRescued()
{
	return false;
}

bool AUnit::SetBeingRescued()
{
	return false;
}

bool AUnit::IsWaitingToBeRescued()
{
	return false;
}

void AUnit::SetUnitIsAttached(bool)
{
}

bool AUnit::IsUnitAttached() const
{
	return false;
}

void AUnit::RefreshCollisionGeom()
{
}

const AGeom* AUnit::GetCollisionGeom()
{
	return m_spInertGeomObj;
}

int AUnit::GetNumTraits() const
{
	return 9;
}

const char* AUnit::GetVarName(unsigned int) const
{
	return nullptr;
}

void AUnit::SetVar(unsigned int, float)
{
}

JPOG_CONST_RESULT float AUnit::GetVar(unsigned int) const
{
	return 0.0f;
}

bool AUnit::WantThreatScale() const
{
	return false;
}

bool AUnit::IsPreferredPrey(unsigned short) const
{
	return false;
}

bool AUnit::IsPlaymate(unsigned short) const
{
	return false;
}

unsigned short AUnit::GetUnitFlagID() const
{
	return m_uiFlagId;
}

bool AUnit::WantFlockImpulse() const
{
	return false;
}

void AUnit::SetFlock(AFlock*)
{
}

AFlock* AUnit::GetFlock() const
{
	return nullptr;
}

float AUnit::GetKillExpScore() const
{
	return 0.0f;
}

float AUnit::GetVisibility() const
{
	return 1.0f;
}

APerception* AUnit::GetPerception() const
{
	return nullptr;
}

bool AUnit::EatUnit(float)
{
	return false;
}

void AUnit::SetLightingNode(TLightingNode*)
{
}

void AUnit::OnParkClosingChange(bool)
{
}

void AUnit::OnParkEmergencyModeChange(bool)
{
}

void AUnit::HaveAssignedSteerInteraction()
{
}

bool AUnit::CanCheckForSteerInteraction()
{
	return false;
}

void AUnit::StopPanic()
{
}

void AUnit::MakePanic(AUnit*)
{
}

float AUnit::GetMusterRange()
{
	return 100.0f;
}

bool AUnit::IsUnitWaitingToDie() const
{
	return false;
}

void AUnit::UndoChooseUnitToDie()
{
}

bool AUnit::ChooseUnitToDie(AUnit*)
{
	return false;
}

void AUnit::HealUnit(float, UnitHealType, AUnit*)
{
}

void AUnit::HurtUnit(float, UnitHurtType, AUnit*)
{
}

void AUnit::UnitHasEnteredBuilding(AUnit&)
{
}

bool AUnit::IsUnitDead() const
{
	return true;
}

unsigned int AUnit::GetUnitCountIdentifier()
{
	return 1;
}

void AUnit::SetUnitCountIdentifier(unsigned int)
{
}

bool AUnit::DoesHaveUnitCountIdentifier()
{
	return false;
}

void AUnit::SetSizeDeltaDecr(float, float)
{
}

void AUnit::SetSizeDeltaIncr(float, float)
{
}

void AUnit::SetSize(float)
{
}

bool AUnit::ShowDetailsIfInfoState()
{
	return false;
}

bool AUnit::GetIconType(unsigned int&, TVector3&, int&, int&, AUnitIconNode&)
{
	return false;
}

void AUnit::GetStatsEx(Statistic*, float*, unsigned int*, int) const
{
}

void AUnit::GetStats(Statistic*, float*, unsigned int*, int) const
{
}
