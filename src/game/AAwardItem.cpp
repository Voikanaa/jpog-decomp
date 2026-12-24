#include "game/AAwardItem.h"

#include "game/AParkManager.h"
#include "game/AResearchEffect.h"
#include "game/AResearchRequirement.h"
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

JPOG_DEFINE_CLASS_WITH_VERSION(AAwardItem, TObject, 0x10000)

AAwardItem::AAwardItem()
    : m_iUID(0), m_eCategory(AAwardManager::CATEGORY_UNDEFINED), m_bIsRetractable(false), m_bIsMultiple(false),
      m_iTimesReceived(0)
{
}

AAwardItem::~AAwardItem() = default;

bool AAwardItem::Load(const TPCString& name, int id, PProperties* properties, AAwardManager* manager)
{
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	const auto getBoolean = [&](const char* key)
	{
		const PPropertyValue* value = properties->GetOptionalProperty(pool.Get(key), PPropertyValue::TYPE_BOOL);
		return value && value->GetBoolean();
	};
	const auto getText = [&](const char* key)
	{
		if (const PPropertyValue* value = properties->GetRequiredProperty(pool.Get(key), PPropertyValue::TYPE_TLSTRING))
			return value->GetTLString();
		return TSystem::GetLocale()->GetTemporary(Toshi::TWString(name.GetCString().GetString(0)));
	};

	m_sName = name;
	m_iUID = id;
	m_bIsRetractable = getBoolean("retractable");
	m_bIsMultiple = getBoolean("multiple");
	m_sScreenName = getText("name");
	m_sDescription = getText("description");

	// The original doesn't expect that one of them can't be made.
	const TPCString requirementName = pool.Get("requirement");
	const TPCString effectName = pool.Get("effect");
	auto position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(requirementName, position))
		if (AAwardRequirement* requirement =
		        manager->CreateRequirement(property->GetName().GetSubName(), property->GetValue(), this))
			m_oRequirements.InsertTail(requirement);
	position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(effectName, position))
		if (AAwardEffect* effect = manager->CreateEffect(property->GetName().GetSubName(), property->GetValue(), this))
			m_oEffects.InsertTail(effect);
	return true;
}

bool AAwardItem::AreRequirementsSatisfied() const
{
	for (auto* requirement = m_oRequirements.Begin(); requirement != m_oRequirements.End();
	     requirement = requirement->Next())
		if (!requirement->IsSatisfied())
			return false;
	return true;
}

void AAwardItem::OnReceive()
{
	for (AAwardEffect* effect = m_oEffects.Begin(); effect != m_oEffects.End(); effect = effect->Next())
		effect->OnReceive(this);
	++m_iTimesReceived;
}

void AAwardItem::OnRetract()
{
	for (AAwardEffect* effect = m_oEffects.Begin(); effect != m_oEffects.End(); effect = effect->Next())
		effect->OnRetract(this);
}

TPCString AAwardItem::GetName() const
{
	return m_sName;
}

int AAwardItem::GetUID() const
{
	return m_iUID;
}

TLString AAwardItem::GetScreenName() const
{
	return m_sScreenName;
}

TLString AAwardItem::GetDescription() const
{
	return m_sDescription;
}

AAwardManager::Category AAwardItem::GetCategory() const
{
	return m_eCategory;
}

AAwardManager::AwardStatus AAwardItem::GetStatus() const
{
	return AParkManager::GetAwardManager()->GetItemStatus(this);
}

bool AAwardItem::IsRetractable() const
{
	return m_bIsRetractable;
}

const Toshi::TNodeList<AAwardRequirement>& AAwardItem::GetRequirements() const
{
	return m_oRequirements;
}

const Toshi::TNodeList<AAwardEffect>& AAwardItem::GetEffects() const
{
	return m_oEffects;
}
