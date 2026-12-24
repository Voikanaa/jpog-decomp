#include "game/AResearchEffect.h"

#include "game/ADiseaseManager.h"
#include "game/AFeatureInfo.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AResearchItem.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisibleUnit.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <memory>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_ABSTRACT_CLASS(AResearchEffect, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(AAwardEffect, TObject)
JPOG_DEFINE_CLASS(AResearchFeatureEffect, AResearchEffect)
JPOG_DEFINE_CLASS(AResearchBuildUnitEffect, AResearchEffect)
JPOG_DEFINE_CLASS(AResearchUpgradeUnitEffect, AResearchEffect)
JPOG_DEFINE_CLASS(AAwardTrophyEffect, AAwardEffect)
JPOG_DEFINE_NO_STATICS(AResearchVaccineFoundEffect)
JPOG_DEFINE_CLASS_COMMON(AResearchVaccineFoundEffect, AResearchEffect)

// Can't be created by name.
TObject* AResearchVaccineFoundEffect::CreateObject()
{
	return nullptr;
}

TObject* AResearchVaccineFoundEffect::CreateObjectInPlace(void*)
{
	return nullptr;
}

JPOG_DEFINE_NO_STATICS(AResearchSerumFoundEffect)
JPOG_DEFINE_CLASS_COMMON(AResearchSerumFoundEffect, AResearchEffect)

// Can't be created by name.
TObject* AResearchSerumFoundEffect::CreateObject()
{
	return nullptr;
}

TObject* AResearchSerumFoundEffect::CreateObjectInPlace(void*)
{
	return nullptr;
}

namespace
{

// The numbers of the messages.
constexpr int EVENT_RESEARCH_AVAILABLE = 0x6E;
constexpr int EVENT_UPGRADE_AVAILABLE = 0x6F;
constexpr int EVENT_CAN_BUILD = 0x70;
constexpr int EVENT_UPGRADED = 0x71;
constexpr int EVENT_VACCINE_FOUND = 0x74;

void AddEvent(int event, const Toshi::TLString& name)
{
	AParkManager::GetParkEventSystem()->AddEvent(event, PPropertyValue(name), false, 0, 0.0f);
}

void AddEvent(int event, const Toshi::TLString& name, const Toshi::TLString& name2)
{
	AParkManager::GetParkEventSystem()->AddEvent(event, PPropertyValue(name), PPropertyValue(name2), false, 0, 0.0f);
}

} // namespace

AResearchEffect::AResearchEffect() = default;
AResearchEffect::~AResearchEffect() = default;

void AResearchEffect::OnApplyToUnit(AResearchItem*, AUnit*)
{
}

AAwardEffect::AAwardEffect() = default;
AAwardEffect::~AAwardEffect() = default;

AResearchFeatureEffect::AResearchFeatureEffect() = default;
AResearchFeatureEffect::~AResearchFeatureEffect() = default;

void AResearchFeatureEffect::OnAvailable(AResearchItem* item, bool isNew)
{
	if (isNew)
		AddEvent(EVENT_RESEARCH_AVAILABLE, item->GetScreenName());
}

void AResearchFeatureEffect::OnReceive(AResearchItem* item, bool)
{
	jpog::GetFeatureInfo().SetFeatureAvailable(item->GetName(), true);
}

void AResearchFeatureEffect::OnRetract(AResearchItem* item, bool)
{
	jpog::GetFeatureInfo().SetFeatureAvailable(item->GetName(), false);
}

AResearchEffect* AResearchFeatureEffect::Create(const PPropertyValue*, AResearchItem*, AResearchManager*)
{
	return new AResearchFeatureEffect;
}

AResearchBuildUnitEffect::AResearchBuildUnitEffect() : m_pUnitType(nullptr)
{
}
AResearchBuildUnitEffect::~AResearchBuildUnitEffect() = default;

void AResearchBuildUnitEffect::OnAvailable(AResearchItem* item, bool isNew)
{
	if (isNew)
		AddEvent(EVENT_RESEARCH_AVAILABLE, item->GetScreenName());
}

void AResearchBuildUnitEffect::OnReceive(AResearchItem*, bool isNew)
{
	if (isNew)
		AddEvent(EVENT_CAN_BUILD, m_pUnitType->GetScreenName());
	jpog::GetFeatureInfo().SetFeatureAvailable(m_pUnitType->GetTypeName(), true);
}

void AResearchBuildUnitEffect::OnRetract(AResearchItem*, bool)
{
	jpog::GetFeatureInfo().SetFeatureAvailable(m_pUnitType->GetTypeName(), false);
}

AResearchEffect* AResearchBuildUnitEffect::Create(const PPropertyValue* value, AResearchItem*, AResearchManager*)
{
	// The original also makes one without a type, and stops at the first use of it.
	if (!value->IsType(PPropertyValue::TYPE_TPCSTRING))
		return nullptr;
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitType(value->GetTPCString());
	if (!type)
		return nullptr;
	auto* effect = new AResearchBuildUnitEffect;
	effect->m_pUnitType = type;
	return effect;
}

AResearchUpgradeUnitEffect::AResearchUpgradeUnitEffect() : m_pUnitType(nullptr), m_pIcon(nullptr), m_bSendMail(true)
{
}
AResearchUpgradeUnitEffect::~AResearchUpgradeUnitEffect() = default;

void AResearchUpgradeUnitEffect::OnAvailable(AResearchItem* item, bool isNew)
{
	if (isNew && m_bSendMail)
		AddEvent(EVENT_UPGRADE_AVAILABLE, item->GetScreenName(), m_pUnitType->GetScreenName());
}

void AResearchUpgradeUnitEffect::OnReceive(AResearchItem* item, bool isNew)
{
	if (isNew && m_bSendMail)
		AddEvent(EVENT_UPGRADED, item->GetScreenName(), m_pUnitType->GetScreenName());
	SendUnitMessages(item, true);
}

void AResearchUpgradeUnitEffect::OnRetract(AResearchItem* item, bool)
{
	SendUnitMessages(item, false);
}

void AResearchUpgradeUnitEffect::OnApplyToUnit(AResearchItem* item, AUnit* unit)
{
	if (unit->GetTypeInfo() == m_pUnitType)
		static_cast<AVisibleUnit*>(unit)->SetResearchUpgradeEffect(item, true);
}

AUnitFactoryUnitType* AResearchUpgradeUnitEffect::GetUnitType() const
{
	return m_pUnitType;
}

TPCString AResearchUpgradeUnitEffect::GetAccessorName() const
{
	return m_sAccessorName;
}

Toshi::TGUITextureSection* AResearchUpgradeUnitEffect::GetIcon() const
{
	return m_pIcon;
}

AResearchEffect* AResearchUpgradeUnitEffect::Create(const PPropertyValue* value, AResearchItem* item, AResearchManager*)
{
	if (!value->IsType(PPropertyValue::TYPE_PROPS))
		return nullptr;
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	const PProperties& properties = *value->GetProperties();
	const PPropertyValue* unit = properties.GetRequiredProperty(pool.Get("unit"), PPropertyValue::TYPE_TPCSTRING);
	AUnitFactoryUnitType* type = unit ? AUnitManager::GetUnitManager()->GetUnitType(unit->GetTPCString()) : nullptr;
	if (!type)
		return nullptr;
	const PPropertyValue* icon = properties.GetRequiredProperty(pool.Get("icon"), PPropertyValue::TYPE_TPCSTRING);
	Toshi::TGUITextureSection* section = icon ? jpog::FindTextureSection(icon->GetTPCString()) : nullptr;
	if (!section)
		return nullptr;

	auto* effect = new AResearchUpgradeUnitEffect;
	effect->m_pUnitType = type;
	effect->m_pIcon = section;
	const PPropertyValue* accessor =
	    properties.GetOptionalProperty(pool.Get("accessor"), PPropertyValue::TYPE_TPCSTRING);
	effect->m_sAccessorName = accessor ? accessor->GetTPCString() : item->GetName();
	const PPropertyValue* sendMail = properties.GetOptionalProperty(pool.Get("sendmail"), PPropertyValue::TYPE_BOOL);
	effect->m_bSendMail = !sendMail || sendMail->GetBoolean();
	return effect;
}

void AResearchUpgradeUnitEffect::SendUnitMessages(AResearchItem* item, bool isSet)
{
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!unit->IsDying() && unit->GetTypeInfo() == m_pUnitType)
			static_cast<AVisibleUnit*>(unit)->SetResearchUpgradeEffect(item, isSet);
}

AResearchVaccineFoundEffect::AResearchVaccineFoundEffect(unsigned int disease) : m_uiDisease(disease)
{
}
AResearchVaccineFoundEffect::~AResearchVaccineFoundEffect() = default;

void AResearchVaccineFoundEffect::OnAvailable(AResearchItem*, bool)
{
}

void AResearchVaccineFoundEffect::OnReceive(AResearchItem*, bool isNew)
{
	static const int DISEASE_TEXTS[DISEASE_COUNT] = {0, 0x3401, 0x3403, 0x3405, 0x3406, 0x3407, 0x3409};

	if (isNew)
		AddEvent(EVENT_VACCINE_FOUND, TSystem::GetLocale()->Get(DISEASE_TEXTS[m_uiDisease]));
	AUnitManager::GetUnitManager()->GetDiseaseManager()->FoundVaccine(static_cast<DISEASE_TYPES>(m_uiDisease));
}

void AResearchVaccineFoundEffect::OnRetract(AResearchItem*, bool)
{
}

AResearchEffect* AResearchVaccineFoundEffect::Create(const PPropertyValue* value, AResearchItem*, AResearchManager*)
{
	return new AResearchVaccineFoundEffect(jpog::ReadDisease(*value));
}

AResearchSerumFoundEffect::AResearchSerumFoundEffect(unsigned int serum) : m_uiSerum(serum)
{
}
AResearchSerumFoundEffect::~AResearchSerumFoundEffect() = default;

void AResearchSerumFoundEffect::OnAvailable(AResearchItem*, bool)
{
}

void AResearchSerumFoundEffect::OnReceive(AResearchItem*, bool)
{
}

void AResearchSerumFoundEffect::OnRetract(AResearchItem*, bool)
{
}

AResearchEffect* AResearchSerumFoundEffect::Create(const PPropertyValue*, AResearchItem*, AResearchManager*)
{
	return new AResearchSerumFoundEffect(0);
}

AAwardTrophyEffect::AAwardTrophyEffect() : m_pIcon(nullptr)
{
}
AAwardTrophyEffect::~AAwardTrophyEffect() = default;

void AAwardTrophyEffect::OnReceive(AAwardItem*)
{
}

void AAwardTrophyEffect::OnRetract(AAwardItem*)
{
}

AAwardEffect* AAwardTrophyEffect::Create(const PPropertyValue* value, AAwardItem*, AAwardManager*)
{
	auto effect = std::make_unique<AAwardTrophyEffect>();
	if (!value->IsType(PPropertyValue::TYPE_PROPS))
		return effect.release();
	const PPropertyValue* icon = value->GetProperties()->GetRequiredProperty(TSystem::GetCStringPool()->Get("icon"),
	                                                                         PPropertyValue::TYPE_TPCSTRING);
	effect->m_pIcon = icon ? jpog::FindTextureSection(icon->GetTPCString()) : nullptr;
	return effect->m_pIcon ? effect.release() : nullptr;
}
