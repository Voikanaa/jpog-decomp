#include "game/ADeployArtifactServiceTarget.h"
#include "game/AQualities.h"
#include "game/AServiceTarget.h"
#include "game/ASteer.h"
#include "game/AVaccinateServiceTarget.h"
#include "game/AVisFoodData.h"
#include "game/SaveFixture.h"
#include "game/SpeciesPark.h"
#include "ppropertyparser/PProperties.h"

#include <doctest/doctest.h>
#include <string>

using jpog::test::SpeciesPark;
using Toshi::TVector3;

namespace
{

struct TestQualities : AQualities
{
	TestQualities(float violent, float nonViolent, float environmental, unsigned int dinos = 0)
	{
		m_afValues[QUALITY_VIOLENT] = violent;
		m_afValues[QUALITY_NON_VIOLENT] = nonViolent;
		m_afValues[QUALITY_ENVIRONMENTAL] = environmental;
		m_uiDinoSeenMask = dinos;
	}
};

} // namespace

TEST_CASE("AServiceTarget: a unit and its priorities")
{
	SpeciesPark park;
	const TVector3 position(3.0f, 0.0f, 4.0f);
	AUnit* unit = park.units->CreateUnit("raptor", position, TVector3::VEC_POSZ);
	REQUIRE(unit != nullptr);
	AServiceTarget target(unit, static_cast<AServiceTarget::TargetType>(2), 6, 3);
	CHECK(target.IsMatch(unit));
	CHECK(target.IsValid());
	CHECK(target.GetTargetPos().x == 3.0f);
	CHECK(target.GetModifiedPriority(1) == 0.0f);
	target.SetPriorityModifier(1, 0.5f);
	CHECK(target.GetModifiedPriority(1) == 3.0f);
	target.Claim();
	CHECK(target.IsClaimed());
	CHECK(target.GetModifiedPriority(1) == 0.0f);

	AServiceTarget other;
	CHECK_FALSE(other.IsValid());
	CHECK_FALSE(target.IsMatch(other));
	jpog::test::CheckSaved(target, other);
	CHECK(target.IsMatch(other));
	CHECK(other.GetBasePriority() == 6);
	other.Unclaim();
	CHECK(other.GetModifiedPriority(1) == 3.0f);
	other.SetType(static_cast<AServiceTarget::TargetType>(1));
	CHECK_FALSE(target.IsMatch(other));

	park.units->DestroyAllUnits();
	CHECK_FALSE(target.IsValid());
	CHECK(target.GetTargetPos().x == 0.0f);
}

TEST_CASE("AVaccinateServiceTarget: a unit and vaccines")
{
	SpeciesPark park;
	AUnit* unit = park.units->CreateUnit("raptor", TVector3(3.0f, 0.0f, 4.0f), TVector3::VEC_POSZ);
	AVaccinateServiceTarget target(unit);
	target.AddVaccine(DISEASE_TICKS);
	target.AddVaccine(DISEASE_RABIES);
	target.RemoveVaccine(DISEASE_TICKS);
	CHECK(target.GetVaccinate(DISEASE_RABIES));
	CHECK_FALSE(target.GetVaccinate(DISEASE_TICKS));
	CHECK(target.IsValid());
	CHECK(target.IsMatch(unit));

	AVaccinateServiceTarget other(unit);
	CHECK_FALSE(target.IsMatch(static_cast<AServiceTarget&>(other)));
	jpog::test::CheckSaved<AServiceTarget>(target, other);
	CHECK(target.IsMatch(static_cast<AServiceTarget&>(other)));
	park.units->DestroyAllUnits();
	CHECK_FALSE(target.IsValid());
}

TEST_CASE("ADeployArtifactServiceTarget: a place")
{
	const SpeciesPark park;
	ADeployArtifactServiceTarget target(TVector3(1.0f, 2.0f, 3.0f), 4);
	CHECK(target.GetArtifactType() == 4);
	CHECK(target.IsValid());
	CHECK_FALSE(target.IsUnitTarget());
	CHECK_FALSE(target.IsMatch(static_cast<AServiceTarget&>(target)));
	ADeployArtifactServiceTarget other;
	jpog::test::CheckSaved<AServiceTarget>(target, other);
	CHECK(other.GetTargetPos() == TVector3(1.0f, 2.0f, 3.0f));
	CHECK(other.GetArtifactType() == 0); // isn't saved
}

TEST_CASE("AQualities: scores")
{
	const SpeciesPark park;
	TestQualities qualities(0.5f, 3.0f, 0.25f, 0b1010);
	CHECK(qualities.GetValueCapped(AQualities::QUALITY_NON_VIOLENT) == 1.0f);
	CHECK(qualities.GetValueCapped(2) == 0.25f);
	CHECK(qualities.GetOverallScore() == doctest::Approx(1.75f / 3.0f));
	CHECK(qualities.GetBestDinoSeenWorth() == 5); // the brachiosaur is worth 4
	CHECK(std::string(AQualities::scm_aszQualityTypeNames[AQualities::QUALITY_VIOLENT]) == "Violent");
	TestQualities other(0.0f, 0.0f, 0.0f);
	jpog::test::CheckSaved<AQualities>(qualities, other);
	CHECK(other.GetDinoSeenMask() == 0b1010);
	CHECK(other.GetOverallScore() == qualities.GetOverallScore());
}

TEST_CASE("AVisFoodData: what a stall sells")
{
	const SpeciesPark park;
	WriteUnit(park.folder, "stall.ini",
	          "Unit { TClass = TestUnit; }\n"
	          "Component[0] { NumFoodTypes = 2; NumReleased = 3; MaxActualFrequency = 7; Quality = 0.5;\n"
	          "Food[0] { CodeName = burger; Cost = 5; Delay = 2.5; }\n"
	          "Food[1] { CodeName = cola; Quality = 0.75; } }\n");
	AUnitFactoryUnitType* type = park.units->GetUnitType("stall");
	REQUIRE(type != nullptr);
	AVisFoodData data;
	data.Initialise(type->GetSubSection("Component", 0));
	CHECK(data.GetNumFoodTypes() == 2);
	CHECK(data.IsIndexValid(1));
	CHECK_FALSE(data.IsIndexValid(2));
	CHECK_FALSE(data.IsIndexValid(-1));
	CHECK(data.GetNumReleased() == 3);
	CHECK(data.GetMaxReleasedForTrigger() == 0);
	CHECK(data.GetMaxReleasedHardLimit() == 255);
	CHECK(data.GetMinActualFrequency() == 1.0f);
	CHECK(data.GetMaxActualFrequency() == 7.0f);
	CHECK(data.GetBaseQuality() == 0.5f);
	CHECK(data.GetFoodTypeCodeName(0).GetCString() == "burger");
	CHECK(data.GetFoodTypeCost(0) == 5);
	CHECK(data.GetFoodTypeDelay(0) == 2.5f);
	CHECK(data.GetFoodTypeQuality(0) == 1.0f);
	CHECK(data.GetFoodTypeQuality(1) == 0.75f);
}
