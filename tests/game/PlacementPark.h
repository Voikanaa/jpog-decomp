#pragma once

// A park of 128x128 with cells of 8x8, in which the player puts things at the place that they point at.

#include "game/ABuildingAnimationSystem.h"
#include "game/APlayerInfo.h"
#include "game/ATarget.h"
#include "game/ScrollingFixture.h"
#include "game/TestGameKernel.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

#include <fstream>
#include <string>

namespace jpog::test
{

struct PlacementPark : ScrollingFixture
{
	explicit PlacementPark(const char* folderName) : ScrollingFixture(folderName)
	{
		g_pTarget = &target;
		ParkManagerAccess::SetBuildingAnimSys(&animations);
		park.player.SetInitialMoney(1000);
	}
	~PlacementPark()
	{
		while (&m_oStates->GetCurrentGameState() != m_pState)
			m_oStates->GetCurrentGameState().RemoveSelf();
		ParkManagerAccess::SetBuildingAnimSys(nullptr);
		g_pTarget = nullptr;
	}

	void Write(const char* name, int sizeX, int sizeY, int cost, const std::string& building,
	           const std::string& more = "")
	{
		WriteUnit(folder, (std::string(name) + ".ini").c_str(),
		          "Unit { TClass = AnimatedBuilding; FootprintX = " + std::to_string(sizeX) +
		              "; FootprintY = " + std::to_string(sizeY) + "; }\nTraits { BuildCost = " + std::to_string(cost) +
		              ".0; }\nAnimations { Model = tower; }\nFlags { UnitFlags = 8192; }\nBuilding { " + building +
		              " }\n" + more);
	}
	template <class State> State& Start(State* state)
	{
		m_oStates->TransferControl(state);
		return *state;
	}
	bool IsCurrent(ARootState& state) { return &m_oStates->GetCurrentGameState() == &state; }
	void Point(ARootState& state, float x, float z)
	{
		target.SetTargetPoint(Toshi::TVector3(x, 0.0f, z));
		jpog::test::DrawPicture(0.0f);
		state.OnUpdate(1.0f); // longer than all waiting times but that of the message
	}
	bool Do(ARootState& state, AGUICommands::eSimJPCommandEnum command)
	{
		return state.ProcessCommand(command, nullptr);
	}
	static void LoadTexts(const TemporaryFolder& folder)
	{
		std::ofstream(folder.Get() / "locales.txt", std::ios::binary) << "English \"english.txt\";\n";
		std::ofstream file(folder.Get() / "english.txt", std::ios::binary);
		file << "\xFF\xFE";
		for (const char letter : std::string("5120 \"rotate\";\n5131 \"safari\";\n5219 \"money\";\n5222 \"far\";\n"
		                                     "5223 \"obstructed\";\n"))
			file << letter << '\0';
		file.close();
		Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
		REQUIRE(locale->LoadInfo("local:locales.txt"));
		locale->ChangeLocale("English");
	}
	static std::string GetHint(ARootState& state)
	{
		return Toshi::TCString(state.GetHUDState().GetHintMessage().GetLocalisedString()).GetString(0);
	}
	static int CountUnits(AUnitManager& units)
	{
		unsigned int count = 0;
		units.VicinityHashCompare(Toshi::TVector3(64.0f, 0.0f, 64.0f), 200.0f, count, false, 50, true, nullptr);
		return static_cast<int>(count);
	}

	ATarget target;
	ABuildingAnimationSystem animations;
};

} // namespace jpog::test
