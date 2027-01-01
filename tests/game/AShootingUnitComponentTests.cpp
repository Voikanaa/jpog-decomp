// A unit that shoots at others. Expected values are worked out by hand.

#include "game/AAnimatableObject.h"
#include "game/AShootingUnitComponent.h"
#include "game/OriginalSaves.h"
#include "game/ParticlePark.h"
#include "game/SaveFixture.h"
#include "game/TestParticles.h"
#include "game/TestVisibleUnit.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <string>

using jpog::test::g_aChannels;
using Toshi::TMath;
using Toshi::TVector3;
using Shooting = AShootingUnitComponent;

namespace
{

class TestShooting : public AShootingUnitComponent
{
public:
	using AShootingUnitComponent::Imp_UpdateControl;
	using AShootingUnitComponent::m_scfMaxRecoilAngle;
};

struct Fixture : jpog::test::ParticlePark
{
	Fixture()
	{
		TestVisibleUnit::m_sClass.InitialiseStatic();
		AUnitComponent::InitialiseAllToshiStatics();
		jpog::test::SkeletonOptions skeleton = jpog::test::VisiblePark::Options();
		skeleton.boneNames[1] = "h_R_Hand";
		skeleton.moreSequences = {"shoot_Hel", "shoot_Hel_Rt", "shoot_Hel_Lt", "shoot_Hel_rc", "idle_Hel_lp"};
		folder.Write("Data/Models/raptor.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton(skeleton)));
		for (const char* model : {"snprifle", "tazer"})
			folder.Write((std::string("Data/Models/") + model + ".tmd").c_str(),
			             jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		jpog::test::WriteUnit(folder, "raptor.ini",
		                      "Unit { TClass = TestVisibleUnit; }\nAnimations { Model = raptor; }\n");
		SetConstants(1.0f);
		CreateSystem();
		shooter = Create(TVector3(20.0f, 0.0f, 20.0f));
		target = Create(TVector3(30.0f, 0.0f, 20.0f));
		shooting.Initialise(*shooter, nullptr);
		shooting.SetShootRange(-0.5f, 0.0f, 1.0f);
		g_aChannels.clear();
	}
	~Fixture()
	{
		shooting.SetWeapon(Shooting::WEAPON_NONE);
		manager->DestroyAllUnits();
	}

	TestVisibleUnit* Create(const TVector3& position)
	{
		AUnit* unit = manager->CreateUnit("raptor", position, TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit != nullptr);
		return static_cast<TestVisibleUnit*>(unit);
	}
	// The sniper rifle: from 5 to 50 far, two shots, at most half a second to aim.
	void SetConstants(float hitChance)
	{
		const std::string text =
		    "FloatConstants { SniperRifleAimWaitBase = 0.5; SniperRifleAimWaitLongRange = 1; "
		    "SniperRifleAimWaitSmallTarget = 1; SniperRifleAimWaitNotMoving = 1; SniperRifleAimWaitFastMoving = 1; "
		    "SniperRifleHitChanceBase = " +
		    std::to_string(hitChance) +
		    "; SniperRifleHitChanceLongRange = 1; SniperRifleHitChanceSmallTarget = 1; "
		    "SniperRifleHitChanceNotMoving = 1; SniperRifleHitChanceFastMoving = 1; SniperRifleMinRange = 5; "
		    "SniperRifleMaxRange = 50; SniperRifleLongRange = 30; SniperRifleTimeToLoadRound = 2; "
		    "SniperRifleReloadWait = 4; TazerMinRange = 1; TazerMaxRange = 3; ShootTargetSmallSize = 5; "
		    "ShootTargetNotMovingSpeed = 1; ShootTargetFastMovingSpeed = 1; }\n"
		    "IntConstants { SniperRifleShotsPerClip = 2; TazerShotsPerClip = 1; }\n";
		folder.Write("Data/Constant.ini", jpog::test::Bytes(text.begin(), text.end()));
		AConstants::Initialise();
	}
	bool HasSound(int sound) const
	{
		for (const auto& [channel, playing] : g_aChannels)
			if (playing.sound == sound)
				return true;
		return false;
	}
	int UpdateUntilShot(int maxSteps)
	{
		int steps = 0;
		while (!shooting.IsPlayingRecoilAnim() && steps < maxSteps)
		{
			shooting.Imp_UpdateControl(0.25f);
			++steps;
		}
		return steps;
	}

	TestVisibleUnit* shooter;
	TestVisibleUnit* target;
	TestShooting shooting;
};

} // namespace

TEST_SUITE("AShootingUnitComponent" * doctest::skip(JPOG_TEST_TERRAIN == 0))
{
	TEST_CASE_FIXTURE(Fixture, "scores targets by their place")
	{
		shooting.SetWeapon(Shooting::WEAPON_SNIPER_RIFLE);
		CHECK(shooting.GetRangeScore(nullptr) == 0.0f);
		CHECK(shooting.GetRangeScore(target) == doctest::Approx(1.0f));
		target->GetSteer().SetPosition(TVector3(24.0f, 0.0f, 20.0f)); // too near
		CHECK(shooting.GetRangeScore(target) == 0.0f);
		target->GetSteer().SetPosition(TVector3(80.0f, 0.0f, 20.0f)); // too far
		CHECK(shooting.GetRangeScore(target) == 0.0f);
		target->GetSteer().SetPosition(TVector3(10.0f, 0.0f, 20.0f)); // behind
		CHECK(shooting.GetRangeScore(target) == 0.0f);

		// An eighth of a turn is less than 1 on the one side, but more than 0.5 on the other.
		target->GetSteer().SetPosition(TVector3(30.0f, 0.0f, 30.0f));
		const float above = shooting.GetRangeScore(target);
		target->GetSteer().SetPosition(TVector3(30.0f, 0.0f, 10.0f));
		const float below = shooting.GetRangeScore(target);
		CHECK(std::min(above, below) == 0.0f);
		CHECK(std::max(above, below) == doctest::Approx(1.0f - TMath::PI / 4.0f));
	}

	TEST_CASE_FIXTURE(Fixture, "aims, shoots and hits")
	{
		shooting.SetPlayRecoilAnimation(true);
		shooting.CmdShootUnit(target, Shooting::WEAPON_NONE, static_cast<Shooting::ShootType>(2));
		CHECK(shooting.GetWeapon() == Shooting::WEAPON_SNIPER_RIFLE);
		CHECK(shooting.GetTarget() == target);
		// Quirk: it had no weapon before, so that it takes long to be ready.
		UpdateUntilShot(20);
		CHECK_FALSE(shooting.IsPlayingRecoilAnim());

		shooting.CmdShootUnit(target, Shooting::WEAPON_SNIPER_RIFLE, static_cast<Shooting::ShootType>(2));
		const int steps = UpdateUntilShot(20);
		CHECK(steps >= 10); // 8 to load, and at least one each to aim and to shoot
		CHECK(steps <= 12);
		CHECK(HasSound(0x2E3));
		CHECK_FALSE(shooting.IsTargetShot()); // until the recoil is over
		for (int i = 0; i < 4; ++i)
			shooting.Imp_UpdateControl(0.25f);
		CHECK(shooting.IsPlayingRecoilAnim());
		shooting.Imp_UpdateControl(0.25f);
		CHECK_FALSE(shooting.IsPlayingRecoilAnim());
		CHECK(shooting.IsTargetShot());
		shooting.ResetTargetShot();
		CHECK_FALSE(shooting.IsTargetShot());
		CHECK_FALSE(shooting.HasTarget());
	}

	TEST_CASE_FIXTURE(Fixture, "misses, and tries again")
	{
		SetConstants(0.0f);
		shooting.SetWeapon(Shooting::WEAPON_SNIPER_RIFLE);
		shooting.CmdShootUnit(target, Shooting::WEAPON_SNIPER_RIFLE, static_cast<Shooting::ShootType>(2));
		for (int shot = 0; shot < 2; ++shot)
		{
			UpdateUntilShot(20);
			REQUIRE(shooting.IsPlayingRecoilAnim());
			for (int i = 0; i < 5; ++i)
				shooting.Imp_UpdateControl(0.25f);
			CHECK_FALSE(shooting.IsPlayingRecoilAnim());
			CHECK_FALSE(shooting.IsTargetShot());
		}
	}

	TEST_CASE_FIXTURE(Fixture, "a target that is gone counts as shot")
	{
		shooting.CmdShootUnit(target, Shooting::WEAPON_SNIPER_RIFLE, Shooting::SHOOT_HURT);
		manager->DestroyAllUnits();
		target = nullptr;
		CHECK_FALSE(shooting.HasTarget());
		shooting.Imp_UpdateControl(1.0f); // the shooter is gone too
		CHECK_FALSE(shooting.IsTargetShot());
		shooter = Create(TVector3(20.0f, 0.0f, 20.0f));
		shooting.SetWeaponOwner(*shooter);
		shooting.Imp_UpdateControl(1.0f);
		CHECK(shooting.IsTargetShot());
	}

	TEST_CASE("the weapons' sounds")
	{
		CHECK(Shooting::GetFireRoundSound(Shooting::WEAPON_HUNTING_RIFLE) == 0x2E3);
		CHECK(Shooting::GetFireRoundSound(Shooting::WEAPON_TRANQUILISER) == 0x2E6);
		CHECK(Shooting::GetFireRoundSound(Shooting::WEAPON_TAZER) == ASound::SFX_NONE);
		CHECK(Shooting::GetEmptyChamberSound(Shooting::WEAPON_SNIPER_RIFLE) == 0x2E5);
		CHECK(Shooting::GetReloadClipSound(Shooting::WEAPON_MISSILE) == ASound::SFX_NONE);
		CHECK(Shooting::GetLoadRoundSound(Shooting::WEAPON_TRANQUILISER) == 0x2E4);
	}

	TEST_CASE_FIXTURE(Fixture, "saves and loads")
	{
		shooting.SetWeapon(Shooting::WEAPON_SNIPER_RIFLE);
		shooting.CmdShootUnit(target, Shooting::WEAPON_SNIPER_RIFLE, Shooting::SHOOT_SUBDUE);
		AShootingUnitComponent other;
		const std::string text = jpog::test::CheckSaved<AUnitComponent>(shooting, other);
		CHECK(text.find("ShootDistMax = 50f;") != std::string::npos);
		CHECK(text.find("ShootType = 1;") != std::string::npos);
		other.PostDeserialiseLink();
		CHECK(other.GetWeapon() == Shooting::WEAPON_SNIPER_RIFLE);
		other.SetWeapon(Shooting::WEAPON_NONE); // while there are models
	}

	TEST_CASE_FIXTURE(Fixture, "loads and saves the original's")
	{
		std::unique_ptr<AUnitComponent> component;
		const int count = jpog::test::CheckOriginalSaves(
		    "AShootingUnitComponent",
		    [&](ASaveData& data)
		    {
			    component = std::make_unique<AShootingUnitComponent>();
			    CHECK(component->Deserialise(data));
		    },
		    [&](ASaveData& data) { CHECK(component->Serialise(data)); },
		    "^\\t*(UnitPtr|TargetInvalid) = "); // the units aren't there, and the original never sets the other one
		CHECK((count == 11 || !std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data")));
	}
}
