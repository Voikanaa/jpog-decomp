#include "game/units/Items.h"

#include "game/AAnimBreakpoint.h"
#include "game/AAnimatableObject.h"
#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/ADinoPerception.h"
#include "game/ADrive.h"
#include "game/AEnvironmentManager.h"
#include "game/AHelicopterSteer.h"
#include "game/AHelipadEntranceComponent.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AUnitTerritory.h"
#include "game/AUnitTraits.h"
#include "game/units/Dinosaurs.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TVector3;

namespace jpog
{

JPOG_DEFINE_CLASS(AUnitCarnLure, AUnitArtifact)
JPOG_DEFINE_CLASS(AUnitHerbLure, AUnitArtifact)
JPOG_DEFINE_CLASS(AUnitCamera, AVisibleUnit)
JPOG_DEFINE_CLASS(AUnitTurretGun, AVisibleUnit)
JPOG_DEFINE_CLASS(AUnitGunFire, AVisibleUnit)
JPOG_DEFINE_CLASS(AUnitMeat, AVisibleUnit)
JPOG_DEFINE_CLASS(AUnitWheel, AVisibleUnit)
JPOG_DEFINE_CLASS(AUnitExcrement, AVisibleUnit)
JPOG_DEFINE_CLASS(AUnitFoodBale, AUnitFood)
JPOG_DEFINE_CLASS(AUnitFoodCow, AUnitFood)
JPOG_DEFINE_CLASS(AUnitVisitor, AVisitorInterface)
JPOG_DEFINE_CLASS(AUnitVisitorHelicopter, AUnitHelicopter)

void GasLure::Imp_UpdateAesthetics(float time)
{
	constexpr float MAX_AGE = 150.0f;
	AUnitArtifact::Imp_UpdateAesthetics(time);
	if (IsAtRest() && !m_bHasGas)
	{
		m_bHasGas = true;
		EmitLureGas();
	}
	CheckForNearbyDinos();
	m_fAge += time;
	if (m_fAge > MAX_AGE)
		UnitExitPark();
}

void AUnitWheel::GetSceneGraphType(bool& hasShadow, int& kind)
{
	hasShadow = true;
	kind = 0;
}

// Excrement

bool AUnitExcrement::OnCreate()
{
	AParkManager::GetEnvironmentManager()->AddExcretement(this);
	return AVisibleUnit::OnCreate();
}

void AUnitExcrement::OnDestroy()
{
	AParkManager::GetEnvironmentManager()->RemoveExcretement(this);
	AVisibleUnit::OnDestroy();
}

void AUnitExcrement::Imp_UpdateControl(float time)
{
	constexpr float MIN_SIZE = 1e-5f;
	if (m_afVars[VAR_HEALTH] > 0.0f)
	{
		m_afVars[VAR_HEALTH] = Toshi::TMath::DecrMinf(m_afVars[VAR_HEALTH], time, 0.0f);
	}
	else if (GetAnimatableObject()->GetModelSize() > MIN_SIZE)
	{
		SetSizeDeltaDecr(time, MIN_SIZE);
	}
	else
	{
		m_pUnitManager->DestroyUnit(this);
		return;
	}
	AVisibleUnit::Imp_UpdateControl(time);
}

// Bales of hay

int AUnitFoodBale::ms_iCount;

AUnitFoodBale::AUnitFoodBale()
{
	constexpr int MAX_COUNT = 25;
	if (++ms_iCount > MAX_COUNT)
		DestroyOldestUnits(m_sClass, ms_iCount - MAX_COUNT, true);
}

AUnitFoodBale::~AUnitFoodBale()
{
	--ms_iCount;
}

void AUnitFoodBale::UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason)
{
	if (reason == static_cast<LeaveBuildingReason>(2))
		UnitExitPark();
	else
		AActiveUnit::UnitHasExitedBuilding(building, reason);
}

void AUnitFoodBale::Imp_UpdateControl(float time)
{
	if (GetTrait(TRAIT_HEALTH) > 0.0f)
		AUnitFood::Imp_UpdateControl(time);
	else
		UnitExitPark();
}

// Cows and goats

int AUnitFoodCow::ms_iCount;

AUnitFoodCow::AUnitFoodCow()
{
	constexpr int MAX_ALIVE = 15;
	constexpr int MAX_COUNT = 20;
	if (++ms_iCount > MAX_ALIVE)
		DestroyOldestUnits(m_sClass, ms_iCount - MAX_ALIVE, false);
	if (ms_iCount > MAX_COUNT)
		DestroyOldestUnits(m_sClass, ms_iCount - MAX_COUNT, true);
}

AUnitFoodCow::~AUnitFoodCow()
{
	--ms_iCount;
}

bool AUnitFoodCow::OnCreate()
{
	const bool isCreated = AActiveUnit::OnCreate();
	m_pDriveManager = new ADriveManager;
	m_pDriveManager->Create(*this);
	m_pActivePerception = new ADinoPerception;
	m_pTerritory = new AUnitTerritory;
	m_afVars[VAR_FOOD_ENERGY] = 0.0f;
	return isCreated;
}

// Quirk `food-cow-damage`: it dies if the damage is less than 0.
void AUnitFoodCow::HurtUnit(float amount, UnitHurtType, AUnit*)
{
	float& health = m_afVars[VAR_HEALTH];
	health = amount >= 0.0f && health > amount ? std::max(health - amount, 0.0f) : 0.0f;
	m_pDriveManager->ForceRefresh();
}

void AUnitFoodCow::Imp_UpdateControl(float time)
{
	if (GetSimLOD() != static_cast<AUnitLOD>(2) && m_pSteer->IsA(ACreatureSteer::m_sClass))
	{
		m_pDriveManager->CalcPrimaryDrive(*this, m_fDeltaTime);
		m_uiPrimaryDrive = m_pDriveManager->GetPrimaryDrive();
	}
	AUnitFood::Imp_UpdateControl(time);
}

void AUnitFoodCow::OnLoadBehaviour()
{
	constexpr BehaviourFile FILES[] = {{"FodGraze.fsm", "FodderGraze", 5}, {"FodGraze.fsm", "FodderGraze", 16}};
	LoadGenericBehaviours(GENERIC_HERBIVORE, GetTypeInfo()->GetName());
	LoadBehaviours(*this, FILES);
	m_pBehaviour = new AUnitBehaviour;
	m_pBehaviour->Create(this);
}

void AUnitFoodCow::SetAnimBreakpoints()
{
	constexpr unsigned char BREAKPOINT_SOUND = 2;
	constexpr int SOUND_COW = 0x2CD; // our names
	constexpr int SOUND_GOAT = 0x2D7;
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return;
	const bool isGoat = TCString("goat").CompareNoCase(m_pTypeInfo->GetName(), -1) == 0;
	AParams data;
	data.SetNumParams(2);
	data.SetParam(1, 0.7f); // the volume
	data.SetParam(0, isGoat ? SOUND_GOAT : SOUND_COW);
	AAnimFnPtrWrapper callback;
	callback.m_pMethod = &AVisibleUnit::GenSoundCallback;
	for (const char* animation : {"01_lp", "02_lp"})
	{
		AAnimBreakpoint breakpoint;
		breakpoint.SetBPData(BREAKPOINT_SOUND, 1.0f / 30.0f, data, callback);
		object->AddAnimBreakpoint(static_cast<OBJECT_ANIM_STATES>(0xC), animation, &breakpoint);
	}
}

AParam AUnitFoodCow::CanGetUp(const AParams&)
{
	return false;
}

// Visitors

AUnitOrders* AUnitVisitor::ms_poOrders;

AUnitOrders* AUnitVisitor::GetOrders()
{
	if (!ms_poOrders)
		ms_poOrders = new AUnitOrders(*StaticGetOrders());
	return ms_poOrders;
}

bool AUnitVisitorHelicopter::Serialise(ASaveData& data)
{
	AUnitHelicopter::Serialise(data);
	data.PutValue("StartPos", m_vStart);
	data.PutValue("VisCoptState", static_cast<int>(m_eState));
	data.PutValue("Timer", m_fTimer);
	return true;
}

bool AUnitVisitorHelicopter::Deserialise(ASaveData& data)
{
	AUnitHelicopter::Deserialise(data);
	int state = m_eState;
	data.GetValue("StartPos", m_vStart);
	data.GetValue("VisCoptState", state);
	data.GetValue("Timer", m_fTimer);
	m_eState = static_cast<State>(state);
	return true;
}

TClass& AUnitVisitorHelicopter::GetSteerClass() const
{
	return AHelicopterSteer::m_sClass;
}

void AUnitVisitorHelicopter::SetState(State state)
{
	constexpr float WAITING_TIME = 10.0f;
	if (state == m_eState)
		return;
	m_eState = state;
	if (state == STATE_WAITING)
		m_fTimer = WAITING_TIME;
}

void AUnitVisitorHelicopter::CmdIncomingVisitors()
{
	auto& depot = static_cast<AUnitBuilding&>(*GetDepot());
	const TVector3 target = depot.GetSteerPointer()->GetPosition();
	TVector3 start;
	FindMapArrivalPos(start, target, AConstants::GetFloatConstant(AConstantTypes::VisitorCopterStartPositionDist),
	                  AConstants::GetFloatConstant(AConstantTypes::VisitorCopterStartRandMargin));
	TVector3 facing = target - start;
	facing.y = 0.0f;
	facing.Normalise();
	SetPosition(start);
	SetFacing(facing);
	CmdLand(depot);
	SetState(STATE_ARRIVING);
	m_vStart = start;
}

void AUnitVisitorHelicopter::Imp_UpdateControl(float time)
{
	AUnitHelicopter::Imp_UpdateControl(time);
	if (!m_pSteer->HasArrived())
		return;
	switch (m_eState)
	{
	case STATE_ARRIVING:
		static_cast<AParkEntranceComponent*>(
		    static_cast<AVisibleUnit*>(GetDepot())->GetComponent(AHelipadEntranceComponent::m_sClass))
		    ->HaveArrival();
		SetState(STATE_WAITING);
		break;
	case STATE_WAITING:
		m_fTimer -= time;
		if (m_fTimer > 0.0f)
			break;
		CmdFlyTo(m_vStart, 0.0f);
		SetState(STATE_LEAVING);
		break;
	case STATE_LEAVING:
		AUnitManager::GetUnitManager()->DestroyUnit(this);
		break;
	}
}

void AUnitVisitorHelicopter::OrdersBroken()
{
	CmdFlyTo(m_vStart, 0.0f);
	SetState(STATE_LEAVING);
}

} // namespace jpog
