#include "game/AVisFoodComponent.h"

#include "game/AAnimatableObject.h"
#include "game/ACommonBuildingComponent.h"
#include "game/ASaveData.h"
#include "game/AUnitBuilding.h"
#include "game/AVisFoodData.h"
#include "game/AVisitorTemptation.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AVisFoodComponent, AVisComponent, 0x10000)
JPOG_DEFINE_CREATE_FUNCTIONS(AVisFoodComponent)

bool AVisFoodComponent::sm_bInitialisedBonusNames = false;
const ANamedAnimation AVisFoodComponent::sm_oVisitorServeAnim("noblnd_kiosk2");
Toshi::TLString AVisFoodComponent::sm_aBonusNames[4];
AAccessorTable AVisFoodComponent::sm_oAccessorTable;

void AVisFoodComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(AVisComponent::StaticGetAccessorTable());
	const auto add = [](const char* name, void (AVisFoodComponent::*get)(PPropertyValue&),
	                    void (AVisFoodComponent::*canModify)(bool&, bool&) = nullptr,
	                    void(AVisFoodComponent::* modify)(const PPropertyValue&) = nullptr)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	add("MenuName", &AVisFoodComponent::GetFoodTypeScreenName, &AVisFoodComponent::CanModifyFoodType,
	    &AVisFoodComponent::ModifyFoodType);
	add("SpecialMenuName", &AVisFoodComponent::GetBonusTypeScreenName, &AVisFoodComponent::CanModifyBonusType,
	    &AVisFoodComponent::ModifyBonusType);
	add("MainChoiceIndex", &AVisFoodComponent::GetMainChoiceIndex);
	add("BonusChoiceIndex", &AVisFoodComponent::GetBonusChoiceIndex);
}

void AVisFoodComponent::DeinitialiseStatic()
{
}

AVisFoodComponent::AVisFoodComponent() : m_iFoodType(0), m_iBonusType(AVisitorTypeInfo::EXPERIENCE_NEUTRAL)
{
	if (sm_bInitialisedBonusNames)
		return;
	sm_bInitialisedBonusNames = true;
	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	sm_aBonusNames[AVisitorTypeInfo::EXPERIENCE_NEUTRAL] = locale->Get("UnitData_KioskBonusNeutral");
	sm_aBonusNames[AVisitorTypeInfo::EXPERIENCE_VIOLENT] = locale->Get("UnitData_KioskBonusViolent");
	sm_aBonusNames[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT] = locale->Get("UnitData_KioskBonusNonViolent");
	sm_aBonusNames[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL] = locale->Get("UnitData_KioskBonusEnvironmental");
}

AVisFoodComponent::~AVisFoodComponent() = default;

const TClass* AVisFoodComponent::GetStaticDataClass()
{
	return &AVisFoodData::m_sClass;
}

AAccessorTable* AVisFoodComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AVisFoodComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AVisFoodComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AVisComponent::Initialise(owner, properties);
	m_iFoodType = 0;
	UpdateFoodType();
}

bool AVisFoodComponent::Serialise(ASaveData& data)
{
	AVisComponent::Serialise(data);
	data.PutValue("CurrentFoodType", m_iFoodType);
	data.PutValue("CurrentBonusType", m_iBonusType);
	return true;
}

bool AVisFoodComponent::Deserialise(ASaveData& data)
{
	AVisComponent::Deserialise(data);
	data.GetValue("CurrentFoodType", m_iFoodType);
	// The first versions of the saves don't have it.
	if (!data.IsASCII() || data.IsLabelValid("CurrentBonusType"))
		data.GetValue("CurrentBonusType", m_iBonusType);
	else
		m_iBonusType = AVisitorTypeInfo::EXPERIENCE_NEUTRAL;
	return true;
}

float AVisFoodComponent::GetPathExitDelay(const AUnit& unit, int)
{
	if (GetCommonBuildingComponent()->IsDinosaurInside())
		return 0.0f;
	if (unit.IsVisitor())
	{
		GetOwnerBuilding()->GetCommonBuildingComponent()->StaffAnimPlayNormal(false);
		static_cast<const AVisitorInterface&>(unit).GetAnimatableObject()->PlayAnim(sm_oVisitorServeAnim, false, false);
	}
	return GetFoodData()->GetFoodTypeDelay(m_iFoodType);
}

void AVisFoodComponent::UnitExitedPath(AUnit& unit, int)
{
	if (unit.IsDying() || !unit.IsVisitor())
		return;
	auto& visitor = static_cast<AVisitorInterface&>(unit);
	if (GetCommonBuildingComponent()->IsDinosaurInside())
	{
		visitor.SetToRunMode(AVisibleUnit::SETMODE_DESIRED, 1.0f); // runs away
		return;
	}
	ChargeFee(visitor);
	AddVisitorDirtiness();
	const AVisitorTypeInfo::VisitorExperienceType taste = visitor.GetVisitorTypeInfo().GetExperienceType();
	const bool isFavourite = m_iBonusType != AVisitorTypeInfo::EXPERIENCE_NEUTRAL && m_iBonusType == taste;
	GetCommonBuildingComponent()->AddSatChange(visitor.VisitorAcceptsDriveBuildingAttraction(
	    *this, AVisitorInterface::DRIVE_HUNGER, isFavourite ? 2.0f : 1.0f));
}

void AVisFoodComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	temptation.SetValueIfHigher(AVisitorTemptation::TYPE_FOOD, CalculateTemptationValue());
}

AVisitorInterface::VisitorDrive AVisFoodComponent::GetPrimaryVisitorDrive() const
{
	return AVisitorInterface::DRIVE_HUNGER;
}

float AVisFoodComponent::GetServiceQuality() const
{
	return GetFoodData()->GetFoodTypeQuality(m_iFoodType);
}

const AVisFoodData* AVisFoodComponent::GetFoodData() const
{
	return static_cast<const AVisFoodData*>(GetUnitStaticData());
}

AVisFoodData* AVisFoodComponent::GetFoodData()
{
	return static_cast<AVisFoodData*>(GetUnitStaticData());
}

float AVisFoodComponent::GetCurrentFoodQuality() const
{
	return GetFoodData()->GetFoodTypeQuality(m_iFoodType);
}

int AVisFoodComponent::GetCurrentFoodCost() const
{
	return GetFoodData()->GetFoodTypeCost(m_iFoodType);
}

float AVisFoodComponent::GetCurrentFoodDelay() const
{
	return GetFoodData()->GetFoodTypeDelay(m_iFoodType);
}

const Toshi::TLString& AVisFoodComponent::GetCurrentFoodName() const
{
	return GetFoodData()->GetFoodTypeScreenName(m_iFoodType);
}

int AVisFoodComponent::GetCurrentFoodType() const
{
	return m_iFoodType;
}

void AVisFoodComponent::GetFoodTypeScreenName(PPropertyValue& value)
{
	value = GetFoodData()->GetFoodTypeScreenName(m_iFoodType);
}

void AVisFoodComponent::CanModifyFoodType(bool& canDecrease, bool& canIncrease)
{
	canDecrease = m_iFoodType > 0;
	canIncrease = m_iFoodType < GetFoodData()->GetNumFoodTypes() - 1;
}

void AVisFoodComponent::ModifyFoodType(const PPropertyValue& value)
{
	m_iFoodType += value.GetInteger() < 0 ? -1 : 1;
	UpdateFoodType();
}

void AVisFoodComponent::GetMainChoiceIndex(PPropertyValue& value)
{
	value = m_iFoodType;
}

void AVisFoodComponent::UpdateFoodType()
{
	m_iVisitorCost = GetFoodData()->GetFoodTypeCost(m_iFoodType);
}

void AVisFoodComponent::GetBonusTypeScreenName(PPropertyValue& value)
{
	value = sm_aBonusNames[m_iBonusType];
}

void AVisFoodComponent::CanModifyBonusType(bool& canDecrease, bool& canIncrease)
{
	// The neutral one comes first.
	canDecrease = m_iBonusType != AVisitorTypeInfo::EXPERIENCE_NEUTRAL;
	canIncrease = m_iBonusType != AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL;
}

void AVisFoodComponent::ModifyBonusType(const PPropertyValue& value)
{
	if (value.GetInteger() < 0)
	{
		if (m_iBonusType == AVisitorTypeInfo::EXPERIENCE_VIOLENT)
			m_iBonusType = AVisitorTypeInfo::EXPERIENCE_NEUTRAL;
		else if (m_iBonusType != AVisitorTypeInfo::EXPERIENCE_NEUTRAL)
			--m_iBonusType;
	}
	else if (m_iBonusType == AVisitorTypeInfo::EXPERIENCE_NEUTRAL)
		m_iBonusType = AVisitorTypeInfo::EXPERIENCE_VIOLENT;
	else if (m_iBonusType != AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL)
		++m_iBonusType;
}

void AVisFoodComponent::GetBonusChoiceIndex(PPropertyValue& value)
{
	value = m_iBonusType;
}
