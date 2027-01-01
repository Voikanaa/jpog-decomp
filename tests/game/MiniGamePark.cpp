#include "game/MiniGamePark.h"

#include "pguicore/PGUIGridLayout.h"
#include "toshi/render/TRenderInterface.h"

using Toshi::TInputInterface;
using Toshi::TVector3;

namespace jpog::test
{

namespace
{

std::string Picture(const char* name, int width, int height)
{
	return std::string(name) + "\tPictures\t0\t0\t" + std::to_string(width) + "\t" + std::to_string(height) +
	       "\t0\tfalse\tfalse\tfalse;\n";
}

} // namespace

std::string GetMiniGameDialogs()
{
	const auto widget = [](const char* name) { return GuiSystem::Widget("PGUIDialog", name, "Label"); };
	std::string text = "[texturesections]\n" + Picture("blob_red", 8, 8) + Picture("blob_blue", 8, 8) +
	                   Picture("radar_north", 6, 6) + Picture("hunt_target", 10, 10) + Picture("Scope", 20, 10) +
	                   Picture("cfilter1", 16, 16) + Picture("icon_bubble_health", 8, 8);
	for (const char* side : {"Left", "Right", "Up", "Down"})
	{
		text += Picture(("ScopeMarkerBig_" + std::string(side)).c_str(), 12, 8);
		text += Picture(("ScopeMarkerSmall_" + std::string(side)).c_str(), 6, 4);
	}
	for (const char* side : {"up", "right", "down", "left"})
		text += Picture(("target_arrow_" + std::string(side)).c_str(), 16, 8);
	for (const char* number : {"1", "2", "3", "4"})
	{
		text += Picture(("sniper_scope_zoom" + std::string(number)).c_str(), 40, 30);
		text += Picture(("sniper_scope_blackout_corner" + std::string(number)).c_str(), 20, 10);
		text += Picture(("CMask_Center" + std::string(number)).c_str(), 50, 50);
		text += Picture(("CMask_Corner" + std::string(number)).c_str(), 40, 24);
	}
	for (const char* number : {"1", "2"})
	{
		text += Picture(("CMask_VerticalEdge" + std::string(number)).c_str(), 5, 30);
		text += Picture(("CMask_HorizontalEdge" + std::string(number)).c_str(), 30, 7);
	}
	text += "\n[font]\ntype = TGUIFont;\nname = Jungle14;\nheight = 12;\nspacing = 1;\n\n" +
	        GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog("ScoreHUD") + widget("Score") +
	        GuiSystem::Dialog("RadarHUD") + widget("PreRadarImg") + widget("Radar") + widget("PostRadarImg") +
	        GuiSystem::Dialog("TimeLeftHUD") + widget("TimeLeft") + GuiSystem::Dialog("MiniGameMouseContextHUD") +
	        widget("LeftButtonContext") + widget("RightButtonContext") + GuiSystem::Dialog("MiniGameMsgHUD") +
	        widget("MessageLine1") + widget("MessageLine2") + widget("MessageLine3") + widget("MessageLine4") +
	        GuiSystem::Dialog("MiniGameStatsHUD");
	for (const char* name :
	     {"FuelIcon", "HealthIcon", "TargetPanel", "TargetCountIcon", "TargetCount", "VisitorPanel", "VisitorCountIcon",
	      "VisitorCount", "ItemCountPanel", "ItemCountIcon", "ItemCount", "ItemMaxCount"})
		text += widget(name);
	text += GuiSystem::Widget("PGUISliderBar", "FuelSlider", "Slider") +
	        GuiSystem::Widget("PGUISliderBar", "HealthSlider", "Slider") + GuiSystem::Dialog("JeepsHUD");
	for (const char* number : {"1", "2", "3", "4", "5"})
		text += widget(("Empty" + std::string(number)).c_str()) + widget(("Full" + std::string(number)).c_str());
	// The modes of the ranger's helicopter.
	REQUIRE(Toshi::TClass::Find("PGUIGridLayout", nullptr) == &PGUIGridLayout::m_sClass);
	text += GuiSystem::Dialog("MiniGameModeHUD") +
	        "widget {\ntype = PGUIPanel;\nname = AvailModePanel;\nEnabled = true;\nVisible = true;\n"
	        "layout {\ntype = PGUIGridLayout;\ncolumns = 1;\nrows = 2;\n}\n}\n";
	for (const char* name : {"CurrModePanel", "ModeName", "Panel_XBoxLeft", "Panel_XBoxRight", "Panel_Ps2Left",
	                         "Panel_Ps2Right", "CurrModeBindKey", "CurrModeIcon"})
		text += widget(name);
	for (const char* number : {"1", "2", "3", "4", "5", "6", "7", "8"})
		text += widget(("Mode" + std::string(number)).c_str()) + widget(("BindKey" + std::string(number)).c_str());
	// Whether the player wants to leave the car.
	text += GuiSystem::Dialog("BackgroundMask") + GuiSystem::Dialog("AMessagePopup") + widget("Heading") +
	        widget("Message") + widget("ButtonBox");
	for (const char* button : {"Button1", "Button2", "Button3", "Button4"})
		text += GuiSystem::Widget("PGUIPushButton", button, "CurrentItem");
	return text;
}

MiniGamePark::MiniGamePark(const std::string& dialogs) : ParkGui(GetMiniGameDialogs() + dialogs, {})
{
	REQUIRE(m_oGui.m_oLastError == "");
	AddConstants("MiniGameScopeMouseXMult = 2; MiniGameScopeMouseYMult = 3; MiniGameScopeStickXMult = 4; "
	             "MiniGameScopeStickYMult = 5; MiniGameScopeZoomedXMult = .5; MiniGameScopeZoomedYMult = .25; "
	             "MiniGameMaxReticalTime = 2; TargetRecticalZoomTime = 1; MiniGameShotMissedFreqVO = 1000; ",
	             "MiniGameMinReticalPtDistX = 60; MiniGameMaxReticalPtDistX = 100; "
	             "MiniGameMinReticalPtDistY = 40; MiniGameMaxReticalPtDistY = 80; "
	             "MiniGameMinReticalPtDistX_Zoomed = 100; MiniGameMaxReticalPtDistX_Zoomed = 200; "
	             "MiniGameMinReticalPtDistY_Zoomed = 100; MiniGameMaxReticalPtDistY_Zoomed = 200; ");
	g_oStates.renderer = Toshi::TRenderInterface::GetRenderer(); // for the arrow
	// Dinosaurs are hit around this bone.
	SkeletonOptions options;
	options.boneNames[1] = "Center";
	options.sequenceNames[0] = "idle_brth_lp";
	options.sequenceNames[1] = "walk_lp";
	folder.Write("Data/Models/raptor.tmd", MakeModel(MakeSkeleton(options)));
	WriteWallUnits(folder);
	for (const Toshi::TCString& name : AWallManager::sm_aszWallNames)
		folder.Write(("Data/Models/" + std::string(name.GetString(0)) + ".tmd").c_str(), MakeModel(MakeSkeleton()));
	walls = std::make_unique<AWallManager>();
	ParkManagerAccess::SetWallManager(walls.get());
	REQUIRE(walls->Create());
	g_pTarget = &aim;
	aim.SetTargetPoint(TVector3(100.0f, 0.0f, 100.0f));
}

MiniGamePark::~MiniGamePark()
{
	while (&GetState() != m_pState)
		GetState().RemoveSelf();
	g_pTarget = nullptr;
	units->DestroyAllUnits();
	walls->Destroy();
	ParkManagerAccess::SetWallManager(nullptr);
}

bool MiniGamePark::Send(ARootState& state, int doodad, TInputInterface::EventType type, float x, float y)
{
	const TInputInterface::InputEvent event(&device, doodad, type, x, y);
	return state.ProcessInput(&event, &m_pStates->m_oKeys.m_oMap);
}

bool MiniGamePark::Paints(const std::string& line)
{
	const std::string log = m_oGui.Paint(0.0f);
	const bool isThere = log.find(" " + line) != std::string::npos;
	if (!isThere)
		MESSAGE(log);
	return isThere;
}

} // namespace jpog::test
