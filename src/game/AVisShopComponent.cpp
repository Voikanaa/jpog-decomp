#include "game/AVisShopComponent.h"

#include "game/AAnimatableObject.h"
#include "game/ACommonBuildingComponent.h"
#include "game/ASaveData.h"
#include "game/AUnitBuilding.h"
#include "game/AUpgradeAccessor.h"
#include "game/AVisFoodData.h"
#include "game/AVisitorTemptation.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

namespace
{

enum Souvenir // our names; they come in the order 0, 2, 1
{
	SOUVENIR_FIRST,
	SOUVENIR_LAST,
	SOUVENIR_MIDDLE
};

constexpr float UMBRELLA_TIME = 1.0f;
constexpr float SOUVENIR_TIME = 5.0f;

} // namespace

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AVisShopComponent, AVisComponent, 0x10000)
JPOG_DEFINE_CREATE_FUNCTIONS(AVisShopComponent)

bool AVisShopComponent::sm_bInitialisedBonusNames = false;
const ANamedAnimation AVisShopComponent::sm_oVisitorServeAnim("noblnd_kiosk2");
Toshi::TLString AVisShopComponent::sm_aBonusNames[4];
AAccessorTable AVisShopComponent::sm_oAccessorTable;

void AVisShopComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(AVisComponent::StaticGetAccessorTable());
	const auto add = [](const char* name, void (AVisShopComponent::*get)(PPropertyValue&),
	                    void (AVisShopComponent::*canModify)(bool&, bool&) = nullptr,
	                    void(AVisShopComponent::* modify)(const PPropertyValue&) = nullptr)
	{
		sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr,
		                              static_cast<AAccessor::CanModifyMethod>(canModify),
		                              static_cast<AAccessor::SetMethod>(modify));
	};
	add("MenuName", &AVisShopComponent::GetSouvenirTypeScreenName, &AVisShopComponent::CanModifySouvenirType,
	    &AVisShopComponent::ModifySouvenirType);
	add("SpecialMenuName", &AVisShopComponent::GetBonusTypeScreenName, &AVisShopComponent::CanModifyBonusType,
	    &AVisShopComponent::ModifyBonusType);
	add("MainChoiceIndex", &AVisShopComponent::GetMainChoiceIndex);
	add("BonusChoiceIndex", &AVisShopComponent::GetBonusChoiceIndex);
	sm_oAccessorTable.AddAccessor(new AUpgradeAccessor(
	    "ParkEntranceUmbrellas", static_cast<AAccessor::SetMethod>(&AVisShopComponent::SetUpgradeUmbrellas)));
}

void AVisShopComponent::DeinitialiseStatic()
{
}

AVisShopComponent::AVisShopComponent()
    : m_iSouvenirType(SOUVENIR_FIRST), m_iBonusType(AVisitorTypeInfo::EXPERIENCE_NEUTRAL), m_bHasUmbrellas(false)
{
	if (sm_bInitialisedBonusNames)
		return;
	sm_bInitialisedBonusNames = true;
	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	sm_aBonusNames[AVisitorTypeInfo::EXPERIENCE_NEUTRAL] = locale->Get("UnitData_ShopBonusNeutral");
	sm_aBonusNames[AVisitorTypeInfo::EXPERIENCE_VIOLENT] = locale->Get("UnitData_ShopBonusViolent");
	sm_aBonusNames[AVisitorTypeInfo::EXPERIENCE_NONVIOLENT] = locale->Get("UnitData_ShopBonusNonViolent");
	sm_aBonusNames[AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL] = locale->Get("UnitData_ShopBonusEnvironmental");
}

AVisShopComponent::~AVisShopComponent() = default;

const TClass* AVisShopComponent::GetStaticDataClass()
{
	return &AVisFoodData::m_sClass;
}

AAccessorTable* AVisShopComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AVisShopComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AVisShopComponent::Initialise(AUnit& owner, const PProperties* properties)
{
	AVisComponent::Initialise(owner, properties);
	m_iVisitorCost = GetFoodData()->GetFoodTypeCost(m_iSouvenirType);
}

bool AVisShopComponent::Serialise(ASaveData& data)
{
	AVisComponent::Serialise(data);
	data.PutValue("CurrentSouvenirType", m_iSouvenirType);
	data.PutValue("CurrentBonusType", m_iBonusType);
	return true;
}

bool AVisShopComponent::Deserialise(ASaveData& data)
{
	AVisComponent::Deserialise(data);
	// The first versions of the saves don't have them.
	const auto get = [&data](const char* name, int& value, int missing)
	{
		if (!data.IsASCII() || data.IsLabelValid(name))
			data.GetValue(name, value);
		else
			value = missing;
	};
	get("CurrentSouvenirType", m_iSouvenirType, SOUVENIR_FIRST);
	get("CurrentBonusType", m_iBonusType, AVisitorTypeInfo::EXPERIENCE_NEUTRAL);
	return true;
}

float AVisShopComponent::GetPathExitDelay(const AUnit& unit, int)
{
	if (GetCommonBuildingComponent()->IsDinosaurInside() || !unit.IsVisitor())
		return 0.0f;
	auto& visitor = const_cast<AVisitorInterface&>(static_cast<const AVisitorInterface&>(unit));
	if (m_bHasUmbrellas &&
	    (visitor.IsRainingAndNeedUmbrella() || visitor.GetSouvenirType() != AVisitorInterface::SOUVENIR_NONE))
		return UMBRELLA_TIME;
	GetOwnerBuilding()->GetCommonBuildingComponent()->StaffAnimPlayNormal(false);
	visitor.GetAnimatableObject()->PlayAnim(sm_oVisitorServeAnim, false, false);
	return SOUVENIR_TIME;
}

void AVisShopComponent::UnitExitedPath(AUnit& unit, int)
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
	float effect = 0.1f;
	const AVisitorTypeInfo::VisitorExperienceType taste = visitor.GetVisitorTypeInfo().GetExperienceType();
	if (m_iBonusType != AVisitorTypeInfo::EXPERIENCE_NEUTRAL && m_iBonusType == taste)
		effect += effect;
	visitor.VisitorAcceptsBuildingAttraction(*this, effect);
	if (m_bHasUmbrellas &&
	    (visitor.IsRainingAndNeedUmbrella() || visitor.GetSouvenirType() != AVisitorInterface::SOUVENIR_NONE))
		visitor.SetHasUmbrella(true);
	else
		visitor.BuySouvenirType(static_cast<AVisitorInterface::SouvenirType>(m_iSouvenirType + 1), true);
}

void AVisShopComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	temptation.SetValueIfHigher(AVisitorTemptation::TYPE_SHOP, CalculateTemptationValue());
}

AVisitorInterface::VisitorDrive AVisShopComponent::GetPrimaryVisitorDrive() const
{
	return static_cast<AVisitorInterface::VisitorDrive>(AVisitorInterface::ATTRACTION_SOUVENIRS);
}

float AVisShopComponent::GetServiceQuality() const
{
	return static_cast<const AVisFoodData*>(GetUnitStaticData())->GetFoodTypeQuality(m_iSouvenirType);
}

int AVisShopComponent::GetNumAttractionTypes() const
{
	return 1;
}

AVisitorInterface::VisitorAttractionTypes AVisShopComponent::GetVisitorAttractionType(int)
{
	return AVisitorInterface::ATTRACTION_SOUVENIRS;
}

AVisFoodData* AVisShopComponent::GetFoodData()
{
	return static_cast<AVisFoodData*>(GetUnitStaticData());
}

void AVisShopComponent::GetSouvenirTypeScreenName(PPropertyValue& value)
{
	value = GetFoodData()->GetFoodTypeScreenName(m_iSouvenirType);
}

void AVisShopComponent::CanModifySouvenirType(bool& canDecrease, bool& canIncrease)
{
	canDecrease = m_iSouvenirType > SOUVENIR_FIRST;
	canIncrease = m_iSouvenirType != SOUVENIR_LAST;
}

void AVisShopComponent::ModifySouvenirType(const PPropertyValue& value)
{
	if (value.GetInteger() > 0)
	{
		if (m_iSouvenirType == SOUVENIR_FIRST)
			m_iSouvenirType = SOUVENIR_MIDDLE;
		else if (m_iSouvenirType == SOUVENIR_MIDDLE)
			m_iSouvenirType = SOUVENIR_LAST;
	}
	else if (m_iSouvenirType == SOUVENIR_LAST)
		m_iSouvenirType = SOUVENIR_MIDDLE;
	else if (m_iSouvenirType == SOUVENIR_MIDDLE)
		m_iSouvenirType = SOUVENIR_FIRST;
	m_iVisitorCost = GetFoodData()->GetFoodTypeCost(m_iSouvenirType);
}

void AVisShopComponent::GetMainChoiceIndex(PPropertyValue& value)
{
	value = m_iSouvenirType;
}

void AVisShopComponent::SetUpgradeUmbrellas(const PPropertyValue& value)
{
	m_bHasUmbrellas = value.GetBoolean();
}

void AVisShopComponent::GetBonusTypeScreenName(PPropertyValue& value)
{
	value = sm_aBonusNames[m_iBonusType];
}

void AVisShopComponent::CanModifyBonusType(bool& canDecrease, bool& canIncrease)
{
	// The neutral one comes first.
	canDecrease = m_iBonusType != AVisitorTypeInfo::EXPERIENCE_NEUTRAL;
	canIncrease = m_iBonusType != AVisitorTypeInfo::EXPERIENCE_ENVIRONMENTAL;
}

void AVisShopComponent::ModifyBonusType(const PPropertyValue& value)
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

void AVisShopComponent::GetBonusChoiceIndex(PPropertyValue& value)
{
	value = m_iBonusType;
}
