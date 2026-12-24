#include "game/ADiseaseManager.h"
#include "game/SaveFixture.h"
#include "game/SpeciesPark.h"
#include "toshi/kernel/math/TVector3.h"

#include <doctest/doctest.h>
#include <vector>

using jpog::test::SpeciesPark;
using Toshi::TVector3;

namespace
{

// A park in its third year with four raptors.
struct RaptorPark : SpeciesPark
{
	RaptorPark()
	{
		park.time.IncrementTime(25.0f * 300.0f, true);
		for (int i = 0; i < 4; ++i)
		{
			AUnit* unit = Dinos().SpawnNewDinosaur(2, TVector3(static_cast<float>(i), 0.0f, 0.0f), TVector3::VEC_POSX);
			REQUIRE(unit != nullptr);
			raptors.push_back(static_cast<TestUnit*>(unit));
			Dinos().HaveCreatedDinosaur(2);
		}
	}

	std::vector<TestUnit*> GetSick() const
	{
		std::vector<TestUnit*> sick;
		for (TestUnit* raptor : raptors)
			if (raptor->IsSick())
				sick.push_back(raptor);
		return sick;
	}

	std::vector<TestUnit*> raptors;
};

} // namespace

TEST_SUITE("ADiseaseManager")
{
	TEST_CASE("what the player knows")
	{
		SpeciesPark park;
		ADiseaseManager diseases;
		CHECK(diseases.Create());
		diseases.FoundDisease(DISEASE_TICKS);
		diseases.FoundDisease(DISEASE_TICKS);
		diseases.FoundVaccine(DISEASE_RABIES);
		CHECK(diseases.NumDiseasesFound() == 1);
		CHECK(diseases.NumVaccinesFound() == 1);
		CHECK(jpog::test::g_iResearchUpdates == 2);
		CHECK(diseases.IsDiseaseFound(DISEASE_TICKS));
		CHECK_FALSE(diseases.IsVaccineFound(DISEASE_TICKS));
		CHECK(diseases.IsVaccineFound(DISEASE_RABIES));
		CHECK(diseases.GetVaccineCost(DISEASE_RABIES) == 1000.0f);

		ADiseaseManager other;
		jpog::test::CheckSaved(diseases, other);
		CHECK(other.IsDiseaseFound(DISEASE_TICKS));
		CHECK_FALSE(other.IsVaccineFound(DISEASE_RABIES)); // as in the original
		CHECK(other.NumVaccinesFound() == 1);
	}

	TEST_CASE("older parks have more diseases")
	{
		SpeciesPark park;
		ADiseaseManager diseases;
		CHECK(diseases.GetNumDinosToCheck() == 0);
		for (const int expected : {2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5})
		{
			park.park.time.IncrementTime(12.0f * 300.0f, true);
			CHECK(diseases.GetNumDinosToCheck() == expected);
		}
	}

	TEST_CASE("an outbreak")
	{
		RaptorPark park;
		ADiseaseManager diseases;
		jpog::test::g_iActiveCheat = 11;
		CHECK(diseases.DiseaseCheck());
		CHECK(park.GetSick().empty());
		jpog::test::g_iActiveCheat = -1;
		for (int i = 0; i < 100 && park.GetSick().empty(); ++i)
			diseases.DiseaseCheck();
		const std::vector<TestUnit*> sick = park.GetSick();
		REQUIRE_FALSE(sick.empty());
		CHECK(sick.size() <= 3);
		for (const TestUnit* raptor : sick)
		{
			CHECK(raptor->m_uiDisease == sick[0]->m_uiDisease);
			CHECK(raptor->m_uiDisease < DISEASE_COUNT);
			CHECK(raptor->m_fSeverity >= 0.1f);
			CHECK(raptor->m_fSeverity <= 1.0f);
		}
		diseases.Update(0.5f);
		CHECK(sick[0]->m_fTimeSick == 0.5f);
		sick[0]->m_uiDisease = 0;
		diseases.Update(0.5f); // forgets the healthy one
		sick[0]->m_uiDisease = 1;
		diseases.Update(0.5f);
		CHECK(sick[0]->m_fTimeSick == 0.5f);
	}
}
