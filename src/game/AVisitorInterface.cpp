#include "game/AVisitorInterface.h"

#include "game/AAccessor.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/AAttachmentObject.h"
#include "game/AConstants.h"
#include "game/ACreatureSteer.h"
#include "game/AFeatureInfo.h"
#include "game/ALODRoadSteer.h"
#include "game/AModalDialogState.h"
#include "game/AMoveAnimationSet.h"
#include "game/AParkGuestbookDialog.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitIcons.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AUnitTraits.h"
#include "game/AVisitorAllTypes.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;
using Toshi::TWString;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AVisitorInterface, AVisibleUnit, 0x30000)

const char* AVisitorInterface::m_szCodeDriveNames[DRIVE_COUNT] = {"hunger",  "waste", "fatigue",
                                                                  "dinoexp", "sat",   "sec"};

const TClass& AVisitorInterface::sm_rDinoSteerClass = ACreatureSteer::m_sClass;
const TClass& AVisitorInterface::sm_rRoadSteerClass = ALODRoadSteer::m_sClass;
const int AVisitorInterface::sm_ciMaxDinoSteeringCount = 20;
const int AVisitorInterface::sm_ciHighDinoSteeringCount = 10;
const AVisitorData::VisitorThoughts AVisitorInterface::sm_caThoughtForExpQualityComment[AEQualities::COMMENT_COUNT] = {
    AVisitorData::VTHOUGHTS_NONE,
    AVisitorData::VTHOUGHTS_DINOEXP_LOW_DINOS,
    AVisitorData::VTHOUGHTS_DINOEXP_HIGH_DINOS,
    AVisitorData::VTHOUGHTS_DINOEXP_LOW_QUALITIES,
    AVisitorData::VTHOUGHTS_DINOEXP_HIGH_QUALITIES,
    AVisitorData::VTHOUGHTS_DINOEXP_LOW_VIOLENT,
    AVisitorData::VTHOUGHTS_DINOEXP_LOW_NONVIOLENT,
    AVisitorData::VTHOUGHTS_DINOEXP_LOW_ENVIRONMENT,
    AVisitorData::VTHOUGHTS_DINOEXP_HIGH_VIOLENT,
    AVisitorData::VTHOUGHTS_DINOEXP_HIGH_NONVIOLENT,
    AVisitorData::VTHOUGHTS_DINOEXP_HIGH_ENVIRONMENT};
const ANamedAnimation AVisitorInterface::sm_oIdlePointAnim("idle_pt_loop");
const ANamedAnimation AVisitorInterface::sm_oFallBackAnim("fall_st");
const ANamedAnimation AVisitorInterface::sm_oHitBackAnim("hit_bk");
int AVisitorInterface::sm_aiCrowdChannels[4] = {-1, -1, -1, -1};
int AVisitorInterface::sm_iCloseCrowdScore = 0;
int AVisitorInterface::sm_iFarCrowdScore = 0;
int AVisitorInterface::sm_iDinoSteeringCount = 0;
AMoveAnimationSet* AVisitorInterface::sm_poWaitRescueAnims = nullptr;
float AVisitorInterface::sm_fUmbrellaTimeCount = 0.0f;
int AVisitorInterface::sm_iUmbrellaUpCount = 0;
bool AVisitorInterface::sm_bInitialisedTraits = false;
float AVisitorInterface::sm_fDriveUpdateTime = 0.0f;
AVisitorAllTypes* AVisitorInterface::sm_poAllTypes = nullptr;
float AVisitorInterface::sm_fOneSecondCount = 0.0f;
AUnitOrders* AVisitorInterface::ms_poUnitOrders = nullptr;
float AVisitorInterface::sm_afStaticTraits[19];
AAccessorTable AVisitorInterface::sm_oAccessorTable;
TPCString AVisitorInterface::sm_pAutoRescueFeature;

TObject* AVisitorInterface::CreateObject()
{
	return nullptr;
}

TObject* AVisitorInterface::CreateObjectInPlace(void*)
{
	return nullptr;
}

void AVisitorInterface::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(AVisibleUnit::StaticGetAccessorTable());
	const auto add = [](const char* name, void (AVisitorInterface::*get)(PPropertyValue&))
	{ sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr, nullptr, nullptr); };
	add("VisitorName", &AVisitorInterface::GetVisitorNameAux);
	add("VisitorType", &AVisitorInterface::GetVisitorType);
	add("VisitorMoney", &AVisitorInterface::GetVisitorMoney);
	add("VisitorComment", &AVisitorInterface::GetVisitorCommentAux);
	add("VisitorDinoSpeciesSeen", &AVisitorInterface::GetNumDinoSpeciesSeen);
	add("VisitorSecurity", &AVisitorInterface::GetVisitorSecurity);
	add("VisitorDinoExp", &AVisitorInterface::GetVisitorDinoExp);
	add("VisitorUmbrella", &AVisitorInterface::GetVisitorStatusUmbrella);
	add("VisitorSouvenir", &AVisitorInterface::GetVisitorStatusSouvenir);
	add("VisitorRescue", &AVisitorInterface::GetVisitorStatusRescue);

	sm_poAllTypes = new AVisitorAllTypes;
	sm_poAllTypes->CreateIfNeeded();
	sm_poWaitRescueAnims = new AMoveAnimationSet(true);
	sm_poWaitRescueAnims->m_sStationary = "lkup_lp";
	sm_pAutoRescueFeature = TSystem::GetCStringPool()->Get("AutoRescue");
	StaticGetOrders();
}

void AVisitorInterface::DeinitialiseStatic()
{
	delete sm_poAllTypes;
	sm_poAllTypes = nullptr;
	delete sm_poWaitRescueAnims;
	sm_poWaitRescueAnims = nullptr;
}

AVisitorInterface::AVisitorInterface()
    : m_iThought(0), m_iState(0), m_uiIcon(0), m_uiWanderRandomCount(0), m_uiType(0), m_uiExperienceModifierIndex(0),
      m_uiMessageStyle(0), m_uiStateCount(0), m_iAttraction(0), m_uiNumAestheticBoosts(0), m_uiIgnoreDinoTime(0),
      m_uiDinoInterest(0), m_uiVisitorFlags(0), m_afDrives{}, m_uiEntryFee(0), m_fEntryTime(0.0f), m_uiCash(0),
      m_uiExpectedPayment(0), m_fDinoCheckTime(0.0f), m_fThoughtTime(0.0f), m_fIconTime(0.0f), m_fStateTime(0.0f),
      m_uiLastAttractionBuilding(0), m_fSteerInteractionCheckTime(0.0f), m_oName{}, m_pAttachment(new AAttachmentObject)
{
}

AVisitorInterface::~AVisitorInterface()
{
	delete m_pAttachment;
}

void AVisitorInterface::Initialise(unsigned char type, unsigned int entryFee)
{
	using Types = AConstantTypes;
	m_uiType = type;
	m_uiEntryFee = entryFee;
	m_oBehaviour.Create();
	m_fEntryTime = AParkManager::GetParkTime()->GetTotalParkTime();
	for (float& drive : m_afDrives)
		drive = 0.0f;

	Toshi::TRandom& random = jpog::GetGameRandom();
	m_uiCash = AConstants::GetIntConstant(Types::VisStartingMoneyBase) +
	           random.GetInt(0, AConstants::GetIntConstant(Types::VisStartingMoneyRange));
	float bonus = 0.0f;
	const auto lowFee = static_cast<unsigned int>(AConstants::GetIntConstant(Types::VisStartingLowEfeeValue));
	if (entryFee < lowFee)
	{
		bonus = static_cast<float>(lowFee - entryFee) *
		        AConstants::GetFloatConstant(Types::VisStartingLowEfeeSatBonus) / static_cast<float>(lowFee);
	}
	const auto start = [&random](Types::eFloatConstants base, Types::eFloatConstants range)
	{ return random.GetFloat() * AConstants::GetFloatConstant(range) + AConstants::GetFloatConstant(base); };
	m_afDrives[DRIVE_HUNGER] = start(Types::VisStartingHungerBase, Types::VisStartingHungerRange);
	m_afDrives[DRIVE_WASTE] = start(Types::VisStartingWasteBase, Types::VisStartingWasteRange);
	m_afDrives[DRIVE_FATIGUE] = start(Types::VisStartingFatigueBase, Types::VisStartingFatigueRange);
	m_afDrives[DRIVE_SATISFACTION] = start(Types::VisStartingSatBase, Types::VisStartingSatRange) + bonus;
	const float security = start(Types::VisStartingSecBase, Types::VisStartingSecRange);
	m_afDrives[DRIVE_SECURITY] = security * (-0.4f + 1.0f) + AParkManager::GetParkInfo()->GetAverageSec() * 0.4f;
	m_uiExperienceModifierIndex = 0;
	m_uiMessageStyle = static_cast<unsigned char>(random.GetInt(0, 30));
	m_uiIgnoreDinoTime = static_cast<unsigned char>(GetDinoAttractionStartLevel());

	sm_poAllTypes->AssignRandomVisitorName(m_oName, sm_poAllTypes->GetTypeInfo(m_uiType));
	m_pAttachment->SetOwner(*this, TSystem::GetCStringPool()->Get("h_R_Hand"));
	AUnitManager::GetUnitManager()->GetUnitIcons()->AddIcon(this, false);
	m_fSteerInteractionCheckTime =
	    random.GetFloat() * AConstants::GetFloatConstant(Types::VisSteerInteractionCheckPeriod);
	SetToAutoWalkMode(SETMODE_DESIRED);
}

void AVisitorInterface::OnDestroy()
{
	if (GetSteer().IsA(sm_rDinoSteerClass) && sm_iDinoSteeringCount > 0)
		--sm_iDinoSteeringCount;
	if (GetCurrentState() != AVisitorData::VSTATE_DEAD)
	{
		AParkManager::GetParkInfo()->VisitorLeavingPark(
		    *this, ConvertStateThoughtToIndex(GetCurrentState(), GetCurrentThought()));
	}
	AUnitManager::GetUnitManager()->GetUnitIcons()->RemoveIcon(this);
	AVisibleUnit::OnDestroy();
}

AVisitorInterface* AVisitorInterface::SpawnNewVisitor(unsigned int entryFee, int type)
{
	if (type < 0)
		type = sm_poAllTypes->ChooseRandomVisitorType();
	const auto visitorType = static_cast<unsigned char>(type);
	auto* visitor = static_cast<AVisitorInterface*>(AUnitManager::GetUnitManager()->CreateUnit(
	    sm_poAllTypes->GetTypeInfo(visitorType).GetTypeName(), TVector3::VEC_ZERO, TVector3::VEC_POSX));
	visitor->Initialise(visitorType, entryFee);
	AParkManager::GetParkInfo()->VisitorEnteredPark(*visitor);
	return visitor;
}

void AVisitorInterface::LoadTraits()
{
	if (sm_bInitialisedTraits)
		return;
	sm_bInitialisedTraits = true;
	const PProperties* section = m_pTypeInfo->GetSubSection("Traits");
	const int count = GetNumTraits();
	for (int i = 0; i < count; ++i)
	{
		const char* name = AUnitTraits::GetTraitString(i);
		sm_afStaticTraits[i] = 0.0f;
		m_pTypeInfo->GetUnitAttribute(sm_afStaticTraits[i], TSystem::GetCStringPool()->Get(name), section);
	}
}

int AVisitorInterface::GetNumTraits() const
{
	return 19;
}

void AVisitorInterface::SetTrait(unsigned int, float)
{
}

float AVisitorInterface::GetTrait(unsigned int index) const
{
	return sm_afStaticTraits[index];
}

bool AVisitorInterface::IsSerialiseable()
{
	return true;
}

bool AVisitorInterface::Serialise(ASaveData& data)
{
	SerialiseSteeringObject(data);
	data.PutValue("VisitorDrives", m_afDrives, DRIVE_COUNT);
	data.PutValue("VisitorEntryFee", m_uiEntryFee);
	data.PutValue("WanderRandomCount", m_uiWanderRandomCount);
	data.PutValue("Flags", m_uiVisitorFlags);
	data.PutValue("EntryTime", m_fEntryTime);
	data.PutValue("Cash", m_uiCash);
	data.PutValue("ExpectedFee", m_uiExpectedPayment);
	data.PutValue("VisitorType", m_uiType);
	data.PutValue("ExperienceModifierIndex", m_uiExperienceModifierIndex);
	data.PutValue("MsgStyle", m_uiMessageStyle);
	data.PutValue("DinoCheckCount", m_fDinoCheckTime);
	data.PutValue("CurrentThought", static_cast<unsigned char>(m_iThought));
	data.PutValue("CurrentIcon", m_uiIcon);
	data.PutValue("CurrentState", static_cast<unsigned char>(m_iState));
	data.PutValue("TimeThought", m_fThoughtTime);
	data.PutValue("TimeIcon", m_fIconTime);
	data.PutValue("TimeState", m_fStateTime);
	data.PutValue("StateCount", m_uiStateCount);
	data.PutValue("FirstNameIndex", m_oName.m_uiFirstName);
	data.PutValue("LastNameIndex", m_oName.m_uiLastName);
	data.PutValue("LocationIndex", m_oName.m_uiLocation);
	data.PutValue("AttractionNum", static_cast<unsigned char>(m_iAttraction));
	data.PutValue("NumAestheticBoosts", m_uiNumAestheticBoosts);
	data.PutValue("SteerInteractionCheckTime", m_fSteerInteractionCheckTime);
	m_oDinoExperience.Serialise(data);
	data.PutValue("IgnoreDinoTime", m_uiIgnoreDinoTime);
	data.PutValue("LastAttractionBuildingId", m_uiLastAttractionBuilding);
	return true;
}

bool AVisitorInterface::Deserialise(ASaveData& data)
{
	Initialise(0, 0);
	DeserialiseSteeringObject(data);
	if (GetSteer().IsA(sm_rDinoSteerClass))
		++sm_iDinoSteeringCount;
	// Older games don't have all values.
	const auto getOptional = [&data](const char* name, auto& value)
	{
		if (!data.IsASCII() || data.IsLabelValid(name))
			data.GetValue(name, value);
		else
			value = {};
	};
	const auto getSigned = [&data](const char* name, signed char& value)
	{
		unsigned char byte = 0;
		data.GetValue(name, byte);
		value = static_cast<signed char>(byte);
	};
	data.GetValue("VisitorDrives", m_afDrives, DRIVE_COUNT);
	data.GetValue("VisitorEntryFee", m_uiEntryFee);
	data.GetValue("WanderRandomCount", m_uiWanderRandomCount);
	data.GetValue("Flags", m_uiVisitorFlags);
	SetVisitorFlag(VISITOR_ATTACHED, false);
	data.GetValue("EntryTime", m_fEntryTime);
	data.GetValue("Cash", m_uiCash);
	data.GetValue("ExpectedFee", m_uiExpectedPayment);
	data.GetValue("VisitorType", m_uiType);
	data.GetValue("ExperienceModifierIndex", m_uiExperienceModifierIndex);
	data.GetValue("MsgStyle", m_uiMessageStyle);
	data.GetValue("DinoCheckCount", m_fDinoCheckTime);
	getSigned("CurrentThought", m_iThought);
	data.GetValue("CurrentIcon", m_uiIcon);
	getSigned("CurrentState", m_iState);
	data.GetValue("TimeThought", m_fThoughtTime);
	data.GetValue("TimeIcon", m_fIconTime);
	data.GetValue("TimeState", m_fStateTime);
	data.GetValue("StateCount", m_uiStateCount);
	data.GetValue("FirstNameIndex", m_oName.m_uiFirstName);
	data.GetValue("LastNameIndex", m_oName.m_uiLastName);
	if (!data.IsASCII() || data.IsLabelValid("LocationIndex"))
		data.GetValue("LocationIndex", m_oName.m_uiLocation); // otherwise the random one of Initialise
	unsigned char attraction = 0;
	getOptional("AttractionNum", attraction);
	m_iAttraction = static_cast<signed char>(attraction);
	getOptional("NumAestheticBoosts", m_uiNumAestheticBoosts);
	getOptional("SteerInteractionCheckTime", m_fSteerInteractionCheckTime);
	m_oDinoExperience.Deserialise(data);
	if (data.GetClassVersionMajor(m_sClass) > 2)
	{
		data.GetValue("IgnoreDinoTime", m_uiIgnoreDinoTime);
		data.GetValue("LastAttractionBuildingId", m_uiLastAttractionBuilding);
	}

	AParkInfo* info = AParkManager::GetParkInfo();
	if (GetCurrentState() == AVisitorData::VSTATE_DEAD)
	{
		// Shows the end of the animation at once.
		AAnimatableObject* object = GetAnimatableObject();
		object->SetAutoMovementBlending(false);
		const AAnimationRef* played = object->PlayAnimExplicit(
		    sm_oHitBackAnim.m_eState, sm_oHitBackAnim.m_sName, AAnimationRef::DEFAULT_ANIM_WEIGHT,
		    AAnimationRef::DEFAULT_ANIM_SPEED, AAnimationRef::DEFAULT_ANIM_LOOP, AAnimationRef::DEFAULT_NOTIFY_MODE,
		    AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
		    AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
		    AAnimationRef::DEFAULT_ANIM_END);
		if (played)
		{
			auto* animation = const_cast<AAnimationRef*>(played);
			object->SetAnimParamsDirect(animation, 1.0f, 1.0f, object->GetAnimLength(animation));
			object->SetLockLastPose(sm_oHitBackAnim.m_eState, sm_oHitBackAnim.m_sName, true);
		}
		return true;
	}
	if (IsInPanicState())
		SetToAutoRunMode(SETMODE_DIRECT);
	else
		SetToAutoWalkMode(SETMODE_DIRECT);
	switch (GetCurrentState())
	{
	case AVisitorData::VSTATE_OFFROAD_PANIC:
	case AVisitorData::VSTATE_OFFROAD_LOST:
	case AVisitorData::VSTATE_OFFROAD_SICK:
		GetSteer().Command_WanderPathfindingSpecific();
		break;
	default:
		break;
	}
	info->VisitorEnteredPark(*this);
	info->VisitorChangedThought(ConvertStateThoughtToIndex(AVisitorData::VSTATE_NORMAL, AVisitorData::VTHOUGHTS_NONE),
	                            ConvertStateThoughtToIndex(GetCurrentState(), GetCurrentThought()), *this);
	return true;
}

void AVisitorInterface::PostDeserialiseLink()
{
	AVisibleUnit::PostDeserialiseLink();
}

AVisitorAllTypes* AVisitorInterface::GetVisitorAllTypes()
{
	return sm_poAllTypes;
}

AVisitorTypeInfo& AVisitorInterface::GetVisitorTypeInfo()
{
	return sm_poAllTypes->GetTypeInfo(m_uiType);
}

bool AVisitorInterface::IsVisitorMale() const
{
	return sm_poAllTypes->GetTypeInfo(m_uiType).IsMale();
}

const AExperienceModifiers* AVisitorInterface::GetDinoExperienceModifiers() const
{
	return sm_poAllTypes->GetExperienceModifiersForType(m_uiType);
}

TLString AVisitorInterface::GetVisitorName() const
{
	return sm_poAllTypes->GetVisitorName(m_oName, IsVisitorMale(), AVisitorNameInfo::STYLE_FIRST_NAME_AND_LOCATION);
}

TLString AVisitorInterface::Imp_GetScreenName() const
{
	return sm_poAllTypes->GetFirstVisitorName(m_oName, IsVisitorMale());
}

const AVisitorCommentData& AVisitorInterface::GetCommentDataForStateThought() const
{
	if (m_iState != 0)
		return AVisitorData::sm_caVisitorStateData[m_iState].m_oComment;
	return AVisitorData::sm_caVisitorThoughtData[m_iThought].m_oComment;
}

const AVisitorCommentData& AVisitorInterface::GetCommentDataForIndex(int index)
{
	if (index < AVisitorData::VTHOUGHTS_COUNT)
		return AVisitorData::sm_caVisitorThoughtData[index].m_oComment;
	return AVisitorData::sm_caVisitorStateData[index - AVisitorData::VTHOUGHTS_COUNT].m_oComment;
}

float AVisitorInterface::GetGuestbookWeightForIndex(int index)
{
	if (index < AVisitorData::VTHOUGHTS_COUNT)
		return AVisitorData::sm_caVisitorThoughtData[index].m_fGuestbookWeight;
	return AVisitorData::sm_caVisitorStateData[index - AVisitorData::VTHOUGHTS_COUNT].m_fGuestbookWeight;
}

void AVisitorInterface::ConvertIndexToStateThought(int index, AVisitorData::VisitorStates& state,
                                                   AVisitorData::VisitorThoughts& thought)
{
	if (index < AVisitorData::VTHOUGHTS_COUNT)
	{
		state = AVisitorData::VSTATE_NORMAL;
		thought = static_cast<AVisitorData::VisitorThoughts>(index);
		return;
	}
	state = static_cast<AVisitorData::VisitorStates>(index - AVisitorData::VTHOUGHTS_COUNT);
	thought = AVisitorData::VTHOUGHTS_NONE;
}

int AVisitorInterface::ConvertStateThoughtToIndex(AVisitorData::VisitorStates state,
                                                  AVisitorData::VisitorThoughts thought)
{
	return state != AVisitorData::VSTATE_NORMAL ? static_cast<int>(state) + AVisitorData::VTHOUGHTS_COUNT
	                                            : static_cast<int>(thought);
}

bool AVisitorInterface::MatchIsVisitor(AUnit* unit)
{
	return unit->IsVisitor();
}

bool AVisitorInterface::MatchIsLiveVisitor(AUnit* unit)
{
	return unit->IsVisitor() && !unit->IsUnitDead();
}

AVisitorData::VisitorStates AVisitorInterface::GetCurrentState() const
{
	return static_cast<AVisitorData::VisitorStates>(m_iState);
}

AVisitorData::VisitorThoughts AVisitorInterface::GetCurrentThought() const
{
	return static_cast<AVisitorData::VisitorThoughts>(m_iThought);
}

unsigned int AVisitorInterface::GetCurrentIcon() const
{
	return m_uiIcon;
}

unsigned short AVisitorInterface::GetFlags() const
{
	return m_uiVisitorFlags;
}

bool AVisitorInterface::GetVisitorFlag(VisitorFlags flag) const
{
	return (m_uiVisitorFlags & flag) != 0;
}

void AVisitorInterface::SetVisitorFlag(VisitorFlags flag, bool isSet)
{
	m_uiVisitorFlags = static_cast<unsigned short>(isSet ? m_uiVisitorFlags | flag : m_uiVisitorFlags & ~flag);
}

void AVisitorInterface::SetDontRenderIcons(bool isSet)
{
	SetVisitorFlag(VISITOR_NO_ICONS, isSet);
}

bool AVisitorInterface::IsWanderingRandomly() const
{
	return GetVisitorFlag(VISITOR_WANDERS_RANDOMLY);
}

AEQualities* AVisitorInterface::GetDinoExperienceQualities()
{
	return &m_oDinoExperience;
}

void AVisitorInterface::IncrementDinoInterest()
{
	++m_uiDinoInterest;
}

void AVisitorInterface::DecrementDinoInterest()
{
	if (m_uiDinoInterest != 0)
		--m_uiDinoInterest;
}

unsigned int AVisitorInterface::GetCash() const
{
	return m_uiCash;
}

void AVisitorInterface::SetCash(unsigned int cash)
{
	m_uiCash = cash;
}

void AVisitorInterface::SpendCash(int amount)
{
	m_uiCash = static_cast<unsigned int>(amount) <= m_uiCash ? m_uiCash - amount : 0;
}

void AVisitorInterface::ApplyATMEffect()
{
	m_uiCash =
	    static_cast<int>(static_cast<float>(m_uiCash) * AConstants::GetFloatConstant(AConstantTypes::VisATMCashFactor));
}

unsigned int AVisitorInterface::GetVisitorEntryFee() const
{
	return m_uiEntryFee;
}

unsigned int AVisitorInterface::GetExpectedPayment()
{
	return m_uiExpectedPayment;
}

void AVisitorInterface::SetExpectedPayment(unsigned int payment)
{
	m_uiExpectedPayment = payment;
}

bool AVisitorInterface::IsUnitAttached() const
{
	return GetVisitorFlag(VISITOR_ATTACHED);
}

void AVisitorInterface::SetUnitIsAttached(bool isAttached)
{
	SetVisitorFlag(VISITOR_ATTACHED, isAttached);
}

void AVisitorInterface::UnitExitPark()
{
	AUnit::UnitExitPark();
}

void AVisitorInterface::RoadPointInvalidated(ARoadPoint* point)
{
	AUnit::RoadPointInvalidated(point);
	m_oBehaviour.RoadPointInvalidated(point);
}

TClass& AVisitorInterface::GetSteerClass() const
{
	return const_cast<TClass&>(sm_rRoadSteerClass);
}

void AVisitorInterface::GetSceneGraphType(bool& hasShadow, int& kind)
{
	hasShadow = true;
	kind = 0;
}

void AVisitorInterface::OnRenderChange(bool isRendered)
{
	m_pAttachment->OnRenderChange(isRendered);
}

void AVisitorInterface::SetVisitorAnimBreakpoints()
{
}

void AVisitorInterface::DebugPrintStats()
{
}

bool AVisitorInterface::ShowDetailsIfInfoState()
{
	return true;
}

void AVisitorInterface::GetStats(Statistic* statistics, float* values, unsigned int* flags, int) const
{
	using Types = AConstantTypes;
	const float lowSatisfaction = AConstants::GetFloatConstant(Types::VisLowSatThreshold);
	const float highFatigue = AConstants::GetFloatConstant(Types::VisHighFatigueThreshold);
	const float highWaste = AConstants::GetFloatConstant(Types::VisHighWasteThreshold);
	const float highHunger = AConstants::GetFloatConstant(Types::VisHighHungerThreshold);
	const auto set = [&](int index, int statistic, float value, bool isBad)
	{
		statistics[index] = static_cast<Statistic>(statistic);
		values[index] = value;
		if (isBad)
			flags[index] |= 1;
	};
	set(0, 6, m_afDrives[DRIVE_SATISFACTION], m_afDrives[DRIVE_SATISFACTION] < lowSatisfaction);
	set(1, 7, m_afDrives[DRIVE_FATIGUE], m_afDrives[DRIVE_FATIGUE] > highFatigue);
	set(2, 4, m_afDrives[DRIVE_WASTE], m_afDrives[DRIVE_WASTE] > highWaste);
	set(3, 2, m_afDrives[DRIVE_HUNGER], m_afDrives[DRIVE_HUNGER] > highHunger);
}

bool AVisitorInterface::GetIconType(unsigned int& icon, TVector3& position, int&, int&, AUnitIconNode&)
{
	if (m_uiIcon == 0 || GetVisitorFlag(VISITOR_NO_ICONS))
		return false;
	if (!AUnitIcons::GetShowInfoMode() && !GetVisitorFlag(VISITOR_NEW_ICON))
		return false;
	icon = m_uiIcon;
	if (icon == 8 && m_afDrives[DRIVE_SATISFACTION] >= 0.5f)
		icon = 7;
	else if (icon == 5 && m_afDrives[DRIVE_SATISFACTION] <= 0.5f)
		icon = 6;
	GetSteer().GetPosition(position);
	float progress = (AParkManager::GetParkTime()->GetTotalParkTime() - m_fIconTime) /
	                 AConstants::GetFloatConstant(AConstantTypes::VisIconDisplayPeriod);
	if (progress >= 1.0f)
		progress = 1.0f;
	const float min = AConstants::GetFloatConstant(AConstantTypes::HumanIconHeightAboveUnitMin);
	const float max = AConstants::GetFloatConstant(AConstantTypes::HumanIconHeightAboveUnitMax);
	position.y -= (max - min) * progress + min;
	return true;
}

AAccessorTable* AVisitorInterface::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AVisitorInterface::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

TLString AVisitorInterface::GetVisitorComment() const
{
	const AVisitorCommentData& comment = GetCommentDataForStateThought();
	return TSystem::GetLocale()->Get(comment.m_iText + m_uiMessageStyle % comment.m_iNumTexts);
}

void AVisitorInterface::GetVisitorNameAux(PPropertyValue& value)
{
	value = GetVisitorName();
}

void AVisitorInterface::GetVisitorType(PPropertyValue& value)
{
	static const int TEXTS[] = {0x30C1, 0x30C2, 0x30C3, 0x30C0}; // by what they come to see
	value = TSystem::GetLocale()->Get(TEXTS[GetVisitorTypeInfo().GetExperienceType()]);
}

void AVisitorInterface::GetVisitorMoney(PPropertyValue& value)
{
	value = m_uiCash;
}

void AVisitorInterface::GetVisitorCommentAux(PPropertyValue& value)
{
	value = GetVisitorComment();
}

void AVisitorInterface::GetNumDinoSpeciesSeen(PPropertyValue& value)
{
	value = m_oDinoExperience.GetNumDinoSpeciesSeen();
}

void AVisitorInterface::GetVisitorSecurity(PPropertyValue& value)
{
	value = m_afDrives[DRIVE_SECURITY];
}

void AVisitorInterface::GetVisitorDinoExp(PPropertyValue& value)
{
	char number[16];
	TWString text;
	text =
	    TCString(TSystem::StringIntToString(static_cast<int>(100.0f * m_afDrives[DRIVE_DINO_EXPERIENCE]), number, 10));
	text += TWString("%");
	value = TSystem::GetLocale()->GetTemporary(text);
}

void AVisitorInterface::GetVisitorStatusUmbrella(PPropertyValue& value)
{
	value.SetBoolean(GetVisitorFlag(VISITOR_HAS_UMBRELLA));
}

void AVisitorInterface::GetVisitorStatusSouvenir(PPropertyValue& value)
{
	value.SetBoolean(GetSouvenirType() != SOUVENIR_NONE);
}

void AVisitorInterface::GetVisitorStatusRescue(PPropertyValue& value)
{
	value.SetBoolean(GetVisitorFlag(VISITOR_NEEDS_RESCUE));
}
