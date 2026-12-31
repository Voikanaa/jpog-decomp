#include "game/AVisViewingComponent.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUpgradeAccessor.h"
#include "game/AVisData.h"
#include "game/AVisitorTemptation.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;

namespace
{

enum PathCode // our names
{
	PATH_START_VIEWING,
	PATH_END_VIEWING,
	PATH_WAIT_VIEWING,
	PATH_START_WAIT_VIEWING
};

enum Status // our names
{
	STATUS_OPEN = 1,
	STATUS_CLOSED,
	STATUS_DAMAGED
};

constexpr const char* PATH_NAMES[] = {"StartViewing", "EndViewing", "WaitViewing", "StartWaitViewing"};
constexpr float DURATION_STEP = 0.1f;

} // namespace

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AVisViewingComponent, AVisComponent, 0x10000)
JPOG_DEFINE_CREATE_FUNCTIONS(AVisViewingComponent)

AAccessorTable AVisViewingComponent::sm_oAccessorTable;
const int AVisViewingComponent::MAX_UNITS = 32;
const float AVisViewingComponent::DEFAULT_VIEWING_RADIUS = 100.0f;
const int AVisViewingComponent::sm_aStatusLabels[] = {0x103C, 0x103C, 0x1040, 0x1041};

void AVisViewingComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(AVisComponent::StaticGetAccessorTable());
	const auto add = [](const char* name, void (AVisViewingComponent::*get)(PPropertyValue&),
	                    void (AVisViewingComponent::*set)(const PPropertyValue&) = nullptr,
	                    void(AVisViewingComponent::* canModify)(bool&, bool&) = nullptr,
	                    void(AVisViewingComponent::* modify)(const PPropertyValue&) = nullptr)
	{
		sm_oAccessorTable.AddAccessor(
		    name, static_cast<AAccessor::GetMethod>(get), static_cast<AAccessor::SetMethod>(set),
		    static_cast<AAccessor::CanModifyMethod>(canModify), static_cast<AAccessor::SetMethod>(modify));
	};
	add("Duration", &AVisViewingComponent::GetDuration, &AVisViewingComponent::SetDuration,
	    &AVisViewingComponent::CanModifyDuration, &AVisViewingComponent::ModifyDuration);
	add("ViolentExperience", &AVisViewingComponent::GetViolentExperience);
	add("NonviolentExperience", &AVisViewingComponent::GetNonviolentExperience);
	add("EnvironmentExperience", &AVisViewingComponent::GetEnvironmentExperience);
	add("ExperienceScore", &AVisViewingComponent::GetExperienceScore);
	add("LastDinoEvent", &AVisViewingComponent::GetLastDinoEvent);
	sm_oAccessorTable.AddAccessor(new AUpgradeAccessor(
	    "ViewPlatBinoculars", static_cast<AAccessor::SetMethod>(&AVisViewingComponent::SetUpgradeBinoculars)));
	add("Status", &AVisViewingComponent::GetGUIBuildingStatus, nullptr, &AVisViewingComponent::CanModifyBuildingStatus,
	    &AVisViewingComponent::ModifyBuildingStatus);
}

void AVisViewingComponent::DeinitialiseStatic()
{
}

AVisViewingComponent::AVisViewingComponent()
    : m_fViewingRadius(DEFAULT_VIEWING_RADIUS),
      m_apUsers(std::make_unique<Toshi::TManagedPtr<AUnitProxy>[]>(static_cast<std::size_t>(MAX_UNITS)))
{
}

AVisViewingComponent::~AVisViewingComponent() = default;

AAccessorTable* AVisViewingComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AVisViewingComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AVisViewingComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AVisComponent::Initialise(owner, properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fViewingRadius, "PerceptionRange", properties);
	m_oAnalyser.Create(owner, DEFAULT_VIEWING_RADIUS, 0.0f);
	m_oAnalyser.SetPerceptionRadius(m_fViewingRadius);
	m_oAnalyser.SetOnlyDetectActiveDinos(true);

	int isDirected = 0;
	if (!AUnitFactoryUnitType::GetUnitAttribute(isDirected, "DirectedPerception", properties) || isDirected == 0)
		return;
	int angle = 0; // in degrees, from where the building faces
	AUnitFactoryUnitType::GetUnitAttribute(angle, "PerceptionRotateY", properties);
	Toshi::TVector3 direction = owner.GetSteer().GetFacingDir();
	direction.RotateY(TMath::PI / 180.0f * static_cast<float>(angle));
	m_oAnalyser.SetPerceptionDirection(direction);
}

bool AVisViewingComponent::Serialise(ASaveData& data)
{
	AVisComponent::Serialise(data);
	data.PutValue("VisitorDuration", m_fVisitorDuration);
	data.StartSubSection(m_oAnalyser.GetClass().GetName());
	m_oAnalyser.Serialise(data);
	data.EndSubSection(m_oAnalyser.GetClass().GetName());
	data.PutValue("UnitsInAnalyser", m_iUserCount);
	AUnitManager::GetUnitManager()->SerialiseUnitProxyArray(data, m_apUsers.get(), m_iUserCount);
	return true;
}

bool AVisViewingComponent::Deserialise(ASaveData& data)
{
	AVisComponent::Deserialise(data);
	data.GetValue("VisitorDuration", m_fVisitorDuration);
	data.StartSubSection(m_oAnalyser.GetClass().GetName());
	m_oAnalyser.Deserialise(data);
	data.EndSubSection(m_oAnalyser.GetClass().GetName());
	data.GetValue("UnitsInAnalyser", m_iUserCount);
	m_iUserCount = std::clamp(m_iUserCount, 0, MAX_UNITS); // the original trusts the save
	AUnitManager::GetUnitManager()->DeserialiseUnitProxyArray(data, m_apUsers.get(), m_iUserCount);
	return true;
}

int AVisViewingComponent::GetPathCodeForName(const Toshi::TPCString& name)
{
	for (int i = 0; i < static_cast<int>(std::size(PATH_NAMES)); ++i)
		if (name.GetCString().CompareNoCase(PATH_NAMES[i], -1) == 0)
			return i;
	return -1;
}

float AVisViewingComponent::GetPathExitDelay(const AUnit&, int path)
{
	if (path != PATH_WAIT_VIEWING && path != PATH_START_WAIT_VIEWING)
		return 0.0f;
	const AVisData& data = *GetVisData();
	return m_fVisitorDuration * data.GetRangeDuration() + data.GetBaseDuration();
}

void AVisViewingComponent::UnitExitedPath(AUnit& unit, int path)
{
	if (unit.IsDying() || !unit.IsVisitor())
		return;
	auto& visitor = static_cast<AVisitorInterface&>(unit);
	switch (path)
	{
	case PATH_START_VIEWING:
	case PATH_START_WAIT_VIEWING:
		ChargeFee(visitor);
		AddUserToList(unit);
		break;
	case PATH_END_VIEWING:
		AddVisitorDirtiness();
		RemoveUserFromList(unit);
		visitor.VisitorAcceptsBuildingAttraction(*this,
		                                         AConstants::GetFloatConstant(AConstantTypes::VisGoodBuildingIncSat));
		visitor.VisitorVisitedDinoAttractionBuilding(*this);
		break;
	default:
		break;
	}
}

AUnitComponent::AUserAestheticState AVisViewingComponent::GetUserAestheticState(AUnit&, int)
{
	constexpr float IMPRESSIVE = 0.25f;

	if (!m_oAnalyser.DetectedAnyDinosaurs())
		return AESTHETIC_DISAPPOINTED;
	const float score = GetDinoQuality(AQualities::QUALITY_ENVIRONMENTAL) +
	                    (GetDinoQuality(AQualities::QUALITY_VIOLENT) + GetDinoQuality(AQualities::QUALITY_NON_VIOLENT));
	return score < IMPRESSIVE ? AESTHETIC_NORMAL : AESTHETIC_IMPRESSED;
}

void AVisViewingComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	const float value = CalculateTemptationValue();
	const auto attract = [this, &temptation, value](AVisitorTemptation::TYPES type, AQualities::QualityTypes quality)
	{ temptation.SetValueIfHigher(type, (GetDinoQuality(quality) + value) * 0.5f); };
	attract(AVisitorTemptation::TYPE_DINO_VIOLENT, AQualities::QUALITY_VIOLENT);
	attract(AVisitorTemptation::TYPE_DINO_NON_VIOLENT, AQualities::QUALITY_NON_VIOLENT);
	attract(AVisitorTemptation::TYPE_DINO_ENVIRONMENTAL, AQualities::QUALITY_ENVIRONMENTAL);
}

AVisitorInterface::VisitorDrive AVisViewingComponent::GetPrimaryVisitorDrive() const
{
	return AVisitorInterface::DRIVE_DINO_EXPERIENCE;
}

float AVisViewingComponent::GetServiceQuality() const
{
	constexpr float DINO_WEIGHT = 0.2f;

	float total = 0.0f;
	for (int i = 0; i < AQualities::QUALITY_COUNT; ++i)
		total = total + GetDinoQuality(static_cast<AQualities::QualityTypes>(i));
	const float dinoQuality = total / static_cast<float>(AQualities::QUALITY_COUNT) * DINO_WEIGHT;
	const float quality = (1.0f + -DINO_WEIGHT) * m_fVisitorDuration + dinoQuality;
	const AVisData& data = *GetVisData();
	return data.GetRangeQuality() * quality + data.GetBaseQuality();
}

const AHQualities* AVisViewingComponent::GetDinoHabitatQualities() const
{
	return &m_oAnalyser.GetCurrentQualities();
}

AEnclosureAnalyser* AVisViewingComponent::GetEnclosureAnalyser()
{
	return &m_oAnalyser;
}

float AVisViewingComponent::GetDinoQuality(AQualities::QualityTypes type) const
{
	return m_oAnalyser.GetCurrentQualities().GetValueCapped(type);
}

void AVisViewingComponent::Imp_UpdateControl(float time)
{
	AVisComponent::Imp_UpdateControl(time);
	m_oAnalyser.OnUpdate(time);
	for (int i = 0; i < m_iUserCount; ++i)
		if (AUnit* user = m_apUsers[i] ? m_apUsers[i]->GetUnit() : nullptr)
			m_oAnalyser.UpdateVisitorExperience(static_cast<AVisitorInterface&>(*user), time);
}

int AVisViewingComponent::FindUserInList(const AUnit& unit) const
{
	for (int i = 0; i < m_iUserCount; ++i)
		if (m_apUsers[i] && m_apUsers[i]->GetUnit() == &unit)
			return i;
	return -1;
}

void AVisViewingComponent::AddUserToList(AUnit& unit)
{
	// The original writes past the end.
	if (m_iUserCount < MAX_UNITS)
		m_apUsers[m_iUserCount++] = jpog::GetUnitProxy(unit);
}

void AVisViewingComponent::RemoveUserFromList(AUnit& unit)
{
	RemoveUserFromList(FindUserInList(unit));
}

void AVisViewingComponent::RemoveUserFromList(int index)
{
	// The original writes before the list.
	if (index < 0)
		return;
	--m_iUserCount;
	m_apUsers[index] = m_apUsers[m_iUserCount];
	m_apUsers[m_iUserCount] = nullptr;
}

void AVisViewingComponent::GetGUIBuildingStatus(PPropertyValue& value)
{
	AUnitBuilding& building = *GetOwnerBuilding();
	Status status = STATUS_OPEN;
	if (building.IsOverrideFlagSet(AUnitBuilding::OVERRIDE_DAMAGED))
		status = STATUS_DAMAGED;
	else if (building.IsOverrideFlagSet(AUnitBuilding::OVERRIDE_PLAYER))
		status = STATUS_CLOSED;
	value = Toshi::TSystem::GetLocale()->Get(sm_aStatusLabels[status]);
}

void AVisViewingComponent::CanModifyBuildingStatus(bool& canDecrease, bool& canIncrease)
{
	const int flags = GetOwnerBuilding()->GetOverrideFlags();
	canDecrease = canIncrease = (flags & AUnitBuilding::OVERRIDE_CLOSED & ~AUnitBuilding::OVERRIDE_PLAYER) == 0;
}

void AVisViewingComponent::ModifyBuildingStatus(const PPropertyValue&)
{
	AUnitBuilding& building = *GetOwnerBuilding();
	if (building.IsOverrideFlagSet(AUnitBuilding::OVERRIDE_PLAYER))
	{
		building.ClearOverrideFlag(AUnitBuilding::OVERRIDE_PLAYER);
		building.SetBuildingClosed(false);
	}
	else
		building.SetOverrideFlag(AUnitBuilding::OVERRIDE_PLAYER);
}

void AVisViewingComponent::SetUpgradeBinoculars(const PPropertyValue& value)
{
	m_oAnalyser.SetPerceptionRadius(
	    value.GetBoolean() ? m_fViewingRadius * AConstants::GetFloatConstant(AConstantTypes::BinocularRangeUpgrade)
	                       : m_fViewingRadius);
}

void AVisViewingComponent::GetLastDinoEvent(PPropertyValue& value)
{
	value = m_oAnalyser.GetLastDinosaurEvent();
}

void AVisViewingComponent::GetExperienceScore(PPropertyValue& value)
{
	value = TMath::RoundToInt(m_oAnalyser.GetExperienceScore() * 100.0f);
}

void AVisViewingComponent::GetEnvironmentExperience(PPropertyValue& value)
{
	value = GetDinoQuality(AQualities::QUALITY_ENVIRONMENTAL);
}

void AVisViewingComponent::GetViolentExperience(PPropertyValue& value)
{
	value = GetDinoQuality(AQualities::QUALITY_VIOLENT);
}

void AVisViewingComponent::GetNonviolentExperience(PPropertyValue& value)
{
	value = GetDinoQuality(AQualities::QUALITY_NON_VIOLENT);
}

void AVisViewingComponent::GetDuration(PPropertyValue& value)
{
	value = m_fVisitorDuration;
}

void AVisViewingComponent::SetDuration(const PPropertyValue& value)
{
	m_fVisitorDuration = value.GetFloat();
}

void AVisViewingComponent::CanModifyDuration(bool& canDecrease, bool& canIncrease)
{
	canDecrease = m_fVisitorDuration > 0.0f;
	canIncrease = m_fVisitorDuration < 1.0f;
}

void AVisViewingComponent::ModifyDuration(const PPropertyValue& value)
{
	m_fVisitorDuration = (value.GetInteger() < 0 ? -DURATION_STEP : DURATION_STEP) + m_fVisitorDuration;
}
