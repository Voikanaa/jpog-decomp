// The parts of the HUD that only the small games have. Expected values are worked out by hand.

#include "game/ACamera.h"
#include "game/AGUISystem.h"
#include "game/AMiniGameStatsHudElement.h"
#include "game/ARadarHudElement.h"
#include "game/AScoreHudElement.h"
#include "game/AUnitSelectionHudElement.h"
#include "game/AUnitTraits.h"
#include "game/CameraFixture.h"
#include "game/GameKernel.h"
#include "game/ParkGui.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/kernel/math/TMath.h"

#include <cstdio>
#include <doctest/doctest.h>
#include <string>

using jpog::test::GuiSystem;
using jpog::test::Name;
using Target = ARadarHudElement::Target;
using Toshi::TGUIColour;
using Toshi::TGUIWidget;
using Toshi::TVector3;

namespace
{

constexpr auto MINI_GAME = static_cast<AGUIGameHUD::HUDComponents>(0x20000);
constexpr auto SELECTION = static_cast<AGUIGameHUD::HUDComponents>(8);

std::string Picture(const char* name, int width, int height)
{
	return std::string(name) + "\tPictures\t0\t0\t" + std::to_string(width) + "\t" + std::to_string(height) +
	       "\t0\tfalse\tfalse\tfalse;\n";
}

std::string GetPictures()
{
	std::string text = "[texturesections]\n" + Picture("blob_red", 8, 8) + Picture("blob_blue", 8, 8) +
	                   Picture("dart", 8, 8) + Picture("radar_north", 6, 6) + Picture("radar_plus_small", 10, 6) +
	                   Picture("radar_square_big", 20, 20);
	for (const char* name : {"radar_sel_corner1", "radar_sel_corner2", "radar_sel_corner3", "radar_sel_corner4"})
		text += Picture(name, 4, 3);
	for (const char* name : {"UnitSelBracket_tl", "UnitSelBracket_tr", "UnitSelBracket_bl", "UnitSelBracket_br"})
		text += Picture(name, 16, 8);
	return text + "\n[font]\ntype = TGUIFont;\nname = Jungle14;\nheight = 12;\nspacing = 1;\n\n";
}

std::string GetDialogs()
{
	const auto widget = [](const char* name) { return GuiSystem::Widget("PGUIDialog", name, "Label"); };
	std::string text = GetPictures() + GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog("ScoreHUD") +
	                   widget("Score") + GuiSystem::Dialog("RadarHUD") + widget("PreRadarImg") + widget("Radar") +
	                   widget("PostRadarImg") + GuiSystem::Dialog("MiniGameStatsHUD");
	for (const char* name :
	     {"FuelIcon", "HealthIcon", "TargetPanel", "TargetCountIcon", "TargetCount", "VisitorPanel", "VisitorCountIcon",
	      "VisitorCount", "ItemCountPanel", "ItemCountIcon", "ItemCount", "ItemMaxCount"})
		text += widget(name);
	return text + GuiSystem::Widget("PGUISliderBar", "FuelSlider", "Slider") +
	       GuiSystem::Widget("PGUISliderBar", "HealthSlider", "Slider");
}

struct Fixture : jpog::test::ParkGui<jpog::test::CameraManagerFixture>
{
	Fixture() : ParkGui(GetDialogs(), {}, "jpog_mini_game_hud") { REQUIRE(m_oGui.m_oLastError == ""); }

	template <class Element> static void Show(Element& element, AGUIGameHUD::HUDComponents components)
	{
		REQUIRE(element.Init());
		element.SetHudVisibility(components);
		element.SetVisible(true);
	}
	static TGUIWidget& Child(const AWidgetHudElement& element, const char* name)
	{
		TGUIWidget* child = element.GetWidget()->FindNamedChild(Name(name));
		REQUIRE(child != nullptr);
		return *child;
	}
	static std::string TextOf(const AWidgetHudElement& element, const char* name)
	{
		return GuiSystem::GetText(Child(element, name));
	}
	const Toshi::TObject* FindPicture(const char* name) const
	{
		return m_oGui.m_pInterface->FindTextureSection(Name(name));
	}
};

struct RadarFixture : Fixture
{
	RadarFixture()
	{
		Show(radar, MINI_GAME);
		TGUIWidget& widget = Child(radar, "Radar");
		widget.SetSize(100, 60);
		radar.SetPosition(10, 20);
		radar.SetViewer(TVector3(100.0f, 5.0f, 200.0f), TVector3(3.0f, 1.0f, 0.0f), 50.0f); // looks along x
	}

	bool Paints(const std::string& line)
	{
		const std::string log = m_oGui.Paint(0.0f);
		const bool isThere = log.find(" " + line) != std::string::npos;
		if (!isThere)
			MESSAGE(log);
		return isThere;
	}
	static void NextFrame() { GetScheduler().Update(); }

	ARadarHudElement radar;
};

struct SelectionFixture : Fixture
{
	SelectionFixture()
	{
		jpog::test::WriteUnit(folder, "jeep.ini",
		                      "Unit { TClass = TestUnit; } Traits { " +
		                          std::string(AUnitTraits::GetTraitString(TRAIT_COLLISION_RADIUS)) + " = 5; }\n");
		unit = manager->CreateUnit("jeep", TVector3(30.0f, 20.0f, 60.0f), TVector3(1.0f, 0.0f, 0.0f));
		REQUIRE(unit != nullptr);
		Show(element, SELECTION);
	}
	// Each line of a bracket, without the time.
	std::string Paint()
	{
		const std::string log = m_oGui.Paint(0.0f);
		std::string lines;
		for (size_t start = log.find(" picture UnitSel"); start != std::string::npos;
		     start = log.find(" picture UnitSel", start + 1))
			lines += log.substr(start + 23, log.find(" at ", start) - start - 23) + "|";
		return lines;
	}

	AUnitSelectionHudElement element;
	AUnit* unit;
};

} // namespace

TEST_SUITE("the HUD of the small games")
{
	TEST_CASE_FIXTURE(Fixture, "the score")
	{
		AScoreHudElement element;
		Show(element, MINI_GAME);
		CHECK(element.IsShown());
		CHECK(TextOf(element, "Score") == "");
		CHECK(element.GetWidget()->GetXPos() == 640 - AGUISystem::SCREEN_MARGIN_RIGHT - element.GetWidth());
		element.SetScore(-120);
		CHECK(TextOf(element, "Score") == "-120");
		element.SetHudVisibility(SELECTION);
		CHECK_FALSE(element.IsShown());
	}

	TEST_CASE_FIXTURE(Fixture, "parts of the stats can be hidden")
	{
		AMiniGameStatsHudElement element;
		Show(element, MINI_GAME);
		const TGUIWidget& panel = Child(element, "TargetPanel");
		CHECK_FALSE(panel.IsState(TGUIWidget::STATE_VISIBLE));
		CHECK(panel.GetPlaceMode() == TGUIWidget::PLACE_FIXED);
		element.ShowTargets(true);
		CHECK(panel.IsState(TGUIWidget::STATE_VISIBLE));
		CHECK(panel.GetPlaceMode() == TGUIWidget::PLACE_MANAGED);
		element.SetNumTargets(7);
		CHECK(TextOf(element, "TargetCount") == "7");

		element.ShowVisitors(true);
		element.SetNumVisitors(12);
		CHECK(Child(element, "VisitorPanel").IsState(TGUIWidget::STATE_VISIBLE));
		CHECK(TextOf(element, "VisitorCount") == "12");

		element.ShowItems(true);
		element.SetItems(m_oGui.m_pInterface->FindTextureSection(Name("dart")), 3, 20);
		CHECK(Child(element, "ItemCountPanel").IsState(TGUIWidget::STATE_VISIBLE));
		CHECK(Child(element, "ItemCountIcon").GetParameter(0).GetTObject() == FindPicture("dart"));
		CHECK(TextOf(element, "ItemCount") == "3");
		CHECK(TextOf(element, "ItemMaxCount") == "20");

		element.ShowHealth(true);
		element.SetHealth(0.25f);
		CHECK(static_cast<PGUISliderBar&>(Child(element, "HealthSlider")).GetCurrentValue() == 0.25f);
		element.ShowHealth(false);
		CHECK_FALSE(Child(element, "HealthSlider").IsState(TGUIWidget::STATE_VISIBLE));
		element.Update(0.1f);
	}

	TEST_CASE_FIXTURE(Fixture, "the bar blinks when there is little fuel")
	{
		AMiniGameStatsHudElement element;
		Show(element, MINI_GAME);
		element.ShowFuel(true);
		element.SetLowFuelLevel(0.25f);
		const auto& slider = static_cast<PGUISliderBar&>(Child(element, "FuelSlider"));
		const auto isRed = [&]
		{
			const Toshi::TObject* picture = slider.GetParameter(0).GetTObject();
			CHECK((picture == FindPicture("blob_red") || picture == FindPicture("blob_blue")));
			return picture == FindPicture("blob_red");
		};
		const auto getLevel = [&](float fuel, float capacity)
		{
			element.SetFuel(fuel, capacity);
			return slider.GetCurrentValue();
		};
		CHECK(getLevel(30.0f, 60.0f) == 0.5f);
		CHECK(getLevel(90.0f, 60.0f) == 1.0f);
		CHECK(getLevel(5.0f, -1.0f) == 1.0f);
		element.Update(1.0f);
		CHECK_FALSE(isRed());

		CHECK(getLevel(15.0f, 60.0f) == 0.25f);
		CHECK_FALSE(isRed());
		element.Update(0.1f);
		CHECK_FALSE(isRed());
		element.Update(0.1f);
		CHECK(isRed());
		element.Update(0.2f);
		CHECK_FALSE(isRed());
		element.Update(0.2f);
		CHECK(isRed());
		CHECK(getLevel(5.0f, 0.0f) == 0.0f);
		CHECK(isRed());
		getLevel(16.0f, 60.0f);
		CHECK_FALSE(isRed());
	}

	TEST_CASE_FIXTURE(RadarFixture, "what is ahead is above the middle of the radar")
	{
		CHECK(Paints("fill 50 20 51 41 99ffffff"));
		CHECK(Paints("fill 40 30 61 31 99ffffff"));
		// A pixel is 50 / 30 long; the fractions are cut off.
		const TGUIColour red(1.0f, 0.0f, 0.0f, 1.0f);
		Target* target = radar.AddTarget(5, TVector3(125.0f, 90.0f, 200.0f), Target::SYMBOL_PLUS_SMALL, red);
		REQUIRE(target != nullptr);
		CHECK(Paints("picture radar_plus_small ffff0000 45 11 10 6 1 1 "));
		// On the right, and the same target
		CHECK(radar.AddTarget(5, TVector3(100.0f, 90.0f, 175.0f), Target::SYMBOL_PLUS_SMALL, red) == target);
		CHECK(Paints("picture radar_plus_small ffff0000 60 27 10 6 1 1 "));
		// Behind, outside of the range
		radar.AddTarget(5, TVector3(-900.0f, 0.0f, 200.0f), Target::SYMBOL_SQUARE_BIG, red);
		CHECK(Paints("picture radar_square_big ffff0000 40 50 20 20 1 1 "));
		// North is always there, and here on the left. What is between the other two widgets turns.
		CHECK(Paints("picture radar_north ffffffff 16 27 6 6 1 1 "));
		char rotation[60];
		std::snprintf(rotation, sizeof rotation, "rotation %a around 50 30\n",
		              static_cast<double>(-Toshi::TMath::HALF_PI));
		CHECK(Paints(rotation));
	}

	TEST_CASE_FIXTURE(RadarFixture, "targets blink and have corners")
	{
		TGUIColour colour;
		colour.m_uiAlpha = 200;
		Target* target = radar.AddTarget(5, TVector3(100.0f, 0.0f, 200.0f), Target::SYMBOL_PLUS_SMALL, colour);
		target->SetFlags(Target::FLAG_BLINKING);
		CHECK(Paints("picture radar_plus_small e0ffffff 45 27 10 6 1 1 ")); // 0.55 * 200 + 0.45 * 255
		target->m_fAge = 0.5f;
		CHECK(Paints("picture radar_plus_small 72ffffff 45 27 10 6 1 1 "));
		target->ClearFlags(Target::FLAG_BLINKING);
		target->SetFlags(Target::FLAG_SELECTED);
		target->m_fAge = 0.25f; // 7 pixels away
		CHECK(Paints("picture radar_plus_small c8ffffff 45 27 10 6 1 1 "));
		CHECK(Paints("picture radar_sel_corner1 ff333333 38 20 4 3 1 1 "));
		CHECK(Paints("picture radar_sel_corner2 ff333333 58 20 4 3 1 1 "));
		CHECK(Paints("picture radar_sel_corner3 ff333333 38 37 4 3 1 1 "));
		CHECK(Paints("picture radar_sel_corner4 ff333333 58 37 4 3 1 1 "));
	}

	TEST_CASE_FIXTURE(RadarFixture, "targets that aren't added again go away")
	{
		const TVector3 place(100.0f, 0.0f, 200.0f);
		radar.AddTarget(5, place, Target::SYMBOL_NONE, TGUIColour());
		radar.AddTarget(6, place, Target::SYMBOL_NONE, TGUIColour())->SetFlags(Target::FLAG_PERMANENT);
		NextFrame();
		radar.Update(0.5f);
		REQUIRE(radar.FindTarget(5) != nullptr);
		CHECK(radar.FindTarget(5)->m_fAge == 0.5f);
		NextFrame();
		radar.Update(0.5f);
		CHECK(radar.FindTarget(5) == nullptr);
		CHECK(radar.FindTarget(6) != nullptr);

		// 70 with north and the permanent one
		for (int i = 0; i < 68; ++i)
			CHECK(radar.AddTarget(100 + i, place, Target::SYMBOL_NONE, TGUIColour()) != nullptr);
		CHECK(radar.AddTarget(5, place, Target::SYMBOL_NONE, TGUIColour()) == nullptr);
		CHECK(radar.AddTarget(100, place, Target::SYMBOL_NONE, TGUIColour()) != nullptr);
		NextFrame();
		NextFrame();
		radar.Update(0.5f);
		CHECK(radar.AddTarget(5, place, Target::SYMBOL_NONE, TGUIColour())->m_fAge == 0.0f);
	}

	TEST_CASE_FIXTURE(SelectionFixture, "brackets around the selected unit")
	{
		AUnitSelection& selection = *AParkManager::GetUnitSelection();
		element.GetUnitSelectionListener().Connect(&selection.GetUnitSelectionEmitter(), &element,
		                                           AUnitSelectionHudElement::OnUnitSelection, 0);
		selection.SetSelection(unit, static_cast<AUnitSelection::UnitSelectionType>(1));
		CHECK_FALSE(element.IsShown());
		selection.SetSelection(unit, static_cast<AUnitSelection::UnitSelectionType>(2));
		CHECK(element.IsShown());
		// At (300, 200), and painted twice
		const std::string brackets = "_tl ffffffff 250 150 16 16 3 3|_tr ffffffff 334 150 16 16 3 3|"
		                             "_bl ffffffff 250 234 16 16 3 3|_br ffffffff 334 234 16 16 3 3|";
		CHECK(Paint() == brackets + brackets);
		selection.SetSelectedUnit(nullptr);
		CHECK_FALSE(element.IsShown());
		CHECK(Paint() == "");
	}

	TEST_CASE_FIXTURE(SelectionFixture, "a box with a text")
	{
		Toshi::TManagedPtr<AUnitProxy> proxy;
		manager->UnitRetrieveByUID(unit->GetUID(), proxy);
		const auto* item = element.AddBoxSelectionUnit(proxy, TGUIColour(1.0f, 0.0f, 0.0f, 1.0f), Toshi::TCString("A"));
		CHECK(item->m_sText == Toshi::TCString("A"));
		CHECK(element.IsShown());
		CHECK(Paint().find("_tr ffff0000 334 150 16 16 3 3|") != std::string::npos);
		CHECK(jpog::test::g_oGuiLog.find(" text 0") != std::string::npos);

		Toshi::TGUIRectangle box;
		element.GetBBox(box);
		CHECK(box.iWidth == 0);
		int x = 0;
		int y = 0;
		element.GetPosition(x, y);
		CHECK(x == -1);
		CHECK(y == -1);
	}
}
