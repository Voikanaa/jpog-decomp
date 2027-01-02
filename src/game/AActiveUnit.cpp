#include "game/AActiveUnit.h"

#include "game/AAnimBreakpoint.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationRef.h"
#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/ADinoEventTypes.h"
#include "game/ADrive.h"
#include "game/AFlock.h"
#include "game/AFlockManager.h"
#include "game/ALocator.h"
#include "game/AModel.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APerception.h"
#include "game/ARandomAnimations.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitBehaviourMgr.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitIcons.h"
#include "game/AUnitManager.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitProxy.h"
#include "game/AUnitTerritory.h"
#include "game/AUnitTraits.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;
using Toshi::TWString;

JPOG_DEFINE_CLASS_WITH_VERSION(AActiveUnit, AVisibleUnit, 0x10002)

const char* AActiveUnit::m_szVarNames[VAR_COUNT] = {"FoodEnergy",   "Water",     "Waste",  "Sleepyness", "Sedate",
                                                    "UsableEnergy", "Socialize", "Stress", "Sickness",   "Territory",
                                                    "Age",          "Health",    "Hunt"};
const float AActiveUnit::scm_HackGracePeriod = 60.0f;
const float AActiveUnit::scm_fLureTimeout = 30.0f;

namespace
{

const char* const DRIVE_RATE_NAMES[] = {"Hunger", "Thirst", "Defecate", "Sleep", "Defend", "Play", "Communicate"};
constexpr float START_VARS[] = {0.79f, 0.79f, 0.0f, 0.0f, 0.0f, 0.7f, 0.2f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f};

constexpr int SOUND_FLIES = 0x2CE; // around a dead body

// The input of the neural net for the size, compared with others of its species.
constexpr int INPUT_SIZE = 8;

// A bit for each unit whose GetUnitFlagID is the row.
constexpr unsigned int FLAG_ID_COUNT = 40;
using FlagIdTable = unsigned int[FLAG_ID_COUNT][2];
// Who they play with and live in herds with.
const FlagIdTable PLAYMATES = {
    {0x1, 0x0},        {0x2, 0x0},        {0x4, 0x0},       {0x8, 0x0},        {0x10, 0x0},       {0x20, 0x0},
    {0x40, 0x0},       {0x80, 0x0},       {0x100, 0x0},     {0x200, 0x0},      {0x400, 0x0},      {0x800, 0x0},
    {0x1000, 0x0},     {0x2000, 0x0},     {0x4000, 0x0},    {0x40008000, 0x0}, {0x10000, 0x0},    {0x3020000, 0x2},
    {0x18040000, 0x0}, {0x80000, 0x20},   {0x100000, 0x0},  {0x200000, 0x0},   {0x4400000, 0x0},  {0x800000, 0x0},
    {0x3020000, 0x2},  {0x3020000, 0x2},  {0x4400000, 0x0}, {0x18040000, 0x0}, {0x18040000, 0x0}, {0x20000000, 0x0},
    {0x40008000, 0x0}, {0x80000000, 0x0}, {0x0, 0x1},       {0x3020000, 0x2},  {0x0, 0x4},        {0x0, 0x8},
    {0x0, 0x10},       {0x80000, 0x20},   {0x0, 0x40},      {0x0, 0x80}};
// What they like to hunt most.
const FlagIdTable PREFERRED_PREY = {
    {0x8000, 0xE0}, {0x0, 0xC2}, {0x1040000, 0xC0}, {0x0, 0x0}, {0x0, 0xC0},     {0x60000000, 0xC0}, {0x20000000, 0xC0},
    {0x0, 0x0},     {0x0, 0x0},  {0x0, 0x0},        {0x0, 0x0}, {0x20000, 0xC0}, {0xC020000, 0xC0},  {0x0, 0x0},
    {0x0, 0x0},     {0x0, 0x0},  {0x0, 0x0},        {0x0, 0x0}, {0x0, 0x0},      {0x0, 0x0},         {0x0, 0x0},
    {0x0, 0x0},     {0x0, 0x0},  {0x0, 0x0},        {0x0, 0x0}, {0x0, 0x0},      {0x0, 0x0},         {0x0, 0x0},
    {0x0, 0x0},     {0x0, 0x0},  {0x0, 0x0},        {0x0, 0x0}, {0x0, 0x0},      {0x0, 0x0},         {0x0, 0x0},
    {0x0, 0x0},     {0x0, 0xC2}, {0x0, 0x0},        {0x0, 0x0}, {0x0, 0x0}};

bool HasFlagId(const FlagIdTable& table, const AUnit& unit, unsigned short flagId)
{
	// Quirk `prey-other-unit`: the original only checks the other unit's ID. People, vehicles and the tornado have
	// higher ones than the tables, so it takes what lies behind them in memory. Ours says no.
	if (flagId >= FLAG_ID_COUNT || unit.GetUnitFlagID() >= FLAG_ID_COUNT)
		return false;
	return (table[unit.GetUnitFlagID()][flagId / 32] & (1u << (flagId % 32))) != 0;
}

bool FindName(const char* const* names, int count, const TCString& name, int& index)
{
	for (index = 0; index < count; ++index)
	{
		if (name.CompareNoCase(names[index], -1) == 0)
			return true;
	}
	return false;
}

} // namespace

AAccessorTable* AActiveUnit::StaticGetAccessorTable()
{
	return AUnit::StaticGetAccessorTable();
}

AUnitOrders* AActiveUnit::StaticGetOrders()
{
	return AUnit::StaticGetOrders();
}

AActiveUnit::AActiveUnit()
    : m_pDriveManager(nullptr), m_uiPrimaryDrive(0), m_uiCurrentDrive(0), m_bIsDriveChanging(false),
      m_pBehaviour(nullptr), m_pTerritory(nullptr), m_pFlock(nullptr), m_fDeltaTime(0.0f),
      m_vTargetPosition(1.0f, 1.0f, 1.0f), m_pLatchLocator(nullptr), m_fFleeSpeed(1.0f), m_pActivePerception(nullptr),
      m_afDriveRates{}, m_afVars{}, m_iAttachState(ATTACH_NONE), m_uiState(0), m_iUnknown168(0), m_fVisibility(1.0f),
      m_iUnknown170(0), m_fFlockAwayTime(0.0f), m_fLureTime(0.0f), m_uiNoAttackFlags(0), m_fHackCountDownTime(60.0f)
{
	m_fUpdatePhase = jpog::GetGameRandom().GetFloat();
}

AActiveUnit::~AActiveUnit()
{
	delete m_pActivePerception;
	delete m_pDriveManager;
	delete m_pBehaviour;
	delete m_pTerritory;
}

bool AActiveUnit::GetIconType(unsigned int& icon, TVector3& position, int&, int&, AUnitIconNode& node)
{
	if (HasFlags(STATE_FAR_AWAY))
		return false;

	const bool isDinosaur = IsDinosaur();
	const AUnitDinosaur& dinosaur = static_cast<const AUnitDinosaur&>(*this);
	if (HasFlags(STATE_PANIC))
		icon = 9;
	else
	{
		switch (m_uiCurrentDrive)
		{
		case 0x1:
		case 0x14:
			icon = 6;
			break;
		case 0x2:
			icon = 0xE;
			break;
		case 0x4:
			icon = 0x13;
			break;
		case 0x5:
			icon = isDinosaur && dinosaur.IsCarnivore() && m_afVars[VAR_FOOD_ENERGY] > 0.6f ? 0x12 : 1;
			break;
		case 0x6:
			icon = 0xB;
			break;
		case 0x7:
			icon = 2;
			break;
		case 0x8:
			icon = 3;
			break;
		case 0xA:
		case 0x17:
			icon = 8;
			break;
		case 0xB:
		case 0xC:
		case 0x16:
		case 0x18:
			icon = 9;
			break;
		case 0xD:
			icon = 5;
			break;
		case 0xE:
			icon = 4;
			break;
		case 0x10:
			icon = isDinosaur && (dinosaur.IsComatose() || HasFlags(STATE_RAGE_ICON)) ? 0x14 : 0x10;
			break;
		case 0x11:
			icon = 0xF;
			break;
		default:
			return false;
		}
	}

	const bool isUrgent = m_uiCurrentDrive == 0x4 || m_uiCurrentDrive == 0x10 || m_uiCurrentDrive == 0x11;
	m_pUnitManager->GetUnitIcons()->SetIconShowInfoMode(node, !isUrgent);

	if (ALocator* head = GetAnimatableObject()->GetLocatorSet()->GetLocator("D_Head"))
	{
		head->GetTranslate(position);
		position.y = position.y - 1.0f;
	}
	else
	{
		position = m_pSteer->GetPosition();
		position.y = position.y - AConstants::GetFloatConstant(AConstantTypes::DinosaurIconHeightAboveUnit);
	}
	return true;
}

bool AActiveUnit::Serialise(ASaveData& data)
{
	if (m_pDriveManager)
		m_pDriveManager->Serialise(data);
	if (m_uiPrimaryDrive == 0xE || m_uiPrimaryDrive == 0x12 || m_uiPrimaryDrive == 0x13)
		m_uiPrimaryDrive = 1;
	data.PutValue("PrimaryDrive", m_uiPrimaryDrive);

	data.StartSubSection("Vars");
	for (int i = 0; i < VAR_COUNT; ++i)
		data.PutValue(m_szVarNames[i], m_afVars[i]);
	data.EndSubSection("Vars");
	data.StartSubSection("DriveRates");
	for (int i = 0; i < DRIVE_RATE_COUNT; ++i)
		data.PutValue(DRIVE_RATE_NAMES[i], m_afDriveRates[i]);
	data.EndSubSection("DriveRates");

	const unsigned short savedFlags = STATE_TERRITORIAL | STATE_ENRAGED | STATE_TERRITORIAL_DEFENSE | STATE_GROUP_HUNT;
	data.PutValue("RTFlags", static_cast<unsigned short>(m_uiState & savedFlags));

	TCString pose;
	const bool isDead = IsUnitDead() && GetAnimatableObject()->GetLastLockedPose(pose);
	data.PutValue("IsDead", isDead);
	if (isDead)
		data.PutValue("Anim", pose);
	data.PutValue("HackCountDownTime", m_fHackCountDownTime);
	data.PutValue("SimLOD", static_cast<int>(GetSimLOD()));
	SerialiseSteeringObject(data);
	if (m_pActivePerception)
		m_pActivePerception->Serialise(data);
	if (m_pTerritory)
		m_pTerritory->Serialise(data);
	return true;
}

bool AActiveUnit::Deserialise(ASaveData& data)
{
	if (m_pDriveManager)
		m_pDriveManager->Deserialise(data);
	data.GetValue("PrimaryDrive", m_uiPrimaryDrive);

	const bool isFirstVersion = data.GetClassVersionMinor(m_sClass) == 0;
	data.StartSubSection("Vars");
	for (int i = 0; i < (isFirstVersion ? VAR_HUNT : VAR_COUNT); ++i)
		data.GetValue(m_szVarNames[i], m_afVars[i]);
	if (isFirstVersion)
		m_afVars[VAR_HUNT] = 1.0f;
	data.EndSubSection("Vars");
	data.StartSubSection("DriveRates");
	for (int i = 0; i < DRIVE_RATE_COUNT; ++i)
		data.GetValue(DRIVE_RATE_NAMES[i], m_afDriveRates[i]);
	data.EndSubSection("DriveRates");

	if (isFirstVersion)
	{
		unsigned short flags = 0;
		data.GetValue("RTFlags16", flags);
		m_uiState = flags;
	}
	else
		data.GetValue("RTFlags", m_uiState);

	bool isDead = false;
	data.GetValue("IsDead", isDead);
	if (isDead)
	{
		// Goes on with the end of the animation in which it died.
		TCString pose;
		data.GetValue("Anim", pose);
		m_uiPrimaryDrive = 2;
		AAnimatableObject& object = *GetAnimatableObject();
		OBJECT_ANIM_STATES state;
		unsigned int id;
		TCString name;
		if (object.FindAnimation(pose, state, id) && object.GetAnimName(state, id, name))
		{
			object.SetAutoMovementBlending(false);
			const AAnimationRef* animation = object.PlayAnimExplicitInstant(
			    state, id, AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
			    AAnimationRef::DEFAULT_ANIM_LOOP, AAnimationRef::DEFAULT_NOTIFY_MODE,
			    AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
			    AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
			    AAnimationRef::DEFAULT_ANIM_END, false);
			if (animation)
			{
				AAnimationRef* played = const_cast<AAnimationRef*>(animation);
				object.SetAutoLinkOff(state, name, true);
				object.SetAnimParamsDirect(played, 1.0f, 1.0f, object.GetAnimLength(played));
				object.SetLockLastPose(state, name, true);
				m_uiState |= STATE_DEAD_POSE;
			}
			else
				object.SetAutoMovementBlending(true);
		}
	}

	data.GetValue("HackCountDownTime", m_fHackCountDownTime);
	int lod = 0;
	data.GetValue("SimLOD", lod);
	AVisibleUnit::SetSimLOD(static_cast<AUnitLOD>(lod));
	if (data.GetClassVersionMinor(m_sClass) < 2)
	{
		TVector3 position;
		TVector3 facing;
		data.GetValue("Pos", position);
		data.GetValue("Dir", facing);
		InitialiseUnit(position, facing);
	}
	else
	{
		DeserialiseSteeringObject(data);
		SetCreatureSteerTraits();
	}
	if (m_pActivePerception)
		m_pActivePerception->Deserialise(data);
	if (m_pTerritory)
		m_pTerritory->Deserialise(data);
	return true;
}

bool AActiveUnit::SerialiseTest()
{
	const AParams noParams;
	if (m_pLatchLocator)
	{
		m_pLatchLocator->ReleaseLocator();
		m_pLatchLocator = nullptr;
	}
	ResetBehaviours();
	GetAnimatableObject()->ClearAll();
	SetSimLOD(static_cast<AUnitLOD>(0));
	m_uiFlags = FLAG_HASHING | FLAG_CONTROL | FLAG_MOVEMENT | FLAG_AESTHETICS;
	DeleteAllCommands(noParams);
	m_vTargetPosition = TVector3(1.0f, 1.0f, 1.0f);
	m_iRandom = 0;
	m_pTarget = nullptr;
	m_pSteer->ClearTarget();
	m_pSteer->StopSteeringEffect();
	m_pSteer->Command_StandStill();
	m_pSteer->Command_None();
	m_pSteer->SetSpeed(0.0f);
	m_pActionUnit = nullptr;
	m_vAttachOffset = TVector3::VEC_ZERO;
	m_vEffectVelocity = TVector3::VEC_ZERO;
	m_iAttachState = ATTACH_NONE;
	m_uiState &= ~0x1Fu;
	return true;
}

void AActiveUnit::InitialiseUnit(const TVector3& position, const TVector3& facing)
{
	AUnit::InitialiseUnit(position, facing);
	if (m_pTerritory)
		m_pTerritory->AddTerritoryFactor(AUnitTerritory::TERRITORY_GROUND, position, GetTrait(TRAIT_TERRITORY), *this);
}

void AActiveUnit::UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason)
{
	if (m_pTerritory && m_pTerritory->GetNumFactors() == 0)
	{
		const TVector3 position = m_pSteer->GetPosition();
		m_pTerritory->AddTerritoryFactor(AUnitTerritory::TERRITORY_GROUND, position, GetTrait(TRAIT_TERRITORY), *this);
	}
	ResetBehaviours();
	SetMachineLocked(false);
	AParams params(1);
	params.SetParam(0, 1.0f);
	SetSpeedModifierWalk(params);
	AUnit::UnitHasExitedBuilding(building, reason);
	SetCreatureSteerTraits();
}

void AActiveUnit::OnDestroy()
{
	m_pUnitManager->GetUnitIcons()->RemoveIcon(GetUID());
	LeaveFlock();
	AVisibleUnit::OnDestroy();
}

bool AActiveUnit::LoadUnitVariables()
{
	AUnit::LoadUnitVariables();
	Toshi::TRandom& random = jpog::GetGameRandom();
	for (int i = 0; i < VAR_COUNT; ++i)
		m_afVars[i] = random.GetFloat() * 0.2f + START_VARS[i];
	m_afVars[VAR_WASTE] = random.GetFloat() * 0.5f;
	m_afVars[VAR_HEALTH] = m_afTraits[TRAIT_HEALTH];
	m_afVars[VAR_AGE] = 0.0f;
	m_afVars[VAR_SEDATE] = 0.0f;
	return true;
}

bool AActiveUnit::LoadBaseDriveRates()
{
	for (int i = 0; i < DRIVE_RATE_COUNT; ++i)
	{
		TCString name;
		name.Format("%s%s", "Drive_", DRIVE_RATE_NAMES[i]);
		float& rate = m_afDriveRates[i];
		m_pTypeInfo->GetUnitAttribute(rate, name, "Drives");
		if (rate > 0.0f && rate < 1.0f)
			rate = 1.0f / (60.0f * (((1.0f - rate) * 0.2f) * 60.0f));
	}
	return true;
}

int AActiveUnit::GetTraitIndex(const TCString& name)
{
	for (int i = 0; i < 14; ++i)
	{
		if (name.CompareNoCase(AUnitTraits::GetTraitStringDirect(ETRAIT_ACTIVE, i), -1) == 0)
			return i; // quirk `unit-traits-base`: without the traits of the base classes
	}
	return AVisibleUnit::GetTraitIndex(name);
}

int AActiveUnit::GetNumTraits() const
{
	return TRAIT_TERRITORY;
}

JPOG_CONST_RESULT float AActiveUnit::GetVar(unsigned int index) const
{
	return m_afVars[index];
}

void AActiveUnit::SetVar(unsigned int index, float value)
{
	m_afVars[index] = value;
}

const char* AActiveUnit::GetVarName(unsigned int index) const
{
	return m_szVarNames[index];
}

int AActiveUnit::GetVarIndex(const TCString& name)
{
	int index;
	return FindName(m_szVarNames, VAR_COUNT, name, index) ? index : -1;
}

int AActiveUnit::GetDriveRateIndex(const TCString& name)
{
	int index;
	return FindName(DRIVE_RATE_NAMES, DRIVE_RATE_COUNT, name, index) ? index : -1;
}

JPOG_CONST_RESULT float AActiveUnit::GetDriveRate(unsigned int index) const
{
	return m_afDriveRates[index];
}

void AActiveUnit::AddCommandInstruction(ADirectivesList::eDirectiveTypesEnum type)
{
	m_oCommands.NewDirective(type);
}

JPOG_CONST_RESULT bool AActiveUnit::IsCommandListEmpty() const
{
	return m_oCommands.IsEmpty();
}

unsigned char AActiveUnit::GetCurrentDrive() const
{
	if (HasFlags(STATE_FORCE_STRESS))
		return 0x10;
	if (HasFlags(STATE_PANIC))
		return 0xB;
	switch (m_uiPrimaryDrive)
	{
	case 0x13:
		if (HasFlags(STATE_DISPLAY_INJURED))
			return 0x16;
		[[fallthrough]];
	case 0x14:
		if (m_pBehaviour)
			return static_cast<unsigned char>(m_pBehaviour->GetBehaviour());
		break;
	case 0x5:
		if (IsDinosaur() && static_cast<const AUnitDinosaur*>(this)->IsCarnivore() && m_afVars[VAR_FOOD_ENERGY] > 0.6f)
			return 0x19;
		break;
	default:
		break;
	}
	return m_uiPrimaryDrive;
}

void AActiveUnit::ForceDriveRefresh()
{
	if (m_pDriveManager)
		m_pDriveManager->ForceRefresh();
}

bool AActiveUnit::SetCommandMode()
{
	if (m_pDriveManager)
		m_pDriveManager->SetPrimaryDrive(0x13);
	m_uiPrimaryDrive = 0x13;
	m_uiCurrentDrive = 0x13;
	m_bIsDriveChanging = false;
	return true;
}

void AActiveUnit::OnLoadBehaviour()
{
}

AUnitBehaviour* AActiveUnit::GetBehaviour()
{
	return m_pBehaviour;
}

void AActiveUnit::ResetBehaviours()
{
	if (m_pBehaviour)
	{
		m_pBehaviour->ResetBehaviours();
		m_uiCurrentDrive = 0;
		m_bIsDriveChanging = false;
	}
	if (AAnimatableObject* object = GetAnimatableObject())
	{
		object->StopAllUserAnimations(false);
		object->SetAutoMovementBlending(true);
	}
	DrivesSwitched();
}

void AActiveUnit::DrivesSwitched()
{
	if (m_pSteer)
		m_pSteer->SetSpeedModifier(1.0f);
	if (AAnimatableObject* object = GetAnimatableObject())
	{
		object->GetRandAnimController().Clear();
		object->RemoveAllNotifications();
	}
	AUnitManager& manager = *AUnitManager::GetUnitManager();
	manager.FastLookupRemove(*this, m_uiCurrentDrive);
	manager.FastLookupInsert(*this, GetCurrentDrive());
	m_pActionUnit = nullptr;
}

void AActiveUnit::Imp_UpdateControl(float time)
{
	AVisibleUnit::Imp_UpdateControl(m_fDeltaTime); // quirk `unit-update-time`: the time of the last update
	if (IsDying())
		return;
	m_fDeltaTime = time;
	SetFlags(STATE_FAR_AWAY, false);

	// Units that aren't drawn are only updated once a second.
	if (GetAnimatableObject()->IsRender())
	{
		SetMovement(true);
		SetAesthetics(true);
		SetSimLOD(static_cast<AUnitLOD>(0));
	}
	else
	{
		m_fUpdatePhase = m_fUpdatePhase + m_fDeltaTime;
		const bool isUpdated = m_fUpdatePhase > 1.0f;
		SetMovement(isUpdated);
		SetAesthetics(isUpdated);
		SetSimLOD(static_cast<AUnitLOD>(isUpdated ? 0 : 2));
		if (!isUpdated)
			return;
		m_fUpdatePhase = m_fUpdatePhase - 1.0f;
		m_fDeltaTime = 1.0f;
		SetFlags(STATE_FAR_AWAY, true);
	}

	if (m_pBehaviour)
	{
		if (static_cast<int>(GetSimLOD()) == 2)
			return;
		if (m_uiCurrentDrive != m_uiPrimaryDrive)
			m_bIsDriveChanging = true;
		if (!m_bIsDriveChanging || HasFlags(STATE_MACHINE_LOCKED))
			m_pBehaviour->Update();
		else if (m_pBehaviour->SetBehaviour(m_uiPrimaryDrive))
		{
			m_uiCurrentDrive = m_uiPrimaryDrive;
			m_bIsDriveChanging = false;
			DrivesSwitched();
		}
	}

	if (HasFlags(STATE_NEAR_LURE))
	{
		m_fLureTime = m_fLureTime + time;
		if (m_fLureTime > scm_fLureTimeout)
			SetFlags(STATE_NEAR_LURE, false);
	}
}

bool AActiveUnit::Imp_UpdateMovement(float)
{
	return AVisibleUnit::Imp_UpdateMovement(m_fDeltaTime);
}

void AActiveUnit::Imp_UpdateAesthetics(float time)
{
	AVisibleUnit::Imp_UpdateAesthetics(time);
}

void AActiveUnit::GetSceneGraphType(bool& hasShadow, int& kind)
{
	hasShadow = true;
	kind = 1;
}

void AActiveUnit::RipUnitAttach(const AAnimBreakpoint* breakpoint)
{
	// Whether to attach it, the name of the animation, the unit, its size, and whether it depends on the target's.
	const AParams& params = breakpoint->GetUserData();
	if (params.GetParam(0).GetBool())
		AttachActionUnit(params.GetParam(2).GetString(), "Mouth", params.GetParam(3).GetFloat(),
		                 params.GetParam(4).GetBool());

	AUnit* unit = GetUnitFromProxy(m_pActionUnit);
	if (!unit || !unit->IsA(AVisibleUnit::m_sClass))
		return;
	if (AAnimatableObject* object = static_cast<AVisibleUnit*>(unit)->GetAnimatableObject())
		object->PlayAnimExplicit(jpog::FindAnimState("cap"), params.GetParam(1).GetString(),
		                         AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
		                         AAnimationRef::DEFAULT_ANIM_LOOP, false, AAnimationRef::DEFAULT_ANIM_PRIORITY,
		                         AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
		                         AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
		                         AAnimationRef::DEFAULT_ANIM_END);
}

void AActiveUnit::PlayAnimTargetCallback(const AAnimBreakpoint* breakpoint)
{
	AUnit* target = GetTargetedUnit();
	if (!target || !target->IsA(AVisibleUnit::m_sClass))
		return;
	const AParams& params = breakpoint->GetUserData();
	static_cast<AVisibleUnit*>(target)->GetAnimatableObject()->PlayAnimExplicit(
	    static_cast<OBJECT_ANIM_STATES>(params.GetParam(0).GetInt32()), params.GetParam(1).GetString(),
	    AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED, AAnimationRef::DEFAULT_ANIM_LOOP,
	    AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY,
	    AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION, AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION,
	    AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
}

APerception* AActiveUnit::GetPerception() const
{
	return m_pActivePerception;
}

float AActiveUnit::GetVisibility() const
{
	return m_fVisibility;
}

bool AActiveUnit::IsPlaymate(unsigned short flagId) const
{
	return HasFlagId(PLAYMATES, *this, flagId);
}

bool AActiveUnit::IsPreferredPrey(unsigned short flagId) const
{
	return HasFlagId(PREFERRED_PREY, *this, flagId);
}

bool AActiveUnit::WantThreatScale() const
{
	return HasFlags(STATE_THREAT_SCALE);
}

bool AActiveUnit::IsSerialiseable()
{
	return m_iAttachState != ATTACH_GRABBED;
}

bool AActiveUnit::IsUnitDead() const
{
	return m_afVars[VAR_HEALTH] < TMath::FLOATEPSILON || HasFlags(STATE_DEAD_POSE) || IsDying();
}

bool AActiveUnit::SquashUnit()
{
	GetAnimatableObject()->SetScaleDirect(TVector3(1.0f, 1.0f, 0.1f));
	m_afVars[VAR_HEALTH] = 0.0f;
	ForceDriveRefresh();
	SetKillCause(2u);
	if (IsDinosaur())
		AVisitorInterface::DinoSlaughtered(static_cast<AUnitDinosaur*>(this));
	return true;
}

bool AActiveUnit::CanBeSquashed()
{
	return true;
}

bool AActiveUnit::WantKilledEvent() const
{
	return false;
}

bool AActiveUnit::CanMusterAngryAttack() const
{
	return false;
}

bool AActiveUnit::SetKillCause(unsigned int)
{
	return false;
}

bool AActiveUnit::SetKillCause(const TCString&)
{
	return false;
}

void AActiveUnit::SetMass(float)
{
}

void AActiveUnit::SetRadius(float)
{
}

void AActiveUnit::SetStuckFlag(bool)
{
}

bool AActiveUnit::IsKnockRecoil(AUnit* unit)
{
	return !unit || unit->GetTrait(TRAIT_SIZE) >= 8.0f;
}

bool AActiveUnit::IsEnraged() const
{
	return false;
}

bool AActiveUnit::SetFenceShot(const TVector3&)
{
	return false;
}

bool AActiveUnit::CanRampage() const
{
	return HasFlags(STATE_ENRAGED);
}

bool AActiveUnit::IsRampaging() const
{
	return HasFlags(STATE_RAMPAGING);
}

bool AActiveUnit::EatUnit(float amount)
{
	return HasFlags(STATE_DECAYING) && UpdateDecay(amount);
}

bool AActiveUnit::SendParkEventInternal(const TWString& name)
{
	if (!IsDinosaur())
		return false;
	const int event = ADinoEventTypes::GetEventID(name, static_cast<AUnitDinosaur*>(this)->IsCarnivore() ? 1 : 0);
	if (event == -1)
		return false;
	AParkManager::GetParkEventSystem()->AddUnitEvent(event, m_pProxy, PPropertyValue(Imp_GetScreenName()));
	return true;
}

bool AActiveUnit::SendParkEventInternal(int event)
{
	if (event == -1 || !IsDinosaur())
		return false;
	const int id = ADinoEventTypes::GetEventID(static_cast<ADinoEventTypes::EDINO_EVENT_TYPES>(event),
	                                           static_cast<AUnitDinosaur*>(this)->IsCarnivore() ? 1 : 0);
	AParkManager::GetParkEventSystem()->AddUnitEvent(id, m_pProxy, PPropertyValue(Imp_GetScreenName()));
	return true;
}

// Targets and lures

AUnit* AActiveUnit::GetTargetedUnit()
{
	return GetUnitFromProxy(m_pTarget);
}

bool AActiveUnit::HasTarget()
{
	return GetTargetedUnit() != nullptr;
}

const TVector3& AActiveUnit::GetTargetPosition()
{
	return m_vTargetPosition;
}

void AActiveUnit::SetTargetPosition(const TVector3& position)
{
	m_vTargetPosition = position;
}

bool AActiveUnit::AcquireTarget(const TCString& name, UnitCompare compare, TManagedPtr<AUnitProxy>& target)
{
	if (m_pActivePerception)
	{
		const APerception::AvailabilityType type = APerception::GetAvailabilityTypeFromName(name);
		if (type == APerception::AVAILABILITY_COUNT)
			return false; // quirk `unit-keeps-target`: keeps the target
		const unsigned int id = compare ? m_pActivePerception->GetHighestUnitUID(type, *this, compare)
		                                : m_pActivePerception->GetHighestUnitUID(type, *this);
		if (id != 0)
		{
			m_pUnitManager->UnitRetrieveByUID(id, target);
			if (GetUnitFromProxy(target))
				return true;
		}
	}
	target = nullptr;
	return false;
}

bool AActiveUnit::AcquireTarget(UnitCompare compare, TManagedPtr<AUnitProxy>& target)
{
	if (m_pActivePerception)
	{
		const unsigned int id = m_pActivePerception->GetHighestUnitUID(*this, compare);
		if (id != 0)
		{
			m_pUnitManager->UnitRetrieveByUID(id, target);
			if (GetUnitFromProxy(target))
				return true;
		}
	}
	target = nullptr;
	return false;
}

bool AActiveUnit::IsUnitScaredOfMe(AUnit& unit)
{
	return static_cast<int>(unit.GetNNPerception()->GetOutputType(*this, static_cast<NNPERCEPTION_OUTPUTS>(0), 1.0f)) ==
	       3;
}

void AActiveUnit::SetIsNearLure(const TManagedPtr<AUnitProxy>& lure)
{
	if (HasFlags(STATE_NEAR_LURE))
		return;
	SetFlags(STATE_NEAR_LURE, true);
	m_fLureTime = 0.0f;
	m_pLure = lure;
}

void AActiveUnit::SetNoLongerNearLure()
{
	SetFlags(STATE_NEAR_LURE, false);
}

bool AActiveUnit::IsNearLure()
{
	return HasFlags(STATE_NEAR_LURE);
}

const TManagedPtr<AUnitProxy>& AActiveUnit::GetNearbyLure()
{
	return m_pLure;
}

// Herds

AFlock* AActiveUnit::GetFlock() const
{
	return m_pFlock;
}

void AActiveUnit::SetFlock(AFlock* flock)
{
	if (!flock)
		SetFlags(STATE_FLOCK_HUNGER, false);
	m_pFlock = flock;
}

bool AActiveUnit::WantFlockImpulse() const
{
	return !HasFlags(STATE_NO_FLOCK_IMPULSE);
}

bool AActiveUnit::JoinFlock(AUnit& unit)
{
	if (!unit.IsA(m_sClass))
		return false;
	AFlock* flock = unit.GetFlock();
	if (flock && GetFlock() == flock)
		return true;
	LeaveFlock();

	AFlockManager& manager = *m_pUnitManager->GetFlockManager();
	if (!flock)
	{
		flock = manager.CreateFlock();
		const float cohesion = unit.GetTrait(TRAIT_FLOCK_COHESION);
		const float separation = unit.GetTrait(TRAIT_FLOCK_SEPARATION);
		const float radius = unit.GetTrait(TRAIT_FLOCK_RADIUS);
		flock->Create(static_cast<AFlock::FLOCK_MODES>(1), cohesion, separation, radius,
		              static_cast<int>(unit.GetTrait(TRAIT_FLOCK_SIZE)));
		unit.SetFlock(flock);
		manager.JoinFlock(flock, unit.GetUID());
		flock->SetAlpha(unit.GetUID());
	}
	if (!manager.JoinFlock(flock, GetUID()))
		return false;
	SetFlock(flock);
	// It leads if it is clearly larger.
	if (const AUnit* alpha = flock->GetAlphaUnit())
	{
		const float size = GetNNPerception()->GetInputs()[INPUT_SIZE];
		if (size - alpha->GetNNPerception()->GetInputs()[INPUT_SIZE] > 0.05f)
			flock->SetAlpha(GetUID());
	}
	return true;
}

void AActiveUnit::LeaveFlock()
{
	if (!m_pFlock)
		return;
	if (HasFlags(STATE_FLOCK_HUNGER))
	{
		SetFlags(STATE_FLOCK_HUNGER, false);
		m_pFlock->SetFlockNeed(1, false);
	}
	m_pUnitManager->GetFlockManager()->LeaveFlock(m_pFlock, GetUID());
	SetFlock(nullptr);
}

bool AActiveUnit::IsAwayFromFlock(float radiusFactor)
{
	AFlock* flock = GetFlock();
	if (!flock)
		return false;
	TVector3 offset = flock->GetCentreMass();
	offset.Subtract(m_pSteer->GetPosition());
	const float radius = flock->GetFlockRadius() * radiusFactor;
	const float radiusSq = radius * radius;
	return radiusSq < offset.MagnitudeSq();
}

bool AActiveUnit::IsFlockAlpha() const
{
	return m_pFlock && m_pFlock->GetAlphaUnit() == this;
}

bool AActiveUnit::IsGroupHunt() const
{
	return HasFlags(STATE_GROUP_HUNT);
}

// Territory

AUnitTerritory* AActiveUnit::GetTerritory() const
{
	return m_pTerritory;
}

bool AActiveUnit::SeekRandomPointInsideTerritory(float radiusFactor)
{
	if (!m_pSteer || !m_pTerritory)
		return false;
	const float radius = m_pTerritory->GetTerritoryRadius() * radiusFactor;
	m_pTarget = nullptr;
	m_pSteer->ClearTarget();
	m_vTargetPosition = m_pTerritory->GetTerritoryCentre();
	Toshi::TRandom& random = jpog::GetGameRandom();
	m_vTargetPosition.x = random.GetFloat2() * radius + m_vTargetPosition.x;
	m_vTargetPosition.z = random.GetFloat2() * radius + m_vTargetPosition.z;
	AParkManager::GetTerrain()->SafeGetHeightPositionSet(m_vTargetPosition);
	return m_pSteer->Command_SetTargetPoint(m_vTargetPosition, nullptr);
}

bool AActiveUnit::IsUnitInsideTerritory(float radiusFactor)
{
	if (!m_pTerritory)
		return false;
	const TVector3 offset = m_pTerritory->GetTerritoryCentre() - m_pSteer->GetPosition();
	const float distanceSq = offset.MagnitudeSq();
	const float radiusSq = m_pTerritory->GetTerritoryRadiusSq() * radiusFactor;
	return distanceSq < radiusSq;
}

bool AActiveUnit::IsTerritoryAllowed() const
{
	if (!IsDinosaur() || static_cast<const AUnitDinosaur*>(this)->IsCarnivore())
		return true;
	const unsigned char drive = GetCurrentDrive();
	return drive != 0x5 && drive != 0x6 && drive != 0x8;
}

bool AActiveUnit::IsTerritoryScriptRunning() const
{
	return HasFlags(STATE_TERRITORY_SCRIPT);
}

bool AActiveUnit::IsTerritorialLocked() const
{
	return HasFlags(STATE_TERRITORY_LOCKED);
}

bool AActiveUnit::IsTerritorialDefense() const
{
	return HasFlags(STATE_TERRITORIAL_DEFENSE);
}

bool AActiveUnit::IsTerritorial() const
{
	return HasFlags(STATE_TERRITORIAL);
}

void AActiveUnit::SetDefendTerritory(bool isDefended)
{
	SetFlags(STATE_DEFEND_TERRITORY, isDefended);
}

bool AActiveUnit::IsDefendTerritory() const
{
	return HasFlags(STATE_DEFEND_TERRITORY);
}

void AActiveUnit::SetTerritoryUpdateNeeded(bool isNeeded)
{
	SetFlags(STATE_TERRITORY_UPDATE, isNeeded);
}

bool AActiveUnit::IsTerritoryUpdateNeeded() const
{
	return HasFlags(STATE_TERRITORY_UPDATE);
}

// Fights and movement

bool AActiveUnit::HasMusterTarget() const
{
	return GetUnitFromProxy(m_pMusterTarget) != nullptr;
}

bool AActiveUnit::CreateKnockMusterZone(bool isCalm, AUnit* target)
{
	TManagedPtr<AUnitProxy> ignored;
	AcquireTarget(KnockMusterCompare, ignored); // which tells all of the species
	if (IsDinosaur() && static_cast<AUnitDinosaur*>(this)->IsCarnivore())
	{
		if (!target)
			target = GetTargetedUnit();
		if (target)
		{
			if (target->IsDinosaur() && CanMusterAngryAttack() && HasFlags(STATE_ENRAGED) && !isCalm)
				SetFlags(STATE_MUSTER_ANGRY_ATTACK, true);
			static_cast<AUnitDinosaur*>(this)->MusterUnit(TVector3::VEC_POSX, *target,
			                                              static_cast<AUnitDinosaur::EMUSTERPRIORITY>(1));
		}
	}
	return true;
}

bool AActiveUnit::IsLatchedOn()
{
	return m_iAttachState == ATTACH_LATCHING || m_iAttachState == ATTACH_LATCHED || m_iAttachState == ATTACH_FALLING ||
	       m_iAttachState == ATTACH_FENCE_FALL;
}

bool AActiveUnit::HasSteerEffectInternal() const
{
	return m_iAttachState != ATTACH_NONE;
}

void AActiveUnit::InterpolatePos(TVector3& result, const TVector3& from, const TVector3& to, const TVector3& direction,
                                 float distance, float amount)
{
	const TVector3 offset = to - from;
	TVector3 flat(offset.x, 0.0f, offset.z);
	const float length = flat.Magnitude();
	if (std::fabs(length) < 0.0001f)
		flat = direction;
	else
		flat.Normalise();
	result = flat;
	const float part = (length - distance) * amount;
	result.Multiply(part);
	result.Add(from);
	result.y = amount * offset.y + result.y;
}

void AActiveUnit::InterpolateDir(TVector3& result, const TVector3& from, const TVector3& to, float amount)
{
	const float cosine = TVector3::DotProduct(to, from);
	float angle = 0.0f;
	if (cosine < 1.0f)
	{
		const float full = TMath::ACos(cosine);
		if (std::fabs(full) >= 0.00001f)
		{
			angle = amount * full;
			TVector3 cross;
			cross.CrossProduct(from, to);
			if (cross.y < 0.0f)
				angle = -angle;
		}
	}
	result = from;
	result.RotateY(angle);
}

bool AActiveUnit::LookAtPosition(const TVector3& position, bool isInstant, float speed)
{
	AAnimatableObject& object = *GetAnimatableObject();
	ALocator* head = object.GetLocatorSet()->GetLocator("D_Head");
	if (!head)
		return false;
	TVector3 headPosition;
	head->GetTranslate(headPosition);
	const TVector3 facing = object.IsFacingLocked() ? object.GetFacing() : m_pSteer->GetFacingDir();
	const float horizontal = GetTrait(TRAIT_LOOK_HORIZONTAL);
	const float vertical = GetTrait(TRAIT_LOOK_VERTICAL);
	return object.SeekStart(position, headPosition, facing, isInstant, speed, horizontal, vertical);
}

bool AActiveUnit::IsRoad(const TVector3& position, float radius)
{
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const int distance = static_cast<int>(radius * 0.24f) * 4 + 4;
	const int z = static_cast<int>(position.z);
	const int x = static_cast<int>(position.x);
	const int sizeX = static_cast<int>(terrain.GetHeightField()->GetFieldSizeX());
	const int sizeZ = static_cast<int>(terrain.GetHeightField()->GetFieldSizeZ());
	const int endX = std::clamp(x + distance, 0, sizeX);
	const int endZ = std::clamp(z + distance, 0, sizeZ);
	for (int cellX = std::clamp(x - distance, 0, sizeX); cellX <= endX; cellX += 4)
	{
		for (int cellZ = std::clamp(z - distance, 0, sizeZ); cellZ <= endZ; cellZ += 4)
		{
			if (terrain.IsRoad(cellX, cellZ))
				return true;
		}
	}
	return false;
}

void AActiveUnit::SetCreatureSteerTraits()
{
	if (!m_pSteer->IsA(ACreatureSteer::m_sClass))
		return;
	ACreatureSteer& steer = static_cast<ACreatureSteer&>(*m_pSteer);
	steer.SetPathStraightening(GetTrait(TRAIT_PATH_STRAIGHTENING));
	steer.SetFieldWeight(GetTrait(TRAIT_FIELD_WEIGHT));
	steer.SetPlanStaightening(GetTrait(TRAIT_PLAN_STRAIGHTENING));
	steer.SetTurnSpeedDampener(GetTrait(TRAIT_TURN_DAMPENER));
	steer.SetLevel(static_cast<unsigned int>(static_cast<int>(GetTrait(TRAIT_STEER_LEVEL))));
	if ((m_uiFlags & FLAG_STEERS_AS_VEHICLE) != 0)
		steer.SetVehicleType(static_cast<ASteer::ASteerType>(1));
}

void AActiveUnit::SetUnitStuck(bool isStuck)
{
	SetStuckFlag(isStuck);
	AUnitDinosaur& dinosaur = static_cast<AUnitDinosaur&>(*this);
	if (isStuck)
	{
		if (!IsDinosaur())
			return;
		if (HasFlags(STATE_ENRAGED))
		{
			if (HasFlags(STATE_RAMPAGING))
				dinosaur.DecreaseRampageTime(10000.0f);
		}
		else if (!dinosaur.IsComatose())
			m_afVars[VAR_STRESS] = 1.0f;
	}
	else if (m_pSteer->IsA(ACreatureSteer::m_sClass))
	{
		ACreatureSteer& steer = static_cast<ACreatureSteer&>(*m_pSteer);
		if (!steer.GetSteerStuck())
			return;
		steer.ClearSteerStuck();
		if (IsDinosaur() && dinosaur.IsComatose())
			dinosaur.ClearComatose();
	}
}

bool AActiveUnit::SetSpeedModifierInternal(float modifier)
{
	const AAnimatableObject* object = GetAnimatableObject();
	if (object && (const_cast<AAnimatableObject*>(object)->IsMoveInjured() || (m_uiFlags & FLAG_CANNOT_RUN) != 0))
		return SetSpeedModifierWalkInternal(modifier);
	if (!m_pSteer)
		return false;
	if (IsFlockAlpha())
		modifier = modifier * 0.8f;
	return m_pSteer->SetSpeedModifier(modifier);
}

bool AActiveUnit::SetSpeedModifierWalkInternal(float modifier)
{
	if (!m_pSteer || !GetAnimatableObject())
		return false;
	const float runSpeed = GetAnimatableObject()->GetWalkAnimSpeed();
	if (runSpeed < TMath::FLOATEPSILON)
		return false;
	const float inverse = 1.0f / runSpeed;
	const float scaled = modifier * inverse;
	float speed = (jpog::GetGameRandom().GetFloat2() * 0.2f + 1.0f) * scaled;
	if (IsFlockAlpha())
		speed = 0.7f * speed;
	return m_pSteer->SetSpeedModifier(speed);
}

// States

bool AActiveUnit::SetDefenseRoar(bool isOn)
{
	if (!isOn)
		m_pDefenseTarget = nullptr;
	SetFlags(STATE_DEFENSE_ROAR, isOn);
	return true;
}

bool AActiveUnit::IsDefenseRoar() const
{
	return HasFlags(STATE_DEFENSE_ROAR);
}

bool AActiveUnit::SetSick(bool isSick)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return false;
	if (!object->IsMoveInjured() && isSick)
		SendParkEventInternal(ADinoEventTypes::EDINO_EVENT_KILLED);
	return object->SetMoveInjured(isSick);
}

bool AActiveUnit::IsHurt() const
{
	return HasFlags(STATE_HURT);
}

bool AActiveUnit::IsEdible() const
{
	return IsUnitDead() && !HasFlags(STATE_DECAYED);
}

// The parameters of the machine: how fast it decays, how much is left, and the last step of the sound of the flies.
bool AActiveUnit::UpdateDecay(float amount)
{
	AAnimatableObject& object = *GetAnimatableObject();
	if (HasFlags(STATE_DECAYING))
	{
		AParams& params = m_pBehaviour->GetPassedParams();
		float left = params.GetParam(1).GetFloat() - amount;
		if (left <= 0.0f)
		{
			left = 1.0f; // for the next stage, in which it disappears
			SetFlags(STATE_DECAYING, false);
			SetFlags(STATE_DECAYED, true);
			if (IsDinosaur())
			{
				object.SetMaterialBlend(1, -1, -1, -1);
				object.SetMaterialBlendAlpha(0x80, 0, 0, 0);
			}
		}
		else
		{
			const int channel = GetLoopingSound(SOUND_FLIES);
			if (IsDinosaur())
				object.SetMaterialBlendAlpha(0x80, static_cast<unsigned char>(static_cast<int>(left * 128.0f)), 0, 0);
			if (channel >= 0)
			{
				const float volume = 1.0f - left;
				const int step = TMath::FloorToInt(volume * 10.0f);
				if (step > params.GetParam(2).GetInt32())
				{
					ASoundManager::GetInstance()->SetVolume(channel, volume);
					params.SetParam(2, step);
				}
			}
		}
		params.SetParam(1, left);
		return false;
	}
	if (!HasFlags(STATE_DECAYED))
		return true;

	AParams& params = m_pBehaviour->GetPassedParams();
	const float left = params.GetParam(1).GetFloat() - m_fDeltaTime * 0.05f;
	const bool isGone = left <= 0.0f;
	const float alpha = isGone ? 0.0f : left;
	if (IsDinosaur())
		object.SetMaterialBlendAlpha(static_cast<unsigned char>(static_cast<int>(alpha * 128.0f)), 0, 0, 0);
	params.SetParam(1, alpha);
	return isGone;
}

void AActiveUnit::SetNoAttackFlags(unsigned int flags)
{
	m_uiNoAttackFlags = flags;
}

void AActiveUnit::SetNoAttackEnable(bool isEnabled)
{
	SetFlags(STATE_NO_ATTACK, isEnabled);
}

void AActiveUnit::SetDisplayPanic(bool isShown)
{
	SetFlags(STATE_PANIC, isShown);
}

void AActiveUnit::SetDisallowRestState(bool isDisallowed)
{
	SetFlags(STATE_DISALLOW_REST, isDisallowed);
}

void AActiveUnit::SetMachineLocked(bool isLocked)
{
	SetFlags(STATE_MACHINE_LOCKED, isLocked);
}

bool AActiveUnit::IsMachineLocked() const
{
	return HasFlags(STATE_MACHINE_LOCKED);
}

bool AActiveUnit::PhotoFlashUnit()
{
	return true;
}

bool AActiveUnit::AttachActionUnit(const TCString& type, const TCString& locator, float size, bool isTargetScaled)
{
	m_pActionUnit = nullptr;
	if (AParkManager::GetParkManager()->IsPaused())
		return false;
	ALocator* place = GetAnimatableObject()->GetLocatorSet()->GetLocator(locator);
	if (!place)
		return false;
	TVector3 position;
	place->GetTranslate(position);
	AUnit* unit = m_pUnitManager->CreateUnit(static_cast<const char*>(type), position, TVector3::VEC_POSX);
	if (!unit)
		return false;

	float scale = size;
	AUnit* target = isTargetScaled ? GetTargetedUnit() : nullptr;
	if (target && target->GetNNPerception())
	{
		const float targetSize = size * target->GetNNPerception()->GetInputs()[INPUT_SIZE];
		if (targetSize != 0.0f)
		{
			scale = targetSize;
			TMath::Clip(scale, 0.6f, 1.0f);
		}
	}
	AAnimatableObject& object = *static_cast<AVisibleUnit*>(unit)->GetAnimatableObject();
	object.AttachToUnit(GetAnimatableObject(), place, nullptr);
	object.SetAutoMovementBlending(false);
	unit->SetSize(scale);
	m_pActionUnit = jpog::GetUnitProxy(*unit);
	return true;
}

bool AActiveUnit::DestroyUnit(AUnit* unit)
{
	unit->GetSteer().ClearTarget();
	if (unit->IsA(AVisibleUnit::m_sClass))
	{
		AVisibleUnit& visible = static_cast<AVisibleUnit&>(*unit);
		visible.SetHashing(false);
		visible.SetControl(false);
		visible.SetMovement(false);
		visible.SetAesthetics(false);
		m_pUnitManager->DestroyUnit(unit);
	}
	return true;
}
