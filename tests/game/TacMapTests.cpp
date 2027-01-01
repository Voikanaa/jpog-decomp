// The map of the island and its weather forecast. Expected pixels are worked out by hand.

#include "game/ACamera.h"
#include "game/AMusterTrigger.h"
#include "game/ATacMapDialog.h"
#include "game/ATacMapState.h"
#include "game/ATriggerManager.h"
#include "game/AWeatherForecastPopup.h"
#include "game/MiniGamePark.h"
#include "game/TestVisitors.h"
#include "render/FakeRenderer.h"
#include "toshi/gui/TGUIScreen.h"

#include <cstring>
#include <doctest/doctest.h>
#include <string>
#include <utility>

#if JPOG_TEST_TERRAIN
using Commands = AGUICommands;
using jpog::test::FakeTexture;
using jpog::test::GuiSystem;
using Toshi::TInputInterface;
using Toshi::TRenderInterface;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

constexpr int SIZE = 32;          // pixels
constexpr int VISITOR = 0xFFE0;   // yellow, red, green, blue, white and brown as in the constants below
constexpr int CARNIVORE = 0xC800; // .6 * 31 = 18
constexpr int HERBIVORE = 0x8000 | 18 << 5 | 6;
constexpr int VEHICLE = 0x801F;
constexpr int BUILDING = 0x8000 | 13 << 10 | 22 << 5 | 13;
constexpr int ROAD = 0x8000 | 24 << 10 | 24 << 5 | 24;
constexpr int SAFARI = 0x8000 | 22 << 10 | 15 << 5 | 10;
constexpr int DAMAGE = 0xFC00;
constexpr int LIGHT = 0x8000 | 13 << 10 | 13 << 5 | 13; // the outline on water

int Colour(int red, int green, int blue)
{
	return 0x8000 | red << 10 | green << 5 | blue;
}

std::string GetDialogs()
{
	const auto picture = [](const char* name, int width, int height)
	{
		return std::string(name) + "\tPictures\t0\t0\t" + std::to_string(width) + "\t" + std::to_string(height) +
		       "\t0\tfalse\tfalse\tfalse;\n";
	};
	std::string text = "\n[texturesections]\n" + picture("IslandMapCursor", 6, 8) +
	                   picture("IslandMapCursorDir", 4, 4) + picture("radar_circle_small", 10, 10);
	for (const char* name : {"Sunny", "RainLight", "RainHeavy", "Tornado", "Heatwave"})
		text += picture(("Weather" + std::string(name)).c_str(), 12, 12);
	text += R"(
[style]
type = TGUIStyle;
name = MapPicture;
widget = PGUIDialog;
param = {PICTURE};
component[background] {
	state {
		component {
			type = TGUIIconComponent;
			element[icon] {
				texture {
				}
				param = PICTURE;
			}
		}
	}
}
)" + GuiSystem::Dialog("ATacMapDialog") +
	        "widget {\ntype = PGUIDialog;\nname = TacMap;\nstyle = MapPicture;\nEnabled = true;\nVisible = true;\n"
	        "sizemode_horiz = fixed;\nsizemode_vert = fixed;\nwidth = 256;\nheight = 128;\n}\n" +
	        GuiSystem::Widget("PGUIPushButton", "WeatherForecast", "CurrentItem") +
	        GuiSystem::Dialog("AWeatherForecastPopup");
	for (const char* number : {"1", "2", "3"})
	{
		for (const char* name : {"ForecastHeading", "ForecastText", "ForecastIcon"})
			text += GuiSystem::Widget("PGUIDialog", (std::string(name) + number).c_str(), "Label");
	}
	return text;
}

struct MapPark : jpog::test::MiniGamePark, VisitorTypes
{
	MapPark() : MiniGamePark(GetDialogs()), VisitorTypes(folder)
	{
		AddVectors("Vector3Constants { TacMapBuildingColour = { .42, .72, .43 }; TacMapDinoCarnColour = { .6, 0, 0 }; "
		           "TacMapDinoHerbColour = { 0, .6, .2 }; TacMapVisitorColour = { 1, 1, 0 }; "
		           "TacMapFenceColour = { .4, .4, .4 }; TacMapHelicoptersColour = { 0, 0, 1 }; "
		           "TacMapRoadColour = { .78, .78, .78 }; TacMapStrandedVisitor = { 0, .67, .89 }; "
		           "TacMapVehicleColour = { 0, 0, 1 }; TacMapTornadoColour = { 1, 1, 1 }; "
		           "BuildingLensFlareOrange = { .6, .45, .15 }; }\n");
		LoadTexts({{"5236", "You are here"},
		           {"8276", "Sunny"},
		           {"8279", "Tornado"},
		           {"8280", "Heat"},
		           {"7187", "January"},
		           {"7188", "February"},
		           {"7198", "December"},
		           {"8283", "weather"},
		           {"7185", "%.0f C"}});
		TRenderInterface& gameRenderer = *TRenderInterface::GetRenderer();
		static jpog::test::FakeClass<jpog::test::FakeSpriteShader> s_oClass("TTacMapShader", Toshi::TShader::m_sClass);
		if (gameRenderer.FindResource("SHSPRITE",
		                              gameRenderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHADERS)) == nullptr)
			gameRenderer.CreateResource(&s_oClass, "SHSPRITE",
			                            gameRenderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHADERS));
		gameRenderer.IncRefCount(nullptr); // so that nothing deletes it
		m_pAccess->CreateTextures(gameRenderer);
		jpog::test::ParkManagerAccess::SetTriggerManager(&triggers);
		// Two pixels are enough to see where the pictures begin: grass with an alpha channel and rock without.
		const auto write = [this](const char* name, const std::string& text)
		{ folder.Write(name, jpog::test::Bytes(text.begin(), text.end())); };
		write("Data/gen_gras.ppm", "P7\n# grass\n2 1\n255\n" + std::string("\x50\xA0\x28\xFF\x58\xA0\x28\xFF", 8));
		write("Data/gen_rock.ppm", "P6\n# rock\n1 1\n255\n" + std::string("\xC8\x78\x40", 3));
		ATacMapState::CreateTextures();
	}
	~MapPark()
	{
		while (&GetState() != m_pState)
			GetState().RemoveSelf();
		jpog::test::ParkManagerAccess::SetTriggerManager(nullptr);
		cameras.m_pCameras->SetDefaultCamera(); // an AWorldCamera looks for fences until the end
	}

	ATacMapState& Open()
	{
		auto* map = new ATacMapState;
		GetState().TransferControl(map);
		REQUIRE(&GetState() == map);
		return *map;
	}
	static const FakeTexture& GetTexture()
	{
		const Toshi::TResource* first = TRenderInterface::GetRenderer()
		                                    ->GetSystemResource(static_cast<TRenderInterface::SYSRESOURCES>(0x12))
		                                    ->Child();
		return *static_cast<const FakeTexture*>(first->Prev());
	}
	// Of the pixel for a place in meters.
	static int GetPixel(int x, int z, int offsetX = 0, int offsetY = 0)
	{
		const int column = x / 4 + offsetX;
		const int row = SIZE - 1 - z / 4 + offsetY;
		unsigned short pixel;
		std::memcpy(&pixel, GetTexture().m_aPixels.data() + 2 * (row * SIZE + column), 2);
		return pixel;
	}

	ATriggerManager triggers;
};

} // namespace

TEST_SUITE("ATacMapState")
{
	TEST_CASE_FIXTURE(MapPark, "the ground")
	{
		terrain.SetCliff(32, 2.0f);
		terrain.SetCliff(64, 4.0f);
		terrain.SetCliff(96, 10.0f);
		terrain.SetCliff(112, 10.0f);
		Open();
		CHECK(GetTexture().m_iWidth == SIZE);
		CHECK(GetPixel(0, 0) == 0);
		CHECK(GetPixel(32, 0) == Colour(9, 19, 4)); // the grass is a bit darker at the coast
		CHECK(GetPixel(36, 0) == Colour(10, 19, 4));
		CHECK(GetPixel(64, 100) == Colour(10, 20, 5));
		CHECK(GetPixel(96, 100) == Colour(18, 16, 6)); // 4 of 11 parts are grass
		CHECK(GetPixel(112, 100) == Colour(29, 19, 12));
	}

	TEST_CASE_FIXTURE(MapPark, "roads, buildings and the areas of triggers")
	{
		ASimJPTerrain& ground = terrain.Get();
		ground.SetUIFlags(16, 16, ASimJPTerrain::s_uiRoad);
		ground.SetUIFlags(40, 80, ASimJPTerrain::s_uiBuilding);
		ground.SetUIFlags(80, 16, ASimJPTerrain::s_uiSafariPoint);
		auto* trigger = new AMusterTrigger;
		TVector2 corners[] = {TVector2(96.0f, 96.0f), TVector2(104.0f, 96.0f), TVector2(104.0f, 104.0f),
		                      TVector2(96.0f, 104.0f)};
		trigger->SetTriggerArea(corners, 4);
		triggers.AddTrigger(trigger);
		Open();
		for (const auto& [x, y] : {std::pair(0, 0), std::pair(1, 0), std::pair(0, -1), std::pair(1, -1)})
		{
			CAPTURE(x);
			CAPTURE(y);
			CHECK(GetPixel(16, 16, x, y) == ROAD);
			CHECK(GetPixel(40, 80, x, y) == BUILDING);
			CHECK(GetPixel(80, 16, x, y) == SAFARI);
		}
		for (const auto& [x, y] : {std::pair(-1, 0), std::pair(-1, -1), std::pair(0, 1), std::pair(0, 2),
		                           std::pair(2, 0), std::pair(0, -2), std::pair(1, -2)})
		{
			CAPTURE(x);
			CAPTURE(y);
			CHECK(GetPixel(16, 16, x, y) == LIGHT);
			CHECK(GetPixel(40, 80, x, y) == 0);
		}
		CHECK(GetPixel(16, 16, 1, 1) == 0);
		// One row too low.
		const int orange = Colour(18, 13, 4);
		CHECK(GetPixel(96, 96) == orange);
		CHECK(GetPixel(100, 96, 0, 1) == orange);
		CHECK(GetPixel(100, 100) == 0);
		CHECK(GetPixel(104, 96) == 0);
	}

	TEST_CASE_FIXTURE(MapPark, "what moves")
	{
		Create("raptor", TVector3(100.0f, 0.0f, 20.0f));
		Create("steg", TVector3(100.0f, 0.0f, 60.0f));
		Create("steg", TVector3(100.0f, 0.0f, 100.0f)).SetVar(AActiveUnit::VAR_HEALTH, 0.0f);
		ATacMapState& map = Open();
		CHECK(GetPixel(30, 30) == 0);
		map.OnUpdate(0.1f);
		CHECK(GetPixel(30, 30) == 0);
		map.OnUpdate(0.15f);
		const auto check = [](int x, int z, int colour)
		{
			CAPTURE(x);
			CAPTURE(z);
			CHECK(GetPixel(x, z) == VISITOR);
			CHECK(GetPixel(x, z, -1, 0) == colour);
			CHECK(GetPixel(x, z, -1, -1) == colour);
			CHECK(GetPixel(x, z, 0, -1) == colour);
		};
		check(30, 30, VEHICLE);
		check(100, 20, CARNIVORE);
		check(100, 60, HERBIVORE);
		CHECK(GetPixel(100, 100) == 0);
	}

	TEST_CASE_FIXTURE(MapPark, "damaged buildings flash")
	{
		WriteUnit(folder, "hut.ini",
		          "Unit { TClass = AnimatedBuilding; FootprintX = 2; FootprintY = 2; }\nAnimations { Model = tower; }\n"
		          "Flags { UnitFlags = 8232; }\nBuilding { MaxHealth = 100; }\n");
		AUnit* hut = units->CreateUnit("hut", TVector3(96.0f, 0.0f, 32.0f), TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(hut != nullptr);
		hut->HurtUnit(75.0f, {}, nullptr);
		ATacMapState& map = Open();
		map.OnUpdate(0.3f);
		CHECK(GetPixel(96, 32) == 0);
		map.OnUpdate(0.3f); // the flash is on for half a second
		CHECK(GetPixel(96, 32) == DAMAGE);
		map.OnUpdate(0.3f);
		CHECK(GetPixel(96, 32) == DAMAGE);
		map.OnUpdate(0.3f);
		CHECK(GetPixel(96, 32) == 0);
	}

	TEST_CASE_FIXTURE(MapPark, "moves the camera")
	{
		ACamera& camera = *cameras.m_pCameras->GetActiveCamera();
		camera.SetFocalPoint(TVector3(60.0f, 0.0f, 60.0f), false);
		AUnitSelection& selection = *AParkManager::GetUnitSelection();
		selection.SetSelectedUnit(nullptr);
		ARootState& before = GetState();

		ATacMapState* map = &Open();
		CHECK(GetButton(0) == Commands::COMMAND_CLOSE);
		CHECK(GetButton(2) == Commands::COMMAND_TAC_MAP_GOTO);
		CHECK(GetButton(3) == Commands::COMMAND_WEATHER);
		CHECK(Send(*map, 0x10012, TInputInterface::EVENT_BUTTON_DOWN));
		CHECK(Send(*map, 0x10019, TInputInterface::EVENT_AXIS_ABSOLUTE, 1.0f, -1.0f));
		CHECK(Send(*map, 0x1001A, TInputInterface::EVENT_AXIS_ABSOLUTE, 1.0f, 0.0f));
		CHECK(map->ProcessCommand(Commands::COMMAND_TAC_MAP_GOTO, nullptr));
		CHECK(&GetState() == &before);
		const TVector3 place = cameras.m_pCameras->GetActiveCamera()->GetFocalPoint();
		CHECK(place.x > 60.0f); // it depends on the time of the last frame
		CHECK(place.z == doctest::Approx(place.x));

		// Without that it only closes.
		map = &Open();
		map->SetGotoEnabled(false);
		CHECK(GetButton(2) == Commands::COMMAND_NONE);
		CHECK(Send(*map, 0x10019, TInputInterface::EVENT_AXIS_ABSOLUTE, 1.0f, 0.0f));
		CHECK(map->ProcessCommand(Commands::COMMAND_TAC_MAP_GOTO, nullptr));
		CHECK(&GetState() == &before);
		CHECK(cameras.m_pCameras->GetActiveCamera()->GetFocalPoint().x == doctest::Approx(place.x));

		// The selected unit stays selected if it is near.
		cameras.m_pCameras->GetActiveCamera()->SetFocalPoint(TVector3(60.0f, 0.0f, 60.0f), false);
		jeep->SetPosition(TVector3(60.0f, 0.0f, 80.0f));
		selection.SetSelectedUnit(jeep);
		map = &Open();
		CHECK(map->ProcessCommand(Commands::COMMAND_TAC_MAP_GOTO, nullptr));
		CHECK(selection.GetSelectedUnit() == jeep);
		CHECK(cameras.m_pCameras->GetActiveCamera()->GetFocalPoint().x == doctest::Approx(60.0f));
		jeep->SetPosition(TVector3(5.0f, 0.0f, 5.0f));
		GetState().TransferControl(new jpog::test::TestDefaultState);
		ARootState& defaultState = GetState();
		map = &Open();
		CHECK(map->ProcessCommand(Commands::COMMAND_TAC_MAP_GOTO, nullptr));
		CHECK(selection.GetSelectedUnit() == nullptr);
		CHECK(&GetState() == &defaultState);

		map = &Open();
		CHECK(map->ProcessCommand(Commands::COMMAND_TAC_MAP_ACTIVATE, nullptr));
		CHECK(&GetState() == &defaultState);
	}

	TEST_CASE_FIXTURE(MapPark, "painting")
	{
		ACamera& camera = *cameras.m_pCameras->GetActiveCamera();
		camera.SetFocalPoint(TVector3(64.0f, 0.0f, 32.0f), false);
		camera.StopAllInterpolations();
		ATacMapState& map = Open();
		// Around the dialog, which is at (48, 36) and has the map, 256x128, in its corner.
		std::string log = m_oGui.Paint(0.0f);
		CHECK(log.find("fill 0 0 640 36 ffdbd7ca\n") != std::string::npos);
		CHECK(log.find("fill 592 36 640 444 ffdbd7ca\n") != std::string::npos);
		const auto point = [&](int x, int y)
		{
			m_oGui.m_pScreen->SetPointerPosition(48 + x, 36 + y);
			m_oGui.m_pScreen->InvalidateWidgetUnderPointer();
		};
		const auto paints = [&](const char* line) { return log.find(line) != std::string::npos; };
		const TVector3 place = camera.GetFocalPoint();
		const int youX = static_cast<int>(place.x * 2.0f);
		const int youY = static_cast<int>(128.0f - place.z);
		const auto getText = [&](const char* alpha)
		{
			return std::string("text 0 Jungle14 ") + alpha + "ffffff " + std::to_string(48 - 110 + youX) + " " +
			       std::to_string(36 - 30 + youY) + " 0 0 59,6f,75,";
		};
		// The alpha are the last eight bits of 2.5 * 255, and later of 2.35 * 255.
		CHECK(paints(getText("7d").c_str()));

		point(64, 96); // the jeep is near there
		map.OnUpdate(0.3f);
		log = m_oGui.Paint(0.0f);
		CHECK(paints(getText("57").c_str()));
		CHECK(paints("picture IslandMapCursor ffffffff 108 128 6 8 0 0"));
		const std::string circle = "picture radar_circle_small ff0000ff " + std::to_string(48 + youX - 5) + " " +
		                           std::to_string(36 + youY - 5);
		CHECK(paints(circle.c_str()));
		CHECK(paints("around 111 132"));
		CHECK(paints("picture IslandMapCursorDir ffffffff 109 125 4 4 0 0")); // as far away as the cursor's corners
		CHECK(paints("text 0 Jungle14 ffffffff 71 151 0 0"));

		point(200, 300); // below the map
		map.OnUpdate(5.0f);
		log = m_oGui.Paint(0.0f);
		CHECK_FALSE(paints("IslandMapCursor"));
		CHECK_FALSE(paints("59,6f,75,"));
	}

	TEST_CASE_FIXTURE(MapPark, "the button for the weather")
	{
		Open();
		const Toshi::TGUIWidget& forecast = *GetDialog<AWeatherForecastPopup>().GetGUIDialog();
		CHECK(forecast.GetParentWidget() == nullptr);
		Press("ATacMapDialog", "WeatherForecast");
		CHECK(forecast.GetParentWidget() != nullptr);
		Press("ATacMapDialog", "WeatherForecast");
		CHECK(forecast.GetParentWidget() == nullptr);
		Press("ATacMapDialog", "WeatherForecast");
		GetState().RemoveSelf(); // closes both
		CHECK(forecast.GetParentWidget() == nullptr);
	}
}

TEST_SUITE("AWeatherForecastPopup")
{
	TEST_CASE_FIXTURE(MapPark, "three kinds of weather")
	{
		const char* const dialog = "AWeatherForecastPopup";
		ATacMapState& map = Open();
		Press("ATacMapDialog", "WeatherForecast");
		CHECK(GetText(dialog, "ForecastHeading1") == "January: weather");
		CHECK(GetText(dialog, "ForecastText1") == "20 C Sunny");
		CHECK(GetText(dialog, "ForecastText2") == "10 C Tornado");
		CHECK(GetText(dialog, "ForecastText3") == "30 C Heat");
		CHECK(GetText(dialog, "ForecastHeading3") == "December: weather");
		jpog::test::g_eWeather = AWeatherManager::WEATHER_HEAT;
		Press("ATacMapDialog", "WeatherForecast");
		CHECK(GetText(dialog, "ForecastHeading1") == "");
		CHECK(GetText(dialog, "ForecastText1") == "");

		CHECK(map.ProcessCommand(Commands::COMMAND_WEATHER, nullptr));
		CHECK(&GetState() != &map);
		CHECK(GetText(dialog, "ForecastText1") == "20 C Heat");
		jpog::test::g_eWeather = AWeatherManager::WEATHER_NORMAL;
		GetDialog<AWeatherForecastPopup>().OnUpdate(0.1f);
		CHECK(GetText(dialog, "ForecastText1") == "20 C Sunny");
	}
}
#endif
