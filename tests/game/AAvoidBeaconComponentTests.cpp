// A building that keeps dinosaurs away. Expected values are worked out by hand.

#include "game/AAvoidBeaconComponent.h"
#include "game/JeepPark.h"
#include "game/SaveFixture.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

class ShyDinosaur : public TestDinosaur
{
public:
	TClass& GetClass() const override;
	using AActiveUnit::m_vMusterDirection;
	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_DEFINE_CLASS(ShyDinosaur, TestDinosaur)

struct Park : jpog::test::JeepPark
{
	Park()
	{
		AAvoidBeaconComponent::m_sClass.InitialiseStatic();
		AddConstants("AvoidanceBeaconEmitTime = 10; AvoidanceBeaconRechargeTime = 20; AvoidanceBeaconRadius = 30; ",
		             "");
		jpog::test::WriteUnit(folder, "beacon.ini",
		                      "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; }\n"
		                      "Traits { Health = 100; }\nAnimations { Model = raptor; }\n"
		                      "Building { Capacity = 0; NumComponents = 1; "
		                      "Component[0] { Type = AAvoidBeaconComponent; } }\n");
		beacon = Create("beacon", building);
	}

	AAvoidBeaconComponent* Create(const char* name, AUnitBuilding*& unit)
	{
		unit = static_cast<AUnitBuilding*>(
		    units->CreateUnit(name, TVector3(40.0f, 0.0f, 40.0f), TVector3(0.0f, 0.0f, 1.0f)));
		REQUIRE(unit != nullptr);
		auto* component = static_cast<AAvoidBeaconComponent*>(unit->GetComponent(AAvoidBeaconComponent::m_sClass));
		REQUIRE(component != nullptr);
		return component;
	}

	ShyDinosaur& CreateDinosaur(float x)
	{
		return static_cast<ShyDinosaur&>(DinosaurPark::Create("steg", TVector3(x, 0.0f, 40.0f)));
	}

	float GetPower() const
	{
		PPropertyValue value;
		beacon->GetPowerLeft(value);
		return value.GetFloat();
	}
	int GetState() const
	{
		PPropertyValue value;
		beacon->GetResponseState(value);
		return value.GetInteger();
	}

	AUnitBuilding* building;
	AAvoidBeaconComponent* beacon;
};

} // namespace

TEST_SUITE("AAvoidBeaconComponent")
{
	TEST_CASE("without dinosaurs it keeps its power")
	{
		Park park;
		CHECK(park.GetState() == 1);
		CHECK(park.GetPower() == 1.0f);
		for (int i = 0; i < 20; ++i)
			park.beacon->UpdateControl(1.0f);
		CHECK(park.GetPower() == 1.0f);
	}

	TEST_CASE("it sends dinosaurs away until its power is used")
	{
		Park park;
		ShyDinosaur& near = park.CreateDinosaur(50.0f);
		ShyDinosaur& far = park.CreateDinosaur(90.0f);
		park.beacon->UpdateControl(1.0f);
		CHECK_FALSE(near.HasMusterTarget()); // it looks every 3 seconds
		park.beacon->UpdateControl(2.0f);
		CHECK(near.HasMusterTarget());
		CHECK(near.m_vMusterDirection.x == doctest::Approx(1.0f));
		CHECK_FALSE(far.HasMusterTarget());
		CHECK(park.GetPower() == 1.0f);
		park.beacon->UpdateControl(1.0f);
		CHECK(park.GetPower() == doctest::Approx(0.9f));

		const PPropertyValue unused(0);
		park.beacon->ModifyResponseState(unused);
		CHECK(park.GetState() == 0);
		CHECK(park.GetPower() == doctest::Approx(0.9f)); // it recharges now
		park.beacon->UpdateControl(1.0f);
		CHECK(park.GetPower() == doctest::Approx(0.95f));
		park.beacon->ModifyResponseState(unused);
		CHECK(park.GetState() == 1);
		CHECK(park.GetPower() == doctest::Approx(0.95f));

		park.beacon->UpdateControl(3.0f); // plays again
		park.beacon->UpdateControl(10.0f);
		CHECK(park.GetPower() == 0.0f);
		park.beacon->UpdateControl(5.0f);
		CHECK(park.GetPower() == 0.25f);
		park.beacon->SetInstantRecharge(true);
		park.beacon->UpdateControl(0.1f);
		CHECK(park.GetPower() == 1.0f);
	}

	TEST_CASE("damage")
	{
		Park park;
		bool isVisible = false;
		bool isEnabled = false;
		park.beacon->CanChangeResponseState(isVisible, isEnabled);
		CHECK(isVisible);
		CHECK(isEnabled);
		park.beacon->SetDamageLevel(0.39f);
		CHECK(park.beacon->IsDamaged());
		CHECK(park.GetState() == 0);
		park.beacon->CanChangeResponseState(isVisible, isEnabled);
		CHECK_FALSE(isVisible);
		CHECK_FALSE(isEnabled);
		park.beacon->UpdateControl(1.0f); // the building is fine
		CHECK_FALSE(park.beacon->IsDamaged());
		CHECK(park.GetState() == 0); // but it is off
	}

	TEST_CASE("saving")
	{
		Park park;
		park.beacon->SetInstantRecharge(true);
		park.beacon->UpdateControl(1.0f);
		AUnitBuilding* building;
		AAvoidBeaconComponent* other = park.Create("beacon", building);
		const std::string text = jpog::test::CheckSaved(*park.beacon, *other);
		CHECK(text.find("m_eEmitState = 1") != std::string::npos);
	}
}
