#include "game/AResearchItem.h"

#include "game/AParkManager.h"
#include "game/AResearchEffect.h"
#include "game/AResearchRequirement.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(AResearchItem, TObject, 0x10000)

AResearchItem::AResearchItem()
    : m_iUID(-1), m_iTimeCost(0), m_iPriceCost(0), m_pIcon(nullptr), m_eCategory(AResearchManager::CATEGORY_UNDEFINED),
      m_bIsRetractable(false), m_bSendMailOnAvail(true), m_bSendMailOnReceive(true), m_iVoiceOver(-1),
      m_fProgress(0.0f), m_bIsPaidFor(false)
{
}

AResearchItem::~AResearchItem() = default;

bool AResearchItem::Load(const TPCString& name, int id, PProperties* properties, AResearchManager* manager)
{
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	const auto getInteger = [&](const char* key)
	{
		const PPropertyValue* value = properties->GetRequiredProperty(pool.Get(key), PPropertyValue::TYPE_INT);
		return value ? value->GetInteger() : 0;
	};
	const auto getBoolean = [&](const char* key)
	{
		const PPropertyValue* value = properties->GetOptionalProperty(pool.Get(key), PPropertyValue::TYPE_BOOL);
		return value && value->GetBoolean();
	};
	const auto getText = [&](const PPropertyValue* value)
	{
		if (value)
			return value->GetTLString();
		return TSystem::GetLocale()->GetTemporary(Toshi::TWString(name.GetCString().GetString(0)));
	};

	m_sName = name;
	m_iUID = id;
	m_iTimeCost = getInteger("time");
	m_iPriceCost = getInteger("price");
	m_bIsRetractable = getBoolean("retractable");
	m_bSendMailOnAvail = getBoolean("mailavailable");
	m_bSendMailOnReceive = getBoolean("mailcomplete");
	m_sScreenName = getText(properties->GetRequiredProperty(pool.Get("name"), PPropertyValue::TYPE_TLSTRING));
	m_sDescription = getText(properties->GetOptionalProperty(pool.Get("description"), PPropertyValue::TYPE_TLSTRING));

	const PPropertyValue* voiceOver =
	    properties->GetOptionalProperty(pool.Get("voiceover"), PPropertyValue::TYPE_TPCSTRING);
	m_iVoiceOver = voiceOver ? ASoundManager::FindSampleByEnumName(voiceOver->GetTPCString()) : -1;
	if (const PPropertyValue* category =
	        properties->GetRequiredProperty(pool.Get("category"), PPropertyValue::TYPE_TPCSTRING))
		m_eCategory = manager->FindItemCategory(category->GetTPCString());
	const PPropertyValue* icon = properties->GetRequiredProperty(pool.Get("icon"), PPropertyValue::TYPE_TPCSTRING);
	m_pIcon = icon ? jpog::FindTextureSection(icon->GetTPCString()) : nullptr;

	// The original doesn't expect that one of them can't be made.
	const TPCString requirementName = pool.Get("requirement");
	const TPCString effectName = pool.Get("effect");
	auto position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(requirementName, position))
		if (AResearchRequirement* requirement =
		        manager->CreateRequirement(property->GetName().GetSubName(), property->GetValue(), this))
			m_oRequirements.InsertTail(requirement);
	position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(effectName, position))
		if (AResearchEffect* effect =
		        manager->CreateEffect(property->GetName().GetSubName(), property->GetValue(), this))
			m_oEffects.InsertTail(effect);
	return true;
}

bool AResearchItem::AreRequirementsSatisfied() const
{
	for (auto* requirement = m_oRequirements.Begin(); requirement != m_oRequirements.End();
	     requirement = requirement->Next())
		if (!requirement->IsSatisfied())
			return false;
	return true;
}

void AResearchItem::OnAvailable(bool isNew)
{
	for (AResearchEffect* effect = m_oEffects.Begin(); effect != m_oEffects.End(); effect = effect->Next())
		effect->OnAvailable(this, isNew && m_bSendMailOnAvail);
}

void AResearchItem::OnReceive(bool isNew)
{
	for (AResearchEffect* effect = m_oEffects.Begin(); effect != m_oEffects.End(); effect = effect->Next())
		effect->OnReceive(this, isNew && m_bSendMailOnReceive);
	if (isNew)
		ASoundManager::GetInstance()->PlaySound(m_iVoiceOver);
}

void AResearchItem::OnRetract(bool isNew)
{
	for (AResearchEffect* effect = m_oEffects.Begin(); effect != m_oEffects.End(); effect = effect->Next())
		effect->OnRetract(this, isNew);
}

void AResearchItem::OnApplyToUnit(AUnit* unit)
{
	for (AResearchEffect* effect = m_oEffects.Begin(); effect != m_oEffects.End(); effect = effect->Next())
		effect->OnApplyToUnit(this, unit);
}

bool AResearchItem::operator==(const AResearchItem& other) const
{
	return m_sName == other.m_sName;
}

TPCString AResearchItem::GetName() const
{
	return m_sName;
}

int AResearchItem::GetUID() const
{
	return m_iUID;
}

TLString AResearchItem::GetScreenName() const
{
	return m_sScreenName;
}

TLString AResearchItem::GetDescription() const
{
	return m_sDescription;
}

Toshi::TGUITextureSection* AResearchItem::GetIcon() const
{
	return m_pIcon;
}

AResearchManager::Category AResearchItem::GetCategory() const
{
	return m_eCategory;
}

AResearchManager::ResearchStatus AResearchItem::GetStatus() const
{
	return AParkManager::GetResearchManager()->GetItemStatus(this);
}

int AResearchItem::GetTimeCost() const
{
	return m_iTimeCost;
}

int AResearchItem::GetPriceCost() const
{
	return m_iPriceCost;
}

bool AResearchItem::IsRetractable() const
{
	return m_bIsRetractable;
}

bool AResearchItem::IsSendMailOnAvail() const
{
	return m_bSendMailOnAvail;
}

bool AResearchItem::IsSendMailOnRecieve() const
{
	return m_bSendMailOnReceive;
}

const Toshi::TNodeList<AResearchRequirement>& AResearchItem::GetRequirements() const
{
	return m_oRequirements;
}

const Toshi::TNodeList<AResearchEffect>& AResearchItem::GetEffects() const
{
	return m_oEffects;
}

void AResearchItem::SetProgress(float progress)
{
	m_fProgress = progress;
}

float AResearchItem::GetProgress() const
{
	return m_fProgress;
}

void AResearchItem::SetPaidFor(bool isPaidFor)
{
	m_bIsPaidFor = isPaidFor;
}

bool AResearchItem::IsPaidFor() const
{
	return m_bIsPaidFor;
}
