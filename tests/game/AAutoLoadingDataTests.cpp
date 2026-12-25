#include "game/AAutoLoadingData.h"
#include "game/AMoviePlayer.h"
#include "game/AParamNamedType.h"
#include "game/BuildingFixture.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TPCString;

namespace
{

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

class Variable : public AParamNamedType
{
public:
	Variable(const char* name, const AParam& defaultValue) : AParamNamedType(Name(name), defaultValue) {}

	AParamNamedType* Clone() const override { return new Variable(*this); }
	bool IsReal() const override { return true; }
	int GetIndex() const override { return m_iIndex; }
	void SetIndex(int index) override { m_iIndex = index; }

private:
	int m_iIndex = 0;
};

enum : int
{
	SPEED,
	SEATS,
	DRIVER,
	TITLE,
	IS_FAST,
	VARIABLE_COUNT
};

class CarData : public AAutoLoadingData
{
public:
	explicit CarData(LoadType loadType) : m_eLoadType(loadType)
	{
		m_oTypes.Initialise(VARIABLE_COUNT);
		m_oTypes.AddReal(SPEED, new Variable("Speed", AParam(2.5f)));
		m_oTypes.AddReal(SEATS, new Variable("Seats", AParam(4)));
		m_oTypes.AddReal(DRIVER, new Variable("Driver", AParam(Name("Nobody"))));
		m_oTypes.AddReal(TITLE, new Variable("Title", AParam(Toshi::TLString())));
		m_oTypes.AddReal(IS_FAST, new Variable("IsFast", AParam(false)));
	}

	using AAutoLoadingData::FindVariableType;
	using AAutoLoadingData::GetParam;
	using AAutoLoadingData::LoadFromIni;
	using AAutoLoadingData::SetParam;
	void SetSpeed(float speed) { SetVariable(SPEED, speed); }
	void SetSeats(int seats) { SetVariable(SEATS, seats); }

	int m_iInitialised = 0;

protected:
	void Imp_Initialise(const AUnit&) override { ++m_iInitialised; }
	const AParamNamedTypeArray* GetVariableTypeArray() const override { return &m_oTypes; }
	AParamNamedTypeArray* GetVariableTypeArray() override { return &m_oTypes; }
	LoadType GetLoadType() const override { return m_eLoadType; }

private:
	AParamNamedTypeArray m_oTypes;
	LoadType m_eLoadType;
};

struct CarPark : jpog::test::BuildingFixture
{
	CarPark()
	    : BuildingFixture("jpog_auto_loading"),
	      car(&CreateBuilding(
	          "UnitSpecific { Speed = 30.5; Seats = 6; Driver = Ellie; Title = \"A car\"; IsFast = 1; }\n"))
	{
	}

	const AUnit* car;
};

} // namespace

TEST_SUITE("AAutoLoadingData")
{
	TEST_CASE_FIXTURE(CarPark, "variables from a unit's file")
	{
		CarData data(AAutoLoadingData::LOAD_FROM_FILE);
		data.Initialise(*car);
		CHECK(data.GetVariableAsFloat(SPEED) == 30.5f);
		CHECK(data.GetVariableAsInt(SPEED) == 30);
		CHECK(data.GetVariableAsInt(SEATS) == 6);
		CHECK(data.GetVariableAsFloat(SEATS) == 6.0f);
		CHECK(data.GetParam(DRIVER).GetTPCString() == Name("Ellie"));
		const Toshi::TCString title(data.GetParam(TITLE).GetTLString().GetLocalisedString());
		CHECK(std::string(title.GetString(0)) == "A car");
		CHECK_FALSE(data.GetParam(IS_FAST).GetBool()); // other types keep their default

		data.SetSeats(2);
		data.SetSpeed(1.5f);
		data.Initialise(*car); // only once
		CHECK(data.m_iInitialised == 1);
		CHECK(data.GetVariableAsInt(SEATS) == 2);
		CHECK(data.GetVariableAsFloat(SPEED) == 1.5f);
		data.SetParam(SPEED, AParam(3.0f));
		CHECK(data.SetParam(SPEED).GetFloat() == 3.0f);

		REQUIRE(data.FindVariableType(Name("Seats")) != nullptr);
		CHECK(data.FindVariableType(Name("Seats"))->GetIndex() == SEATS);
		CHECK(data.FindVariableType(Name("Wheels")) == nullptr);

		int seats = 1;
		CHECK(data.LoadFromIni(*car, "Seats", seats));
		CHECK(seats == 6);
		CHECK_FALSE(data.LoadFromIni(*car, "Wheels", seats));
		CHECK(seats == 6);
		float speed = 0.0f;
		CHECK(data.LoadFromIni(*car, "Speed", speed));
		CHECK(speed == 30.5f);
		Toshi::TPCString driver;
		CHECK(data.LoadFromIni(*car, "Driver", driver));
		CHECK(driver == Name("Ellie"));
	}

	TEST_CASE_FIXTURE(CarPark, "or only their defaults")
	{
		CarData data(AAutoLoadingData::LOAD_DEFAULTS);
		data.Initialise(*car);
		CHECK(data.GetVariableAsFloat(SPEED) == 2.5f);
		CHECK(data.GetVariableAsInt(SEATS) == 4);
		CHECK(data.GetParam(DRIVER).GetTPCString() == Name("Nobody"));
		AAutoLoadingData().Initialise(*car); // has none
	}
}

TEST_CASE("AMoviePlayer: the base of the players plays nothing")
{
	Toshi::AMoviePlayer player;
	char movie[] = "Intro";
	CHECK_FALSE(player.IsInitialized());
	player.InitializeMoviePlayer();
	CHECK(player.IsInitialized());
	CHECK_FALSE(player.StartMovie(movie, false, nullptr, false));
	CHECK_FALSE(player.IsMoviePlaying());
	player.PauseMovie(true);
	CHECK(player.IsPaused());
	player.SetFrameReady(true);
	CHECK(player.FrameReady());
	player.ShutdownMoviePlayer();
	CHECK_FALSE(player.IsInitialized());
}
