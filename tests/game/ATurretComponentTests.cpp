// A building with a gun. Expected values are worked out by hand.

#include "game/AParticleSystem.h"
#include "game/ATarget.h"
#include "game/ATurretComponent.h"
#include "game/FrameTime.h"
#include "game/GameKernel.h"
#include "game/SaveFixture.h"
#include "game/SecurityPark.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <cmath>
#include <doctest/doctest.h>
#include <string>

using jpog::test::g_aChannels;
using jpog::test::SecurityPark;
using Toshi::TClass;
using Toshi::TInputInterface;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

// Counts its shells, as there is no particle system here.
class TestTurret : public ATurretComponent
{
public:
	TClass& GetClass() const override;
	static TClass m_sClass;

	using ATurretComponent::AlignTurret;
	using ATurretComponent::Deserialise;
	using ATurretComponent::FireGun;
	using ATurretComponent::HideMuzzleFlashs;
	using ATurretComponent::Imp_UpdateControl;
	using ATurretComponent::m_apMuzzleFlashes;
	using ATurretComponent::m_fAnimationPlayTime;
	using ATurretComponent::m_fFireFrameDelta;
	using ATurretComponent::m_fPitch;
	using ATurretComponent::m_fYaw;
	using ATurretComponent::m_iTargetState;
	using ATurretComponent::m_iTurretState;
	using ATurretComponent::m_vInitialFacing;
	using ATurretComponent::Serialise;
	enum
	{
		SUBMERGED = TURRET_SUBMERGED,
		EMERGING = TURRET_EMERGING,
		IDLE = TURRET_IDLE,
		TARGETTING = TURRET_TARGETTING,
		FIRING = TURRET_FIRING,
		SUBMERGING = TURRET_SUBMERGING,
		TURNING_BACK = TURRET_TURNING_BACK
	};
	enum
	{
		NONE = TARGET_NONE,
		CARNIVORES = TARGET_CARNIVORES,
		HERBIVORES = TARGET_HERBIVORES,
		ALL = TARGET_ALL
	};

	int m_iShells = 0;

protected:
	void EjectShell() override { ++m_iShells; }

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_DEFINE_CLASS(TestTurret, ATurretComponent)

namespace
{

constexpr int SOUND_EMPTY = 0x2E5;
constexpr int SOUND_ECHO = 0x2EF;

// It looks along x.
struct Fixture : SecurityPark
{
	Fixture() : SecurityPark("TestTurret", "LocatorName = D; FireFrameDelta = 2; GunDamage = 0.25; ")
	{
		CreateTower();
		turret = static_cast<TestTurret*>(building->GetComponent(TestTurret::m_sClass));
		REQUIRE(turret != nullptr);
		if (turret->GetCameraUnit() == nullptr)
			turret->OnPostCreate();
		turret->m_vInitialFacing.Set(1.0f, 0.0f);
		jpog::test::g_pTarget = &target;
		g_aChannels.clear();
	}
	~Fixture()
	{
		jpog::test::g_pTarget = nullptr;
		jpog::test::SetFrameTime(*jpog::GetGameKernel()->GetScheduler(), 0.0f);
	}

	// Until it is in this state; says how many steps of 0.25 seconds that takes.
	int UpdateUntil(int state)
	{
		int steps = 0;
		for (; turret->m_iTurretState != state && steps < 200; ++steps)
			turret->Imp_UpdateControl(0.25f);
		return steps;
	}
	int CountSounds(int sound)
	{
		int count = 0;
		for (const auto& [channel, playing] : g_aChannels)
			count += playing.sound == sound ? 1 : 0;
		return count;
	}

	TestTurret* turret;
	ATarget target;
};

} // namespace

TEST_SUITE("ATurretComponent")
{
	TEST_CASE_FIXTURE(Fixture, "comes out, shoots and goes back")
	{
		TestDinosaur& raptor = Create("raptor", TVector3(64.0f, 0.0f, 74.0f));
		CHECK(turret->m_iTurretState == TestTurret::SUBMERGED);
		CHECK(UpdateUntil(TestTurret::EMERGING) == 13);   // more than 3 seconds
		CHECK(UpdateUntil(TestTurret::TARGETTING) == 18); // more than 4, and the next update
		const float health = raptor.GetVar(AActiveUnit::VAR_HEALTH);
		CHECK(UpdateUntil(TestTurret::FIRING) < 20);
		CHECK(turret->GetFacing2D().y > 0.95f);
		CHECK(turret->GetFacing().z == turret->GetFacing2D().y);
		for (int i = 0; i < 20 && turret->m_iShells == 0; ++i)
			turret->Imp_UpdateControl(0.25f);
		CHECK(turret->m_iShells == 1);
		CHECK(raptor.GetVar(AActiveUnit::VAR_HEALTH) < health);
		CHECK_FALSE(turret->CanControlGun());

		raptor.SetVar(AActiveUnit::VAR_HEALTH, 0.0f);
		turret->Imp_UpdateControl(0.25f);
		CHECK(turret->m_iTurretState == TestTurret::IDLE);
		turret->Imp_UpdateControl(0.25f);
		CHECK(turret->m_iTurretState == TestTurret::TURNING_BACK);
		CHECK(UpdateUntil(TestTurret::SUBMERGING) < 20);
		CHECK(turret->GetFacing2D().x > 0.95f);
		CHECK(UpdateUntil(TestTurret::SUBMERGED) == 18);
		CHECK(turret->CanControlGun());
		BreakTower();
		CHECK_FALSE(turret->CanControlGun());
	}

	TEST_CASE_FIXTURE(Fixture, "shoots only at the dinosaurs that it is told to")
	{
		Create("steg", TVector3(64.0f, 0.0f, 74.0f));
		const PPropertyValue next(1);
		const PPropertyValue previous(-1);
		const auto wait = [&]
		{
			for (int i = 0; i < 20 && turret->m_iTurretState == TestTurret::SUBMERGED; ++i)
				turret->Imp_UpdateControl(0.25f);
			return turret->m_iTurretState;
		};
		CHECK(turret->m_iTargetState == TestTurret::CARNIVORES);
		CHECK(wait() == TestTurret::SUBMERGED);
		turret->ModifyTargetState(previous);
		CHECK(turret->m_iTargetState == TestTurret::NONE);
		CHECK(wait() == TestTurret::SUBMERGED);
		turret->ModifyTargetState(previous);
		CHECK(turret->m_iTargetState == TestTurret::ALL);
		turret->ModifyTargetState(next);
		CHECK(turret->m_iTargetState == TestTurret::NONE);
		turret->ModifyTargetState(next);
		turret->ModifyTargetState(next);
		PPropertyValue value;
		turret->GetTargetState(value);
		CHECK(value.GetInteger() == TestTurret::HERBIVORES);
		CHECK(wait() == TestTurret::EMERGING);
		UpdateUntil(TestTurret::FIRING);
		turret->ModifyTargetState(next);
		CHECK(turret->m_iTurretState == TestTurret::IDLE); // looks for another one
	}

	TEST_CASE_FIXTURE(Fixture, "the player raises and turns it")
	{
		jpog::test::SetFrameTime(*jpog::GetGameKernel()->GetScheduler(), 0.25f);
		turret->SetState_UserControlled();
		CHECK(turret->GetBulletsLeft() == 2.0f);
		CHECK_FALSE(turret->LowerTurret());
		turret->TurnTurret(1.0f);
		CHECK(turret->m_fYaw == 0.0f); // not yet
		CHECK(turret->RaiseTurret());
		CHECK_FALSE(turret->RaiseTurret());
		UpdateUntil(TestTurret::IDLE);
		CHECK(turret->m_fYaw == 0.02f);
		turret->TurnTurret(1.0f);
		CHECK(turret->m_fYaw == doctest::Approx(0.27f));
		turret->PitchTurret(-1.0f);
		CHECK(turret->m_fPitch == doctest::Approx(0.125f));
		turret->PitchTurret(-1.0f);
		CHECK(turret->m_fPitch == doctest::Approx(0.15f * TMath::HALF_PI)); // no further
		turret->AlignTurret();
		CHECK(std::atan2(turret->GetFacing2D().y, turret->GetFacing2D().x) == doctest::Approx(-0.27f));
		CHECK(turret->LowerTurret());
		UpdateUntil(TestTurret::SUBMERGED);
		turret->SetState_AutoControlled();
		CHECK(turret->m_fPitch == 0.0f);
		turret->StopServoMotorSounds();
	}

	TEST_CASE_FIXTURE(Fixture, "the player shoots until the magazine is empty")
	{
		turret->SetState_UserControlled();
		turret->RaiseTurret();
		UpdateUntil(TestTurret::IDLE);
		const auto fire = [&] { return turret->FireTurret(TInputInterface::EVENT_BUTTON_DOWN); };
		CHECK(fire());
		turret->Imp_UpdateControl(0.05f);
		CHECK(turret->m_iShells == 1);
		CHECK(turret->GetBulletsLeft() == 1.0f);
		CHECK_FALSE(CountSounds(SOUND_ECHO) > 0);
		turret->Imp_UpdateControl(0.25f);
		CHECK(turret->m_iShells == 1); // not without another click
		CHECK(fire());
		turret->Imp_UpdateControl(0.25f);
		CHECK(turret->m_iShells == 2);
		CHECK(turret->GetBulletsLeft() == 0.0f);
		CHECK_FALSE(fire());
		CHECK(CountSounds(SOUND_EMPTY) == 1);
		CHECK_FALSE(turret->FireTurret(TInputInterface::EVENT_BUTTON_REPEAT));
		CHECK(CountSounds(SOUND_EMPTY) == 1);
		CHECK(UpdateUntil(TestTurret::IDLE) < 5);
		CHECK(CountSounds(SOUND_ECHO) == 1);

		for (int i = 0; i < 40 && turret->GetBulletsLeft() == 0.0f; ++i)
			turret->Imp_UpdateControl(0.25f);
		CHECK(turret->GetBulletsLeft() == 0.125f); // a quarter of the magazine per second
		for (int i = 0; i < 20; ++i)
			turret->Imp_UpdateControl(0.25f);
		CHECK(turret->GetBulletsLeft() == 2.0f);
	}

	TEST_CASE_FIXTURE(Fixture, "both barrels flash at every other shot")
	{
		const auto isVisible = [&](int barrel)
		{
			auto* flash = static_cast<AVisibleUnit*>(AUnit::GetUnitFromProxy(turret->m_apMuzzleFlashes[barrel]));
			return flash->GetAnimatableObject()->IsVisible();
		};
		CHECK_FALSE(isVisible(0));
		turret->FireGun();
		CHECK_FALSE(isVisible(0));
		turret->FireGun();
		CHECK(isVisible(0));
		CHECK(isVisible(1));
		turret->HideMuzzleFlashs(false);
		CHECK_FALSE(isVisible(0));
		CHECK_FALSE(isVisible(1));
	}

	TEST_CASE_FIXTURE(Fixture, "saves and loads")
	{
		turret->ModifyTargetState(PPropertyValue(1));
		turret->RaiseTurret();
		turret->Imp_UpdateControl(1.0f);
		const std::string text = jpog::test::SaveText(folder, [&](ASaveData& data) { CHECK(turret->Serialise(data)); });
		CHECK(text.find("m_iTurretState = 1;") != std::string::npos);
		CHECK(text.find("m_iTargetState = 2;") != std::string::npos);
		TestTurret other;
		jpog::test::LoadText(folder, [&](ASaveData& data) { CHECK(other.Deserialise(data)); });
		CHECK(other.m_iTurretState == TestTurret::EMERGING);
		CHECK(other.m_iTargetState == TestTurret::HERBIVORES);
		CHECK(other.m_fAnimationPlayTime == 1.0f);
		CHECK(other.m_fFireFrameDelta == 2.0f);
	}
}
