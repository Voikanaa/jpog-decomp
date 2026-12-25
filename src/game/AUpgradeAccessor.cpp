#include "game/AUpgradeAccessor.h"

#include "game/AParkManager.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "ppropertyparser/PPropertyValue.h"

AUpgradeAccessor::AUpgradeAccessor(const char* name, SetMethod set) : AAccessor(name, nullptr, set, nullptr, nullptr)
{
}

AUpgradeAccessor::~AUpgradeAccessor() = default;

bool AUpgradeAccessor::CallAccessGet(Toshi::TObject*, PPropertyValue& value)
{
	const AResearchItem* item = AParkManager::GetResearchManager()->FindItemByName(GetName());
	if (!item)
		return false;
	value.SetBoolean(item->GetStatus() == AResearchManager::RESEARCH_DONE);
	return true;
}

ABaseAccessor* AUpgradeAccessor::Clone()
{
	return new AUpgradeAccessor(*this);
}
