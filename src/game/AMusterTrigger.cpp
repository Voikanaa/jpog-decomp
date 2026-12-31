#include "game/AMusterTrigger.h"

#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AMusterTrigger, AAreaTrigger)

namespace
{

constexpr float CHECK_TIME = 2.0f;
constexpr char REQUIREMENT_CLASS[] = "TObject"; // the original forgot to give them a class of their own

TVector2 GetPlace(AUnit& unit)
{
	const TVector3 position = unit.GetSteer().GetPosition();
	return TVector2(position.x, position.z);
}

template <class Function> void ForEachDinosaur(const Function& function)
{
	Toshi::TNodeList<AUnitProxyNode>& nodes =
	    AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_DINOSAURS);
	for (AUnitProxyNode* node = nodes.Begin(); node != nodes.End(); node = node->Next())
	{
		if (AUnit* unit = node->m_pUnit ? node->m_pUnit->GetUnit() : nullptr)
			function(*unit);
	}
}

} // namespace

AMusterTrigger::AMusterTrigger() = default;

AMusterTrigger::~AMusterTrigger()
{
	m_oRequirements.DeleteAll();
}

bool AMusterTrigger::Serialise(ASaveData& data)
{
	AAreaTrigger::Serialise(data);
	data.StartSubSection("List");
	data.PutValue("ListLength", m_oRequirements.Count());
	for (DinoRequirement* type = m_oRequirements.Begin(); type != m_oRequirements.End(); type = type->Next())
	{
		data.PutValue("IsClassIndex", false);
		data.PutValue("ClassName", TCString(REQUIREMENT_CLASS));
		data.StartSubSection(REQUIREMENT_CLASS);
		data.PutValue("m_sDinoName", type->m_sDinoName);
		data.PutValue("m_iRequiredCount", type->m_iRequiredCount);
		data.PutValue("m_iCurrentCount", type->m_iCurrentCount);
		data.PutValue("m_bRequirementsMet", type->m_bRequirementsMet);
		data.EndSubSection(REQUIREMENT_CLASS);
	}
	data.EndSubSection("List");
	return true;
}

// The original can't load its own list: it creates objects of the class whose name it saved, and those have no room for
// the values.
bool AMusterTrigger::Deserialise(ASaveData& data)
{
	AAreaTrigger::Deserialise(data);
	data.StartSubSection("List");
	int count = 0;
	data.GetValue("ListLength", count);
	for (int i = 0; i < count; ++i)
	{
		bool isClassIndex = false;
		data.GetValue("IsClassIndex", isClassIndex);
		TCString className;
		data.GetValue("ClassName", className);
		auto* type = new DinoRequirement();
		data.StartSubSection(REQUIREMENT_CLASS);
		data.GetValue("m_sDinoName", type->m_sDinoName);
		data.GetValue("m_iRequiredCount", type->m_iRequiredCount);
		data.GetValue("m_iCurrentCount", type->m_iCurrentCount);
		data.GetValue("m_bRequirementsMet", type->m_bRequirementsMet);
		data.EndSubSection(REQUIREMENT_CLASS);
		m_oRequirements.InsertTail(type);
	}
	data.EndSubSection("List");
	return true;
}

void AMusterTrigger::AddRequiredDinoType(const TCString& species, const int& count)
{
	auto* type = new DinoRequirement();
	type->m_sDinoName = species;
	type->m_iRequiredCount = count;
	m_oRequirements.InsertTail(type);
}

int AMusterTrigger::GetDinoCount(const TPCString& species)
{
	int count = 0;
	ForEachDinosaur(
	    [&](AUnit& dinosaur)
	    {
		    if (!dinosaur.IsDying() && dinosaur.GetTypeInfo()->GetTypeName() == species &&
		        IsPositionInArea(GetPlace(dinosaur)))
			    ++count;
	    });
	return count;
}

// Dead ones count too.
bool AMusterTrigger::IsConditionMet(float time)
{
	m_fTimeUntilCheck -= time;
	if (m_fTimeUntilCheck > 0.0f)
		return false;
	if (m_oRequirements.IsEmpty())
		return true;
	for (DinoRequirement* type = m_oRequirements.Begin(); type != m_oRequirements.End(); type = type->Next())
	{
		type->m_bRequirementsMet = false;
		type->m_iCurrentCount = 0;
	}
	int numMet = 0;
	ForEachDinosaur(
	    [&](AUnit& dinosaur)
	    {
		    if (!IsPositionInArea(GetPlace(dinosaur)))
			    return;
		    const TCString& name = dinosaur.GetTypeInfo()->GetTypeName().GetCString();
		    for (DinoRequirement* type = m_oRequirements.Begin(); type != m_oRequirements.End(); type = type->Next())
		    {
			    if (type->m_bRequirementsMet || !(type->m_sDinoName == name))
				    continue;
			    if (++type->m_iCurrentCount >= type->m_iRequiredCount)
			    {
				    type->m_bRequirementsMet = true;
				    ++numMet;
			    }
			    return;
		    }
	    });
	m_fTimeUntilCheck = CHECK_TIME;
	return numMet >= m_oRequirements.Count();
}
