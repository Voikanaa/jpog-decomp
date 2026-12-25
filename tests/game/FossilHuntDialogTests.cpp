#include "game/AFossilHuntDialog.h"
#include "game/AFossilHuntDigSite.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntGroundMap.h"
#include "game/AFossilHuntGroundSet.h"
#include "game/AFossilHuntManager.h"
#include "game/AFossilHuntWorldMap.h"
#include "game/AModalDialogState.h"
#include "game/SpeciesGui.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUIWidgetAction.h"

#include <string>

namespace
{

using Commands = AGUICommands;
using jpog::test::GuiSystem;
using Toshi::TGUIWidget;
using Toshi::TPCString;

constexpr const char* HUNT = "AFossilHuntDialog";

const char* const GROUNDS = R"(
Data { all { MaxDinos = -1; BaseCRPLevel = 1; BaseDigTime = 10.0; AlwaysHave5Star = 0; } }
HuntingGround[first]
{
	title = $First; period = Jurassic; location = Asia; matlib = "dinos_morrison_a"; position = {100, 120}; cost = 700;
	reqdinos = { steg }; optdinos = { brach };
	DigSite[river] { type = river; texture = "FslHunt_1"; position = {60, 40}; teams = 3; digtime = 1.0; }
	DigSite[hill] { type = mountain; texture = "FslHunt_2"; position = {160, 50}; digtime = 2.0; }
}
HuntingGround[second]
{
	title = $Second; period = Cretaceous; location = NorthAmerica; position = {300, 100}; reqdinos = { raptor };
	linkedtoset = 1; matlib = "dinos_morrison_a";
	DigSite[plains] { type = plains; texture = "FslHunt_1"; position = {5, 4}; digtime = 1.0; }
}
HuntingGround[third]
{
	title = $Third; period = Cretaceous; location = Africa; position = {320, 200}; reqdinos = { trex };
	linkedtoset = 1; matlib = "dinos_flamingcliffs";
	DigSite[plains] { type = plains; texture = "FslHunt_1"; position = {5, 4}; digtime = 1.0; }
}
HuntingGroundSet[set]
{
	grounds = { second, third }; maxchosen = 2; firstchoices[0] = second;
	starrating[0] = 2; starrating[1] = 3;
}
)";

std::string GetDialogs()
{
	for (const Toshi::TClass* used : {&PGUISliderBar::m_sClass, &PGUIPanel::m_sClass})
		REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
	std::string text = "[texturesections]\n";
	for (const char* name :
	     {"FslHunt_worldmapa", "FslHunt_worldmapb", "FslHunt_WorldMapSite_Disabled",
	      "FslHunt_WorldMapSite_Locked_CanUnlock", "FslHunt_WorldMapSite_Locked_CantUnlock",
	      "FslHunt_WorldMapSite_Enabled", "CampsiteUnselected", "CampsiteSelected", "TeamUnavailable", "TeamAvailable"})
		text += std::string(name) + "\tPictures\t0\t0\t40\t20\t0\tfalse\tfalse\tfalse;\n";
	text += R"(
[style]
type = TGUIStyle;
name = tFossilHuntRecticle;
widget = PGUIPanel;
component[background] {
	state {
		component {
			type = TGUIIconComponent;
			element[icon] {
				texture {
					name = Face;
				}
			}
		}
	}
}

[style]
type = TGUIStyle;
name = IconBar;
widget = PGUISliderBar;
param = {LIT_ICON};
component[pretrack] {
	state {
		component {
			type = TGUIIconComponent;
			element[icon] {
				texture {
				}
				param = LIT_ICON;
			}
		}
	}
}

)" + GuiSystem::Style("Slider", "PGUISliderBar") +
	        GuiSystem::Dialog(HUNT) +
	        "widget {\ntype = PGUIPanel;\nname = MapPanel;\nEnabled = true;\nVisible = true;\n}\n"
	        "widget {\ntype = PGUIPanel;\nname = TeamsPanel;\nEnabled = true;\nVisible = true;\n}\n"
	        "widget {\ntype = PGUISliderBar;\nname = TeamsBar;\nstyle = IconBar;\nLIT_ICON = Face;\n"
	        "Enabled = true;\nVisible = true;\n}\n"
	        "widget {\ntype = PGUISliderBar;\nname = Progress;\nstyle = Slider;\nminvalue = 0;\nmaxvalue = 1;\n"
	        "Enabled = true;\nVisible = true;\n}\n" +
	        GuiSystem::Widget("PGUIPushButton", "ButtonBuyTeam", "CurrentItem");
	for (const char* name : {"UnlockedSitesLabel", "UnlockedSites", "Location", "Quality", "Period", "Teams"})
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	text += GuiSystem::Dialog("AMessagePopup");
	for (const char* name : {"Heading", "Message", "ButtonBox"})
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	for (const char* button : {"Button1", "Button2", "Button3", "Button4"})
		text += GuiSystem::Widget("PGUIPushButton", button, "CurrentItem");
	return text;
}

TPCString Name(const char* name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

struct HuntPark : jpog::test::SpeciesGui
{
	HuntPark()
	    : SpeciesGui(GetDialogs(), {{"First", "Morrison"},
	                                {"Second", "Hell Creek"},
	                                {"Third", "Flaming Cliffs"},
	                                {"10293", "Enter"},
	                                {"10296", "Choose"},
	                                {"10297", "Unlock"},
	                                {"14346", "Question"},
	                                {"14347", "Not possible"},
	                                {"14348", "No money"},
	                                {"14349", "Unlock for %1 of %2?"},
	                                {"14350", "%1 needed, you have %2"},
	                                {"14351", "Park closed"},
	                                {"14352", "Choose %1?"},
	                                {"14353", "Site B: %1?"},
	                                {"14354", "Better park needed"},
	                                {"14355", "Team for %1?"},
	                                {"14356", "No team while closed"},
	                                {"14357", "All teams"},
	                                {"14358", "Team costs %1"},
	                                {"14360", "Send teams"},
	                                {"14361", "World"},
	                                {"14362", "You can choose"},
	                                {"14363", "Site B hint"},
	                                {"FieldFormat_NumOutOf", "%1 of %2"}})
	{
		const std::string text = GROUNDS;
		folder.Write("Data/FslHunt.ini", jpog::test::Bytes(text.begin(), text.end()));
		REQUIRE(fossilHunt->Create());
		REQUIRE(fossilHunt->GetHuntGroundList().Count() == 3);
		fossilHunt->SetMaxTeams(3);
		park.SetParkState(AParkManager::PARK_OPEN);
		park.player.SetInitialMoney(10000);
	}

	void Open()
	{
		GetState().TransferControl(new AModalDialogState(&AFossilHuntDialog::m_sClass));
		REQUIRE(IsShown<AFossilHuntDialog>());
		m_pDialog = &GetDialog<AFossilHuntDialog>();
		TGUIWidget* world = Find(HUNT, "MapPanel").GetChildren().Begin();
		m_pWorld = static_cast<AFossilHuntWorldMap*>(world);
		m_pMap = static_cast<AFossilHuntGroundMap*>(world->Next());
		Update();
	}
	void Update() const { m_pDialog->OnUpdate(0.0f); }
	AFossilHuntGround& Ground(const char* name) const
	{
		AFossilHuntGround* ground = fossilHunt->FindHuntingGround(Name(name));
		REQUIRE(ground != nullptr);
		return *ground;
	}
	AFossilHuntGroundSet& Set() const { return *fossilHunt->FindHuntingGroundSet(Name("set")); }
	static AFossilHuntDigSite& Site(AFossilHuntGround& ground)
	{
		return static_cast<AFossilHuntDigSite&>(*ground.GetDigSites().Begin());
	}
	std::string GetMessage() const
	{
		return GetText("AMessagePopup", "Heading") + ": " + GetText("AMessagePopup", "Message");
	}
	// Presses "Yes" or "OK", or "No".
	void Answer(bool isYes = true) const { Press("AMessagePopup", isYes ? "Button1" : "Button3"); }
	std::string GetHint() const
	{
		return Toshi::TCString(GetState().GetHUDState().GetHintMessage().GetLocalisedString()).GetString(0);
	}

	AFossilHuntDialog* m_pDialog = nullptr;
	AFossilHuntWorldMap* m_pWorld = nullptr;
	AFossilHuntGroundMap* m_pMap = nullptr;
};

bool Move(AFossilHuntRegionMap& map, int action)
{
	Toshi::TInputInterface::InputEvent event(nullptr, 0, Toshi::TInputInterface::EVENT_BUTTON_DOWN);
	return map.OnButtonPress(&event, action);
}

bool Release(AFossilHuntRegionMap& map, int action)
{
	Toshi::TInputInterface::InputEvent event(nullptr, 0, Toshi::TInputInterface::EVENT_BUTTON_UP);
	return map.OnButtonRelease(&event, action);
}

} // namespace

TEST_SUITE("AFossilHuntDialog")
{
	TEST_CASE("the map of the world")
	{
		HuntPark park;
		park.Open();
		CHECK(jpog::test::g_aEvents.back() == 0x91);
		CHECK(GuiSystem::IsVisible(*park.m_pWorld));
		CHECK_FALSE(GuiSystem::IsVisible(*park.m_pMap));
		CHECK(park.m_pWorld->GetSelectedRegion() == &park.Ground("first"));
		CHECK(park.GetText(HUNT, "Location") == "Morrison");
		CHECK(park.GetText(HUNT, "Teams") == "0");
		CHECK(park.GetText(HUNT, "UnlockedSites") == "0 of 2");
		CHECK_FALSE(park.IsVisible(HUNT, "Quality"));
		auto& teams = static_cast<PGUISliderBar&>(park.Find(HUNT, "TeamsBar"));
		CHECK(teams.GetCurrentValue() == 3.0f);
		teams.Pack();
		CHECK(teams.GetWidth() == 3 * 40);
		CHECK(park.GetHint() == "World");

		park.m_pWorld->SetSelectedRegion(nullptr);
		park.Update();
		CHECK_FALSE(park.IsVisible(HUNT, "Location"));
		CHECK_FALSE(park.IsVisible(HUNT, "Teams"));
		CHECK(park.IsVisible(HUNT, "UnlockedSites"));
	}

	TEST_CASE("selecting with keys and the pointer")
	{
		HuntPark park;
		park.Open();
		AFossilHuntWorldMap& map = *park.m_pWorld;
		CHECK(map.AcceptsFocus());
		// On the world's map, a button opens the menu of the place, whatever the key.
		map.SetSelectedRegion(nullptr);
		CHECK_FALSE(Move(map, 0x400));
		CHECK(map.OnPointerMove(310, 110));
		CHECK(map.GetSelectedRegion() == &park.Ground("second"));
		map.OnPointerMove(320, 190);
		CHECK(map.GetSelectedRegion() == &park.Ground("third"));
		map.OnPointerMove(0, 255); // nothing is near
		CHECK(map.GetSelectedRegion() == &park.Ground("third"));
		map.SetFixedSelectedRegion(true);
		map.OnPointerMove(100, 120);
		map.OnPointerExit();
		CHECK(map.GetSelectedRegion() == &park.Ground("third"));
		map.OnPointerEnter();
		map.OnPointerExit();
		CHECK(map.GetSelectedRegion() == nullptr);

		park.Ground("first").UnlockGround();
		park.m_pDialog->SelectDigSite(&HuntPark::Site(park.Ground("first")));
		AFossilHuntGroundMap& sites = *park.m_pMap;
		AFossilHuntRegion* river = sites.GetSelectedRegion();
		CHECK(Move(sites, 0x1000)); // nothing on the left
		CHECK(sites.GetSelectedRegion() == river);
		CHECK(Move(sites, 0x400));
		CHECK(sites.GetSelectedRegion() == river->Next());
		CHECK(Move(sites, 0x200));
		CHECK(sites.GetSelectedRegion() == river);
		CHECK(Move(sites, 0x800));
		CHECK(sites.GetSelectedRegion() == river->Next());
		CHECK(Move(sites, 1));
		CHECK_FALSE(Move(sites, 0x100000));
		CHECK(Release(sites, 1));
		CHECK_FALSE(Release(sites, 0x400));
	}

	TEST_CASE("the marker")
	{
		HuntPark park;
		park.Open();
		const TGUIWidget& marker = *park.m_pWorld->GetChildren().Begin();
		const auto getX = [&marker]
		{
			int x;
			int y;
			marker.GetPosition(x, y);
			return x;
		};
		CHECK(getX() == 100 - 32);
		CHECK(marker.GetWidth() == 64);
		// At its largest a twentieth of a second later than at rest.
		park.m_pWorld->OnUpdate(0.05f);
		CHECK(marker.GetWidth() == 64 + 2 * 8);
		CHECK(getX() == 100 - 40);
		park.m_pWorld->OnUpdate(0.05f);
		CHECK(marker.GetWidth() == 64);
		park.m_pWorld->OnUpdate(0.05f);
		CHECK(marker.GetWidth() == 64 - 2 * 8);
		park.m_pWorld->OnUpdate(0.05f);
		park.m_pWorld->SetSelectedRegion(nullptr);
		CHECK_FALSE(marker.IsState(TGUIWidget::STATE_VISIBLE));
	}

	TEST_CASE("unlocking a ground for money")
	{
		HuntPark park;
		park.Open();
		park.park.SetParkState(AParkManager::PARK_CLOSED);
		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN);
		CHECK(park.GetMessage() == "Not possible: Park closed");
		park.Answer();
		park.park.SetParkState(AParkManager::PARK_OPEN);

		park.park.player.SetInitialMoney(699);
		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN);
		CHECK(park.GetMessage() == "No money: 700 needed, you have 699");
		park.Answer();
		CHECK_FALSE(park.Ground("first").IsUnlocked());

		park.park.player.SetInitialMoney(1000);
		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN);
		CHECK(park.GetMessage() == "Question: Unlock for 700 of 1000?");
		park.Answer(false);
		CHECK_FALSE(park.Ground("first").IsUnlocked());
		CHECK(park.park.player.GetPlayerMoney() == 1000);

		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN);
		park.Answer();
		CHECK(park.Ground("first").IsUnlocked());
		CHECK(park.park.player.GetPlayerMoney() == 300);
		CHECK(GuiSystem::IsVisible(*park.m_pMap));
		CHECK(AFossilHuntDialog::GetCurrentGround() == &park.Ground("first"));

		park.Do(Commands::COMMAND_BACK);
		CHECK(GuiSystem::IsVisible(*park.m_pWorld));
		CHECK(park.m_pWorld->GetSelectedRegion() == &park.Ground("first"));
		CHECK(park.IsShown<AFossilHuntDialog>());
	}

	TEST_CASE("choosing a ground of a set")
	{
		HuntPark park;
		park.Open();
		park.m_pWorld->SetSelectedRegion(&park.Ground("second"));
		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN);
		CHECK(park.GetMessage() == "Not possible: Better park needed");
		park.Answer();

		park.Set().ForceStatusOpen();
		park.m_pDialog->SelectHuntingGround(&park.Ground("second"));
		CHECK(park.GetHint() == "You can choose");
		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN);
		CHECK(park.GetMessage() == "Question: Choose Hell Creek?");
		park.Answer();
		CHECK(park.Ground("second").IsUnlocked());
		CHECK(park.park.player.GetPlayerMoney() == 10000);
		CHECK(GuiSystem::IsVisible(*park.m_pWorld));
		CHECK(park.GetHint() == "World");
		park.Update();
		CHECK(park.GetText(HUNT, "UnlockedSites") == "1 of 2");
	}

	TEST_CASE("sending teams")
	{
		HuntPark park;
		park.Ground("first").UnlockGround();
		park.Open();
		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN);
		AFossilHuntDigSite& site = HuntPark::Site(park.Ground("first"));
		CHECK(park.m_pMap->GetSelectedRegion() == &site);
		CHECK(park.GetHint() == "Send teams");
		park.Do(Commands::COMMAND_FSL_HUNT_REMOVE_TEAM);
		CHECK(park.fossilHunt->GetAllocatedTeams() == 0);
		park.fossilHunt->SetMaxTeams(4);
		for (int i = 0; i < 5; ++i)
			park.Do(Commands::COMMAND_FSL_HUNT_ADD_TEAM);
		CHECK(site.GetAllocatedTeams() == 3); // as many as fit
		CHECK(park.fossilHunt->GetAllocatedTeams() == 3);
		park.Update();
		CHECK(park.GetText(HUNT, "Teams") == "3 / 3");
		CHECK(park.IsVisible(HUNT, "Quality"));
		CHECK_FALSE(park.IsVisible(HUNT, "UnlockedSites"));
		CHECK(static_cast<PGUISliderBar&>(park.Find(HUNT, "TeamsBar")).GetCurrentValue() == 1.0f);

		auto& hill = static_cast<AFossilHuntDigSite&>(*site.Next());
		park.m_pMap->SetSelectedRegion(&hill);
		park.Do(Commands::COMMAND_FSL_HUNT_ADD_TEAM);
		park.Do(Commands::COMMAND_FSL_HUNT_ADD_TEAM); // no team is left
		CHECK(hill.GetAllocatedTeams() == 1);
		park.Do(Commands::COMMAND_FSL_HUNT_REMOVE_TEAM);
		CHECK(hill.GetAllocatedTeams() == 0);
		CHECK(park.fossilHunt->GetAllocatedTeams() == 3);

		park.m_pMap->SetSelectedRegion(nullptr);
		park.Do(Commands::COMMAND_FSL_HUNT_ADD_TEAM);
		CHECK(park.fossilHunt->GetAllocatedTeams() == 3);
		park.Update();
		CHECK_FALSE(park.IsVisible(HUNT, "Teams"));
	}

	TEST_CASE("buying teams")
	{
		HuntPark park;
		park.Open();
		park.park.SetParkState(AParkManager::PARK_CLOSED);
		park.Press(HUNT, "ButtonBuyTeam");
		CHECK(park.GetMessage() == "Not possible: No team while closed");
		park.Answer();
		park.park.SetParkState(AParkManager::PARK_OPEN);

		park.Press(HUNT, "ButtonBuyTeam"); // 100 + 1000 * 2^0
		CHECK(park.GetMessage() == "Question: Team for 1100?");
		park.Answer();
		CHECK(park.fossilHunt->GetMaxTeams() == 4);
		CHECK(park.park.player.GetPlayerMoney() == 8900);

		park.park.player.SetInitialMoney(2000);
		park.Do(Commands::COMMAND_FSL_HUNT_BUY_TEAM); // 100 + 10 * 1 + 1000 * 2^1
		CHECK(park.GetMessage() == "No money: Team costs 2110");
		park.Answer();
		CHECK(park.fossilHunt->GetMaxTeams() == 4);

		park.fossilHunt->SetMaxTeams(5);
		park.Do(Commands::COMMAND_FSL_HUNT_BUY_TEAM);
		CHECK(park.GetMessage() == "Not possible: All teams");
		park.Answer();
	}

	TEST_CASE("Site B")
	{
		HuntPark park;
		jpog::test::g_bMissionSiteB = true;
		park.Open();
		CHECK_FALSE(park.IsVisible(HUNT, "TeamsPanel"));
		CHECK_FALSE(park.IsVisible(HUNT, "ButtonBuyTeam"));
		CHECK_FALSE(park.IsVisible(HUNT, "Teams"));
		CHECK(park.GetHint() == "Site B hint");
		park.Do(Commands::COMMAND_FSL_HUNT_BUY_TEAM);
		CHECK(park.IsShown<AFossilHuntDialog>());

		park.Set().ForceStatusOpen();
		park.m_pDialog->SelectHuntingGround(&park.Ground("third"));
		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN);
		CHECK(park.GetMessage() == "Question: Site B: Flaming Cliffs?");
		park.Answer();
		CHECK(park.Ground("third").IsUnlocked());
		park.Do(Commands::COMMAND_FSL_HUNT_ZOOM_IN); // nothing to dig here
		CHECK(GuiSystem::IsVisible(*park.m_pWorld));
		jpog::test::g_bMissionSiteB = false;
	}

	TEST_CASE("painting")
	{
		HuntPark park;
		park.Open();
		const auto has = [&park](const std::string& text)
		{ return park.m_oGui.Paint(0.0f).find(text) != std::string::npos; };
		CHECK(has("picture FslHunt_worldmapa ffffffff 0 0 256 256"));
		CHECK(has("picture FslHunt_worldmapb ffffffff 256 0 256 256"));
		CHECK(has("picture FslHunt_WorldMapSite_Locked_CantUnlock ffffffff 80 110 40 20"));
		park.Set().ForceStatusOpen();
		CHECK(has("picture FslHunt_WorldMapSite_Locked_CanUnlock ffffffff 280 90 40 20"));
		park.Ground("first").UnlockGround();
		CHECK(has("picture FslHunt_WorldMapSite_Enabled ffffffff 80 110 40 20"));

		park.m_pDialog->SelectDigSite(&HuntPark::Site(park.Ground("first")));
		park.Do(Commands::COMMAND_FSL_HUNT_ADD_TEAM);
		CHECK(has("picture CampsiteSelected ffffffff 40 30 40 20"));
		CHECK(has("picture CampsiteUnselected ffffffff 140 40 40 20"));
		CHECK(has("picture TeamAvailable ffffffff 27 38 40 20"));
		CHECK(has("picture TeamUnavailable ffffffff 39 38 40 20"));
		CHECK(has("picture TeamUnavailable ffffffff 51 38 40 20"));
	}

	TEST_CASE("leaving")
	{
		HuntPark park;
		park.Open();
		park.m_pDialog->SelectDigSite(&HuntPark::Site(park.Ground("first")));
		CHECK(AFossilHuntDialog::GetCurrentGround() != nullptr);
		park.GetState().RemoveSelf();
		CHECK(AFossilHuntDialog::GetCurrentGround() == nullptr);
		park.Open();
		CHECK(GuiSystem::IsVisible(*park.m_pWorld));
	}
}
