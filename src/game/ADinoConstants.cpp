#include "game/ADinoConstants.h"

#include "toshi/kernel/TSystem.h"

using Toshi::TLString;
using Toshi::TPCString;

const int ADinoConstants::RarityNames[] = {8197, 8229, 8225};
const int ADinoConstants::PeriodNames[] = {8198, 8214};
const int ADinoConstants::LocationNames[] = {8224, 8192, 8194, 8202};
const int ADinoConstants::ItemScoreNames[] = {8231, 8222, 8223, 8213, 8203, 8230};
const int ADinoConstants::ItemTypeNames[] = {8204, 8193, 8205, 8206, 8207};
const int ADinoConstants::ItemTypeNamesLong[] = {8204, 8193, 8208, 8209, 8210};
const int ADinoConstants::DinoClassNames[] = {8228, 8221, 8227, 8220};
const int ADinoConstants::DinoClassEatGroupNames[] = {8211, 8195};
const int ADinoConstants::DinoClassSizeGroupNames[] = {8226, 8219};
const int ADinoConstants::QuantityScoreRanges[] = {4, 8, 13, 18, 24, 30};
const int ADinoConstants::QualityScoreRanges[] = {0, 1, 4, 7, 11, 15};

namespace
{

template <int count> int Find(const char* const (&names)[count], const TPCString& name)
{
	for (int i = 0; i < count; ++i)
	{
		if (name.GetCString().Compare(names[i], -1) == 0)
			return i;
	}
	return -1;
}

TLString Text(int id)
{
	return Toshi::TSystem::GetLocale()->Get(id);
}

} // namespace

ADinoConstants& ADinoConstants::operator=(const ADinoConstants& other) = default;

ADinoConstants::Rarity ADinoConstants::TranslateRarityName(const TPCString& name)
{
	static const char* const names[] = {"Common", "Uncommon", "Rare"};
	return static_cast<Rarity>(Find(names, name));
}

ADinoConstants::Period ADinoConstants::TranslatePeriodName(const TPCString& name)
{
	static const char* const names[] = {"Cretaceous", "Jurassic"};
	return static_cast<Period>(Find(names, name));
}

ADinoConstants::Location ADinoConstants::TranslateLocationName(const TPCString& name)
{
	static const char* const names[] = {"NorthAmerica", "Africa", "Asia", "Europe"};
	return static_cast<Location>(Find(names, name));
}

TLString ADinoConstants::GetRarityName(Rarity rarity)
{
	return Text(RarityNames[rarity]);
}

TLString ADinoConstants::GetPeriodName(Period period)
{
	return Text(PeriodNames[period]);
}

TLString ADinoConstants::GetLocationName(Location location)
{
	return Text(LocationNames[location]);
}

TLString ADinoConstants::GetItemScoreName(ItemScore score)
{
	return Text(ItemScoreNames[score]);
}

TLString ADinoConstants::GetItemTypeName(ItemType type)
{
	return Text(ItemTypeNames[type]);
}

TLString ADinoConstants::GetItemTypeNameLong(ItemType type)
{
	return Text(ItemTypeNamesLong[type]);
}

TLString ADinoConstants::GetDinoClassName(DinoClass dinoClass)
{
	return Text(DinoClassNames[dinoClass]);
}

TLString ADinoConstants::GetDinoClassEatGroupName(DinoClassEatGroup group)
{
	return Text(DinoClassEatGroupNames[group]);
}

TLString ADinoConstants::GetDinoClassSizeGroupName(DinoClassSizeGroup group)
{
	return Text(DinoClassSizeGroupNames[group]);
}
