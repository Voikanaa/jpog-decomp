#include "game/AResearchRequirement.h"

#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"

#include <memory>

using Toshi::TArray;
using Toshi::TSystem;

namespace
{

// Calls `add` with a name, or with each of an array of names, until it returns false.
template <class Function> bool ForEachName(const PPropertyValue& value, Function add)
{
	if (value.IsType(PPropertyValue::TYPE_TPCSTRING))
		return add(value.GetTPCString());
	if (!value.IsType(PPropertyValue::TYPE_ARRAY))
		return false;
	const TArray<PPropertyValue>& names = value.GetArray()->GetValues();
	for (int i = 0; i < names.GetNumElements(); ++i)
		if (!names[i].IsType(PPropertyValue::TYPE_TPCSTRING) || !add(names[i].GetTPCString()))
			return false;
	return true;
}

bool ReadUnitTypes(const PPropertyValue& value, TArray<AUnitFactoryUnitType*>& types)
{
	return ForEachName(value,
	                   [&types](const Toshi::TPCString& name)
	                   {
		                   AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitType(name);
		                   if (type)
			                   types.Push(type);
		                   return type != nullptr;
	                   });
}

bool IsAnyInPark(const TArray<AUnitFactoryUnitType*>& types)
{
	for (int i = 0; i < types.GetNumElements(); ++i)
		if (types[i]->GetNumUnits() != 0)
			return true;
	return false;
}

} // namespace

AResearchRequirement::AResearchRequirement() = default;
AResearchRequirement::~AResearchRequirement() = default;

AResearchItemRequirement::AResearchItemRequirement() : m_oItems(0, 0)
{
}
AResearchItemRequirement::~AResearchItemRequirement() = default;

bool AResearchItemRequirement::IsSatisfied()
{
	for (int i = 0; i < m_oItems.GetNumElements(); ++i)
		if (m_oItems[i]->GetStatus() == AResearchManager::RESEARCH_DONE)
			return true;
	return false;
}

AResearchRequirement* AResearchItemRequirement::Create(const PPropertyValue* value, AResearchItem*,
                                                       AResearchManager* manager)
{
	auto requirement = std::make_unique<AResearchItemRequirement>();
	const bool isValid = ForEachName(*value,
	                                 [&](const Toshi::TPCString& name)
	                                 {
		                                 AResearchItem* item = manager->FindItemByName(name);
		                                 if (item)
			                                 requirement->m_oItems.Push(item);
		                                 return item != nullptr;
	                                 });
	return isValid ? requirement.release() : nullptr;
}

AResearchUnitInParkRequirement::AResearchUnitInParkRequirement() : m_oUnitTypes(0, 0)
{
}
AResearchUnitInParkRequirement::~AResearchUnitInParkRequirement() = default;

bool AResearchUnitInParkRequirement::IsSatisfied()
{
	return IsAnyInPark(m_oUnitTypes);
}

AResearchRequirement* AResearchUnitInParkRequirement::Create(const PPropertyValue* value, AResearchItem*,
                                                             AResearchManager*)
{
	auto requirement = std::make_unique<AResearchUnitInParkRequirement>();
	return ReadUnitTypes(*value, requirement->m_oUnitTypes) ? requirement.release() : nullptr;
}

AResearchParkRatingRequirement::AResearchParkRatingRequirement() = default;
AResearchParkRatingRequirement::~AResearchParkRatingRequirement() = default;

bool AResearchParkRatingRequirement::IsSatisfied()
{
	return false;
}

AResearchRequirement* AResearchParkRatingRequirement::Create(const PPropertyValue*, AResearchItem*, AResearchManager*)
{
	return new AResearchParkRatingRequirement;
}

AResearchParkHasOpenedRequirement::AResearchParkHasOpenedRequirement() = default;
AResearchParkHasOpenedRequirement::~AResearchParkHasOpenedRequirement() = default;

bool AResearchParkHasOpenedRequirement::IsSatisfied()
{
	return AUnitManager::GetUnitManager()->GetUnitType("WelcCntr")->GetNumUnits() != 0;
}

AResearchRequirement* AResearchParkHasOpenedRequirement::Create(const PPropertyValue*, AResearchItem*,
                                                                AResearchManager*)
{
	return new AResearchParkHasOpenedRequirement;
}

AResearchDiseaseFoundRequirement::AResearchDiseaseFoundRequirement(DISEASE_TYPES disease) : m_eDisease(disease)
{
}
AResearchDiseaseFoundRequirement::~AResearchDiseaseFoundRequirement() = default;

bool AResearchDiseaseFoundRequirement::IsSatisfied()
{
	return AUnitManager::GetUnitManager()->GetDiseaseManager()->IsDiseaseFound(m_eDisease);
}

AResearchRequirement* AResearchDiseaseFoundRequirement::Create(const PPropertyValue* value, AResearchItem*,
                                                               AResearchManager*)
{
	return new AResearchDiseaseFoundRequirement(jpog::ReadDisease(*value));
}

AAwardRequirement::AAwardRequirement() = default;
AAwardRequirement::~AAwardRequirement() = default;

bool AAwardRequirement::GetUnitList(const PPropertyValue* value, TArray<AUnitFactoryUnitType*>& types)
{
	return ReadUnitTypes(*value, types);
}

AAwardDinoInParkRequirement::AAwardDinoInParkRequirement() : m_iMinDNA(0), m_oUnitTypes(0, 0)
{
}
AAwardDinoInParkRequirement::~AAwardDinoInParkRequirement() = default;

bool AAwardDinoInParkRequirement::IsSatisfied()
{
	return IsAnyInPark(m_oUnitTypes);
}

AAwardRequirement* AAwardDinoInParkRequirement::Create(const PPropertyValue* value, AAwardItem*, AAwardManager*)
{
	auto requirement = std::make_unique<AAwardDinoInParkRequirement>();
	if (value->IsType(PPropertyValue::TYPE_TPCSTRING) || value->IsType(PPropertyValue::TYPE_ARRAY))
	{
		GetUnitList(value, requirement->m_oUnitTypes);
		return requirement.release();
	}
	if (!value->IsType(PPropertyValue::TYPE_PROPS))
		return nullptr;
	const PProperties& properties = *value->GetProperties();
	const PPropertyValue* units = properties.GetProperty(TSystem::GetCStringPool()->Get("unit"));
	if (!units)
		return nullptr;
	GetUnitList(units, requirement->m_oUnitTypes);
	const PPropertyValue* dna =
	    properties.GetRequiredProperty(TSystem::GetCStringPool()->Get("dna"), PPropertyValue::TYPE_INT);
	if (!dna)
		return nullptr;
	requirement->m_iMinDNA = dna->GetInteger();
	return requirement.release();
}

AAwardVisitorSafetyRequirement::AAwardVisitorSafetyRequirement() : m_iMonths(0)
{
}
AAwardVisitorSafetyRequirement::~AAwardVisitorSafetyRequirement() = default;

bool AAwardVisitorSafetyRequirement::IsSatisfied()
{
	return false;
}

AAwardRequirement* AAwardVisitorSafetyRequirement::Create(const PPropertyValue* value, AAwardItem*, AAwardManager*)
{
	if (!value->IsType(PPropertyValue::TYPE_INT))
		return nullptr;
	auto* requirement = new AAwardVisitorSafetyRequirement;
	requirement->m_iMonths = value->GetInteger();
	return requirement;
}

AAwardVisitorEntryRequirement::AAwardVisitorEntryRequirement() : m_iVisitorType(0), m_iCount(0)
{
}
AAwardVisitorEntryRequirement::~AAwardVisitorEntryRequirement() = default;

bool AAwardVisitorEntryRequirement::IsSatisfied()
{
	return false;
}

AAwardRequirement* AAwardVisitorEntryRequirement::Create(const PPropertyValue* value, AAwardItem*, AAwardManager*)
{
	if (!value->IsType(PPropertyValue::TYPE_PROPS))
		return nullptr;
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	const PProperties& properties = *value->GetProperties();
	const PPropertyValue* type = properties.GetRequiredProperty(pool.Get("type"), PPropertyValue::TYPE_INT);
	const PPropertyValue* count = properties.GetRequiredProperty(pool.Get("count"), PPropertyValue::TYPE_INT);
	if (!type || !count)
		return nullptr;
	auto* requirement = new AAwardVisitorEntryRequirement;
	requirement->m_iVisitorType = type->GetInteger();
	requirement->m_iCount = count->GetInteger();
	return requirement;
}
