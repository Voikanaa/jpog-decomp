// Blood, sparks, splashes and steps of a unit's animations. Expected values are worked out by hand.

#include "game/AAnimBreakpoint.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationState.h"
#include "game/ABloodParticles.h"
#include "game/ALocator.h"
#include "game/ASparkParticles.h"
#include "game/AUnitTraits.h"
#include "game/ParticlePark.h"
#include "game/TestParticles.h"
#include "game/TestVisibleUnit.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using jpog::test::g_aChannels;
using jpog::test::g_aParticleSettings;
using Library = AAnimParticleLibrary;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

class EffectUnit : public TestVisibleUnit
{
public:
	TClass& GetClass() const override;
	int GetNumTraits() const override { return TRAIT_HUNGER_THIRST_STRESS + 1; } // steps read the last ones
	void FootstepCallback(const AAnimBreakpoint* breakpoint) override { AVisibleUnit::FootstepCallback(breakpoint); }
	static TClass m_sClass;

protected:
	void LoadINX() override { AVisibleUnit::LoadINX(); }

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(EffectUnit, TestVisibleUnit)

constexpr char UNIT[] = R"(Unit { TClass = EffectUnit; }
Animations { Model = raptor; }
dinoparticles {
	numanims = 3;
	anim[0] {
		animname = walk_lp; numeffects = 3;
		effect[0] { bone = D_Head; particletype = sparks; sparkhead = 4; framenum = 3; numparticles = 20; locatordiry = 2;
		            locatordirz = 5; startr = 51; ejectforce = 6; }
		effect[1] { bone = nonsense; framenum = 6; }
		effect[2] { bone = D_Head; framenum = 9; useonlyindry = 1; }
	}
	anim[1] { animname = nonsense_lp; numeffects = 1; effect[0] { bone = D_Head; framenum = 12; } }
}
Medium_Splash { animname = walk_lp; bone = D_Head; framenum = 15; locatoroffsetx = 3; locatoroffsettype = local; }
Dust { animname = walk_lp; bone = D_Head; framenum = 18; locatdirtype = world; }
Nameless { animname = walk_lp; bone = D_Head; framenum = 21; }
Large_Splash { animname = walk_lp; bone = D_Head; }
)";

struct EffectPark : jpog::test::ParticlePark
{
	EffectPark()
	{
		EffectUnit::m_sClass.InitialiseStatic();
		jpog::test::WriteUnit(folder, "raptor.ini", UNIT);
		jpog::test::SkeletonOptions skeleton = jpog::test::VisiblePark::Options();
		skeleton.boneNames[1] = "D_Head";
		folder.Write("Data/Models/raptor.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(skeleton)));
		for (const char* name : {"Medium_Splash", "Large_Splash", "Dust"})
			g_aParticleSettings[name].m_uiFlags = Library::SETTING_OFFSET_IN_WORLD;
		CreateSystem();
		AUnit* created = manager->CreateUnit("raptor", TVector3(10.0f, 0.0f, 20.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(created != nullptr);
		unit = static_cast<EffectUnit*>(created);
		unit->SetRender(true);
	}
	~EffectPark()
	{
		g_aParticleSettings.clear();
		jpog::test::g_apParticles.clear();
	}

	std::vector<ASplashParticles*> GetEffects() { return jpog::test::ParticleSystemAccess::FindOwned(*system, unit); }
	// Those of walking, in order.
	std::vector<const AAnimBreakpoint*> GetBreakpoints()
	{
		AAnimationState* walk = unit->GetAnimatableObject()->GetObjectType()->GetState(OBJECT_ANIM_WALK);
		std::vector<const AAnimBreakpoint*> all;
		if (auto* list = walk->GetAnimBreakpoints(walk->GetAnimationID("lp")))
			for (AAnimBreakpoint* it = list->Begin(); it != list->End(); it = it->Next())
				all.push_back(it);
		return all;
	}
	static AAnimBreakpoint MakeBreakpoint(const Library::AAnimParticleSetting& setting)
	{
		AParams data;
		setting.FillParams(data);
		data.SetParam(Library::EFFECT_LOCATOR, AParam("D_Head"));
		AAnimBreakpoint breakpoint;
		breakpoint.SetBPData(0, 0.0f, data, setting.m_oCallback);
		return breakpoint;
	}

	EffectUnit* unit;
};

} // namespace

TEST_CASE("AVisibleUnit: the effects of its file")
{
	EffectPark park;
	const std::vector<const AAnimBreakpoint*> breakpoints = park.GetBreakpoints();
	std::string frames;
	for (const AAnimBreakpoint* breakpoint : breakpoints)
		frames += std::to_string(static_cast<int>(Toshi::TMath::Round(breakpoint->GetBPTime() * 30.0f))) + " ";
	REQUIRE(frames == "3 9 15 18 ");

	const AParams& sparks = breakpoints[0]->GetUserData();
	CHECK(sparks.NumParams() == 24);
	CHECK(sparks.GetParam(Library::EFFECT_LOCATOR).GetString() == TCString("D_Head"));
	CHECK(sparks.GetParam(Library::EFFECT_AMOUNT).GetFloat() == 0.2f);
	CHECK(sparks.GetParam(Library::EFFECT_SPARK_HEAD).GetFloat() == 4.0f);
	CHECK(sparks.GetParam(Library::EFFECT_FORCE).GetFloat() == 6.0f);
	CHECK(sparks.GetParam(Library::EFFECT_START_COLOUR).GetVector4().x == 0.2f);
	CHECK(sparks.GetParam(Library::EFFECT_DIRECTION).GetVector3() == TVector3(0.0f, 2.0f, 0.0f)); // only the first
	const AParams& blood = breakpoints[1]->GetUserData();
	CHECK(blood.GetParam(Library::EFFECT_DIRECTION).GetVector3() == TVector3::VEC_POSX);
	CHECK(blood.GetParam(Library::EFFECT_FLAGS).GetInt32() == Library::SETTING_ONLY_IN_DRY);

	const AParams& medium = breakpoints[2]->GetUserData();
	CHECK(medium.GetParam(Library::EFFECT_OFFSET).GetVector3() == TVector3(3.0f, 0.0f, 0.0f));
	CHECK(medium.GetParam(Library::EFFECT_FLAGS).GetInt32() == Library::SETTING_MEDIUM_SPLASH);
	CHECK(breakpoints[3]->GetUserData().GetParam(Library::EFFECT_FLAGS).GetInt32() ==
	      (Library::SETTING_OFFSET_IN_WORLD | Library::SETTING_DIRECTION_IN_WORLD | Library::SETTING_SMALL_SPLASH));
}

TEST_CASE("AVisibleUnit: blood, sparks and dust")
{
	EffectPark park;
	Library::AAnimParticleSetting setting;
	setting.m_iNumParticles = 7;
	const AAnimBreakpoint breakpoint = EffectPark::MakeBreakpoint(setting);

	const auto count = [&] { return park.GetEffects().size(); };
	park.unit->BloodCallback(&breakpoint);
	REQUIRE(count() == 1);
	const ASplashParticles& blood = *park.GetEffects()[0];
	CHECK(dynamic_cast<const ABloodParticles*>(&blood) != nullptr);
	CHECK(blood.GetNumParticles() == 7);
	CHECK(blood.GetLifeLostPerSecond() == 1.2f);
	REQUIRE(blood.GetLocator() != nullptr);
	CHECK(std::string(blood.GetLocator()->GetName()) == "D_Head");
	park.unit->SparkCallback(&breakpoint);
	CHECK(count() == 2);
	park.unit->SplashCallback(&breakpoint);
	CHECK(count() == 3);

	// Not in this weather.
	setting.m_uiFlags = Library::SETTING_ONLY_IN_WET;
	const AAnimBreakpoint wet = EffectPark::MakeBreakpoint(setting);
	park.unit->SplashCallback(&wet);
	CHECK(count() == 3);
	jpog::test::g_eWeather = AWeatherManager::WEATHER_LIGHT_RAIN;
	park.unit->SplashCallback(&wet);
	CHECK(count() == 4);
	setting.m_uiFlags = Library::SETTING_ONLY_IN_DRY;
	const AAnimBreakpoint dry = EffectPark::MakeBreakpoint(setting);
	park.unit->SplashCallback(&dry);
	CHECK(count() == 4);
	jpog::test::g_eWeather = AWeatherManager::WEATHER_NORMAL;

	// Not under water.
	setting.m_uiFlags = Library::SETTING_ONLY_ABOVE_WATER | Library::SETTING_OFFSET_IN_WORLD;
	setting.m_vOffset = TVector3(0.0f, 100.0f, 0.0f);
	const AAnimBreakpoint deep = EffectPark::MakeBreakpoint(setting);
	park.unit->SplashCallback(&deep);
	CHECK(count() == 4);
	setting.m_vOffset = TVector3(0.0f, -100.0f, 0.0f);
	const AAnimBreakpoint high = EffectPark::MakeBreakpoint(setting);
	park.unit->SplashCallback(&high);
	CHECK(count() == 5);

	// Water with its own rings.
	jpog::test::SwitchTerrainShader shader;
	shader.m_bWater = true;
	jpog::test::TerrainAccess::SetShader(park.terrain->Get(), &shader);
	setting.m_uiFlags =
	    Library::SETTING_SPLASH_IN_WATER | Library::SETTING_OFFSET_IN_WORLD | Library::SETTING_MEDIUM_SPLASH;
	setting.m_vOffset = TVector3(0.0f, 100.0f, 0.0f);
	const AAnimBreakpoint water = EffectPark::MakeBreakpoint(setting);
	park.unit->SplashCallback(&water);
	CHECK(count() == 5); // it doesn't belong to the unit
	REQUIRE(jpog::test::g_apParticles.size() == 1);
	CHECK(jpog::test::g_apParticles[0].AsSplash().GetNumParticles() == 10);
	jpog::test::TerrainAccess::SetShader(park.terrain->Get(), nullptr);

	// Not while the unit isn't drawn.
	park.unit->SetRender(false);
	park.unit->BloodCallback(&breakpoint);
	park.unit->SparkCallback(&breakpoint);
	park.unit->SplashCallback(&breakpoint);
	CHECK(count() == 5);
}

TEST_CASE("AVisibleUnit: a step")
{
	EffectPark park;
	ASoundManager sounds;
	AParams data;
	data.SetNumParams(5);
	for (int i = 0; i < 4; ++i)
		data.SetParam(i, AParam(0.0f));
	data.SetParam(4, AParam(1));
	AAnimBreakpoint breakpoint;
	breakpoint.SetBPData(1, 0.0f, data, AAnimFnPtrWrapper());
	g_aChannels.clear();
	park.unit->FootstepCallback(&breakpoint);
	REQUIRE(g_aChannels.size() == 1);
	CHECK(g_aChannels.begin()->second.sound == 1);
	data.SetParam(4, AParam(0));
	breakpoint.SetBPData(1, 0.0f, data, AAnimFnPtrWrapper());
	park.unit->FootstepCallback(&breakpoint);
	CHECK(g_aChannels.size() == 1);
	g_aChannels.clear();
}
