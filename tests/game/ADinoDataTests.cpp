// The tables about dinosaurs and units.

#include "game/ADinoConstants.h"
#include "game/ADinoEventTypes.h"
#include "game/ADrivesEnumeration.h"
#include "game/AFossilHuntRegion.h"
#include "game/ASteerTraits.h"
#include "game/AUnitTraits.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TWString;

namespace
{

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

} // namespace

TEST_CASE("ADrivesEnumeration: names and texts")
{
	CHECK(ADrivesEnumeration::GetID(TWString("eat")) == 6);
	CHECK(ADrivesEnumeration::GetDriveEnum("Muster") == 25);
	CHECK(ADrivesEnumeration::GetDriveEnum("Territory") == 11); // the first of two
	CHECK(ADrivesEnumeration::GetDriveEnum("Fly") == 0);
	CHECK(ADrivesEnumeration::GetName(12) == TWString("Flee"));
	CHECK(ADrivesEnumeration::GetLocaleID(6) == 1045);
	CHECK(ADrivesEnumeration::GetLocaleID(25) == 1040);
}

TEST_CASE("ADinoEventTypes: names and numbers")
{
	CHECK(ADinoEventTypes::GetEventID(TWString("Killed"), 0) == 68);
	CHECK(ADinoEventTypes::GetEventID(TWString("Killed"), 1) == 67);
	CHECK(ADinoEventTypes::GetEventID(TWString("killed"), 1) == -1);
	CHECK(ADinoEventTypes::GetEventID(ADinoEventTypes::EDINO_EVENT_STRESSED, 1) == 48);
	CHECK(ADinoEventTypes::GetName(ADinoEventTypes::EDINO_EVENT_SICK, 0) == TWString("Sick"));
}

TEST_CASE("ADinoConstants: names")
{
	CHECK(ADinoConstants::TranslateRarityName(Name("Rare")) == ADinoConstants::RARITY_RARE);
	CHECK(ADinoConstants::TranslateRarityName(Name("rare")) == -1);
	CHECK(ADinoConstants::TranslatePeriodName(Name("Jurassic")) == ADinoConstants::PERIOD_JURASSIC);
	CHECK(ADinoConstants::TranslateLocationName(Name("Europe")) == ADinoConstants::LOCATION_EUROPE);
	CHECK(ADinoConstants::TranslateLocationName(Name("Australia")) == -1);

	// Without texts loaded, all are empty.
	const Toshi::TLString none;
	CHECK(ADinoConstants::GetRarityName(ADinoConstants::RARITY_RARE) == none);
	CHECK(ADinoConstants::GetPeriodName(ADinoConstants::PERIOD_JURASSIC) == none);
	CHECK(ADinoConstants::GetLocationName(ADinoConstants::LOCATION_ASIA) == none);
	CHECK(ADinoConstants::GetItemScoreName(static_cast<ADinoConstants::ItemScore>(5)) == none);
	CHECK(ADinoConstants::GetItemTypeName(static_cast<ADinoConstants::ItemType>(4)) == none);
	CHECK(ADinoConstants::GetItemTypeNameLong(static_cast<ADinoConstants::ItemType>(4)) == none);
	CHECK(ADinoConstants::GetDinoClassName(static_cast<ADinoConstants::DinoClass>(3)) == none);
	CHECK(ADinoConstants::GetDinoClassEatGroupName(static_cast<ADinoConstants::DinoClassEatGroup>(1)) == none);
	CHECK(ADinoConstants::GetDinoClassSizeGroupName(static_cast<ADinoConstants::DinoClassSizeGroup>(1)) == none);
}

TEST_CASE("AFossilHuntRegion: names of textures")
{
	TCString name("Fosl/bone.tga");
	AFossilHuntRegion::ConvertTextureName(name);
	CHECK(name == "Fsl_bone");
	name = "Map/a/b.tga";
	AFossilHuntRegion::ConvertTextureName(name);
	CHECK(name == "Map_a/b"); // only the first slash
	name = "abc";
	AFossilHuntRegion::ConvertTextureName(name);
	CHECK(name == "abc");

	AFossilHuntRegion region;
	region.m_sName = Name("Badlands");
	region.m_oPosition = Toshi::TVector2(3.0f, 4.0f);
	CHECK(region.GetName().GetCString() == "Badlands");
	CHECK(region.GetTitle() == Toshi::TLString());
	CHECK(region.GetPosition().y == 4.0f);
}

TEST_CASE("AUnitTraits: names")
{
	CHECK(TCString("Health") == AUnitTraits::GetTraitString(0));
	CHECK(TCString("CamRadius") == AUnitTraits::GetTraitString(9));
	CHECK(TCString("Visual") == AUnitTraits::GetTraitString(19));
	CHECK(TCString("Territory") == AUnitTraits::GetTraitString(33));
	CHECK(TCString("HungerThirstStress") == AUnitTraits::GetTraitString(50));
	CHECK(TCString("Health") == AUnitTraits::GetTraitString(51));
	CHECK(TCString("Radius") == AUnitTraits::GetTraitStringDirect(ETRAIT_UNIT, 5));
	CHECK(TCString("Speed") == AUnitTraits::GetTraitStringDirect(ETRAIT_VISIBLE, 2));
	CHECK(TCString("Acc") == AUnitTraits::GetTraitStringDirect(ETRAIT_ACTIVE, 5));
	CHECK(TCString("Mass") == AUnitTraits::GetTraitStringDirect(ETRAIT_DINO, 4));
	CHECK(TCString("Health") == AUnitTraits::GetTraitStringDirect(static_cast<ETRAIT_TYPES>(4), 3));
}

TEST_CASE("ASteerTraits: start at zero")
{
	ASteerTraits traits;
	CHECK(traits.m_fMaxSpeed == 0.0f);
	ASteerTraits fast;
	fast.m_fMaxSpeed = 5.0f;
	fast.m_fDeceleration = 2.0f;
	traits = fast;
	CHECK(traits.m_fMaxSpeed == 5.0f);
	CHECK(traits.m_fDeceleration == 2.0f);
}
