#include "game/AArtifactPlacementState.h"
#include "game/ABuildPlacementState.h"
#include "game/ABuildPreviewPopup.h"
#include "game/ADemolishState.h"
#include "game/AFeatureInfo.h"
#include "game/AGUIRenderModel.h"
#include "game/AGameMenuState.h"
#include "game/AParkManagerDialogState.h"
#include "game/APathLayingState.h"
#include "game/ASelectState.h"
#include "game/ATerraformPreset.h"
#include "game/AWallAddonPlacementState.h"
#include "game/AWallLayingState.h"
#include "game/GuiSystem.h"
#include "game/PlacementPark.h"
#include "toshi/render/TSceneObject.h"

#if JPOG_TEST_TERRAIN
namespace
{

using Commands = AGUICommands;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::Name;
using Toshi::TGUIWidget;
using Toshi::TVector3;

const char* const MENUS = "menu[Fences] {\ncommand = GotoParkEntrance;\ncommand = BuildParkEntrance;\n"
                          "command = GotoChopper;\ncommand = GotoSafari;\ncommand = EmergencyOn;\n"
                          "command = EmergencyOff;\ncommand = road;\ncommand = bin;\ncommand = Lake;\n"
                          "command = Flatten;\ncommand = Demolish;\ncommand = Freeform;\ncommand = Something;\n"
                          "unit = hut;\nunit = scene;\nunit = vent;\nunit = wt2sct90;\nunit = lurecrn;\n"
                          "unit = welccntr;\n}\n";

struct MenuPark : jpog::test::PlacementPark
{
	explicit MenuPark(const char* folderName) : PlacementPark(folderName)
	{
		for (const char* model :
		     {"palm", "fern", "curpost", "cursec90"}) // trees on the tower, and the cursors for fences
			folder.Write((std::string("Data/Models/") + model + ".tmd").c_str(),
			             jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		Write("hut", 2, 2, 300, "",
		      "UnitSpecific { UnitsAllowed = 1; }\nUnit { Help = \"0x1401\"; }\nTraits { CenterHeight = 3.0; "
		      "CamRadius = 20.0; }\n");
		Write("scene", 2, 2, 5000, "", "PreviewScene { }\n");
		Write("vent", 2, 2, 150,
		      "CentreOffset = { 0, 0, -4 }; NumWallPoints = 2; WallPoint[ 0 ] { PosX = 0; PosY = 1; }\n"
		      "WallPoint[ 1 ] { PosX = 1; PosY = 1; }");
		for (const char* name : {"welccntr", "rgrcopt", "jeep", "lurecrn", "road", "bin"})
			Write(name, 1, 1, 100, "");
		GuiSystem::LoadFiles(
		    m_oGui, folder, MENUS,
		    GuiSystem::Dialog("BuildingInfoPanel") + GuiSystem::Widget("PGUIDialog", "Preview", "Label") +
		        GuiSystem::Widget("PGUIDialog", "Help", "Label") + GuiSystem::Widget("PGUIDialog", "Cost", "Label") +
		        GuiSystem::Widget("PGUIDialog", "Count", "Label") + GuiSystem::Dialog("AMessagePopup") +
		        GuiSystem::Widget("PGUIDialog", "Heading", "Label") +
		        GuiSystem::Widget("PGUIDialog", "Message", "Label") +
		        GuiSystem::Widget("PGUIDialog", "ButtonBox", "Label") +
		        GuiSystem::Widget("PGUIPushButton", "Button1", "CurrentItem") +
		        GuiSystem::Widget("PGUIPushButton", "Button2", "CurrentItem") +
		        GuiSystem::Widget("PGUIPushButton", "Button3", "CurrentItem") +
		        GuiSystem::Widget("PGUIPushButton", "Button4", "CurrentItem"));
		LoadMenuTexts();
		jpog::test::g_pGuiInterface = m_oGui.m_pInterface;
		m_pAccess = std::make_unique<jpog::test::GuiSystemAccess>(m_oGui);
		g_oStates.guiSystem = &GetSystem();
		g_oStates.renderer = &renderer;
		g_oStates.getDialog = [this](const char* name) { return GetSystem().GetSkuDialog(name); };
		g_oStates.getGameDialog = [this](const Toshi::TClass* dialogClass)
		{ return GetSystem().GetCachedGameDialog(dialogClass); };
		GetSystem().SetupGUIMenus();
		jpog::GetFeatureInfo().ClearAll();
	}
	~MenuPark()
	{
		while (&m_oStates->GetCurrentGameState() != m_pState)
			m_oStates->GetCurrentGameState().RemoveSelf();
		GetSystem().FlushDialogCaches();
		CHECK(g_oStates.renderObjects.empty());
		m_pAccess.reset();
		g_oStates.guiSystem = nullptr;
		jpog::test::g_pGuiInterface = nullptr;
	}

	void LoadMenuTexts()
	{
		std::ofstream file(folder.Get() / "english.txt", std::ios::binary);
		file << "\xFF\xFE";
		for (const char letter : std::string(
		         "Menu_Start \"Start\";\nMenu_ParkManager \"ParkManager\";\nMenu_ParkManager_Toolbar \"Toolbar\";\n"
		         "Menu_Fences \"Fences\";\n5220 \"no fences\";\n8250 \"too expensive\";\n8252 \"too many\";\n"))
			file << letter << '\0';
		file.close();
		Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
		REQUIRE(locale->LoadInfo("local:locales.txt"));
		locale->ChangeLocale("English");
	}

	AGUISystem& GetSystem() const { return m_pAccess->m_oSystem; }
	AGUIMenuItem& Find(const char* command)
	{
		AGUIMenuItem* item = GetSystem().GetMenu()->FindItemByCommand(Name(command), true);
		REQUIRE(item != nullptr);
		return *item;
	}
	// The menu, which starts on the next frame.
	AGameMenuState& Open()
	{
		auto* state = new AGameMenuState(Name("Fences"));
		m_oStates->TransferControl(state);
		m_oStates->OnUpdate(0.1f);
		REQUIRE(&m_oStates->GetCurrentGameState() == state);
		REQUIRE(GetSystem().GetMenu()->IsInvoked());
		return *state;
	}
	void Select(const char* command) { GetSystem().GetMenu()->SetSelectedItem(&Find(command)); }
	// As the menu does when the player uses an item; gives the state that is there then.
	ARootState& Use(const char* command)
	{
		Select(command);
		Toshi::TGUIActionEvent event{};
		GetSystem().GetMenu()->GetCloseEmitter()->Throw(&event);
		return m_oStates->GetCurrentGameState();
	}
	bool IsAccepted(const char* command)
	{
		PGUIMenuTree::PreSelectionEvent event{};
		event.m_pItem = &Find(command);
		event.m_bAccepted = true;
		GetSystem().GetMenu()->GetPreSelectionEmitter()->Throw(&event);
		return event.m_bAccepted;
	}
	bool IsShown(const char* command) { return (Find(command).GetState() & TGUIWidget::STATE_VISIBLE) != 0; }
	bool IsEnabled(const char* command) { return (Find(command).GetState() & TGUIWidget::STATE_ENABLED) != 0; }
	ABuildPreviewPopup& GetPreview()
	{
		return static_cast<ABuildPreviewPopup&>(*GetSystem().GetCachedGameDialog(&ABuildPreviewPopup::m_sClass));
	}
	bool IsPreviewShown() { return GuiSystem::IsVisible(*GetPreview().GetGUIDialog()); }
	AUnit* Create(const char* type, float x, float z)
	{
		return AUnitManager::GetUnitManager()->CreateUnit(type, TVector3(x, 0.0f, z), TVector3::VEC_POSZ);
	}
	// Whether using the item gives a state of the class in the menu's place.
	template <class State> bool Opens(const char* command)
	{
		Open();
		ARootState& state = Use(command);
		const bool isRight = state.IsA(State::m_sClass) && state.GetParent() == m_pState;
		if (&state != m_pState)
			state.RemoveSelf();
		return isRight;
	}

	std::unique_ptr<jpog::test::GuiSystemAccess> m_pAccess;
};

} // namespace

TEST_SUITE("AGameMenuState")
{
	TEST_CASE("shows what the player can do now")
	{
		MenuPark park("jpog_menu_items");
		AGameMenuState& state = park.Open();
		CHECK(state.GetHUDState().GetHUD() == static_cast<AGUIGameHUD::HUDComponents>(0x4B));
		CHECK_FALSE(park.IsShown("GotoParkEntrance"));
		CHECK(park.IsShown("BuildParkEntrance"));
		CHECK_FALSE(park.IsEnabled("GotoChopper"));
		CHECK_FALSE(park.IsEnabled("GotoSafari"));
		// There is no emergency in a closed park.
		CHECK(park.IsShown("EmergencyOn"));
		CHECK_FALSE(park.IsShown("EmergencyOff"));
		CHECK_FALSE(park.IsEnabled("EmergencyOn"));
		state.RemoveSelf();

		park.Create("rgrcopt", 40.0f, 40.0f);
		park.Create("jeep", 60.0f, 60.0f);
		park.park.SetParkState(AParkManager::PARK_EMERGENCY);
		park.Open().RemoveSelf();
		CHECK(park.IsEnabled("GotoChopper"));
		CHECK(park.IsEnabled("GotoSafari"));
		CHECK_FALSE(park.IsShown("EmergencyOn"));
		CHECK(park.IsShown("EmergencyOff"));
		CHECK(park.IsEnabled("EmergencyOff"));

		jpog::GetFeatureInfo().SetFeatureAvailable(Name("GotoChopper"), false);
		park.Open().RemoveSelf();
		CHECK_FALSE(park.IsEnabled("GotoChopper"));
		CHECK_FALSE(park.IsEnabled("GotoSafari")); // a bug of the original
	}

	TEST_CASE("shows a building before it is built")
	{
		MenuPark park("jpog_menu_preview");
		AGameMenuState& state = park.Open();
		CHECK_FALSE(park.IsPreviewShown());
		park.Select("road");
		CHECK_FALSE(park.IsPreviewShown());
		CHECK(park.IsAccepted("road"));

		park.Select("hut");
		CHECK(park.IsPreviewShown());
		ABuildPreviewPopup& preview = park.GetPreview();
		CHECK(GuiSystem::GetText(*preview.GetCostLabel()) == "300");
		CHECK(GuiSystem::GetText(*preview.GetCountLabel()) == "0/1");
		CHECK(park.GetHint(state).empty());
		CHECK(park.IsAccepted("hut"));
		Toshi::TLightingNode& light = *preview.GetPreviewRenderer()->GetLight(0);
		CHECK(light.GetAmbientColour().x == 0.25f);
		CHECK(light.GetAmbientColour().y == 0.5f);
		CHECK(light.GetAmbientColour().z == 0.75f);
		CHECK(light.GetAmbientColour().w == 0.0f);

		// The menu looks again after five seconds.
		park.Create("hut", 40.0f, 40.0f);
		state.OnUpdate(3.0f);
		CHECK(GuiSystem::GetText(*preview.GetCountLabel()) == "0/1");
		state.OnUpdate(3.0f);
		CHECK(GuiSystem::GetText(*preview.GetCountLabel()) == "1/1");
		CHECK(park.GetHint(state) == "too many");
		CHECK_FALSE(park.IsAccepted("hut"));
		CHECK(light.GetAmbientColour().x == 1.0f);
		CHECK(light.GetAmbientColour().y == 0.0f);

		park.Select("scene");
		CHECK(GuiSystem::GetText(*preview.GetCostLabel()) == "5000");
		CHECK(GuiSystem::GetText(*preview.GetCountLabel()).empty()); // as many as the player likes
		CHECK(park.GetHint(state) == "too expensive");
		CHECK_FALSE(park.IsAccepted("scene"));

		state.RemoveSelf();
		CHECK_FALSE(park.GetSystem().GetMenu()->IsInvoked());
	}

	TEST_CASE("vents need fences")
	{
		MenuPark park("jpog_menu_vents");
		AGameMenuState& state = park.Open();
		park.Select("vent");
		CHECK(park.GetHint(state) == "no fences");
		CHECK_FALSE(park.IsAccepted("vent"));
	}

	TEST_CASE("starts the state for each item")
	{
		MenuPark park("jpog_menu_states");
		CHECK(park.Opens<APathLayingState>("road"));
		CHECK(park.Opens<ATerraformPreset>("Lake"));
		CHECK(park.Opens<ATerraformPreset>("Flatten"));
		CHECK(park.Opens<ADemolishState>("Demolish"));
		CHECK(park.Opens<ABuildPlacementState>("BuildParkEntrance"));
		CHECK(park.Opens<ABuildPlacementState>("hut"));
		CHECK(park.Opens<AArtifactPlacementState>("lurecrn"));
		CHECK(park.Opens<AWallLayingState>("wt2sct90"));
		CHECK(park.Opens<AWallAddonPlacementState>("vent"));

		// The roads of this park have no bins, so that the state for them ends at once.
		park.Open();
		CHECK(&park.Use("bin") == park.m_pState);
		AGameMenuState& state = park.Open();
		CHECK(&park.Use("Freeform") == &state); // nothing happens
		CHECK(&park.Use("Something") == park.m_pState);
	}

	TEST_CASE("goes to the closest unit")
	{
		MenuPark park("jpog_menu_goto");
		park.Open();
		CHECK(&park.Use("GotoChopper") == park.m_pState); // there is none
		park.Create("rgrcopt", 40.0f, 40.0f);
		CHECK(park.Opens<ASelectState>("GotoChopper"));
	}

	TEST_CASE("asks before an emergency")
	{
		MenuPark park("jpog_menu_emergency");
		AGameMenuState& state = park.Open();
		ARootState& refusal = park.Use("EmergencyOn");
		CHECK(refusal.IsA(AMessagePopupState::m_sClass));
		static_cast<AMessagePopupState&>(refusal).OnSelection(Commands::COMMAND_BACK);
		CHECK(&park.m_oStates->GetCurrentGameState() == &state);
		CHECK(park.park.manager.GetParkState() == AParkManager::PARK_CLOSED);

		park.park.SetParkState(AParkManager::PARK_OPEN);
		static_cast<AMessagePopupState&>(park.Use("EmergencyOn")).OnSelection(Commands::COMMAND_NO);
		CHECK(&park.m_oStates->GetCurrentGameState() == park.m_pState);
		CHECK_FALSE(park.park.manager.IsEmergencyMode());

		park.Open();
		static_cast<AMessagePopupState&>(park.Use("EmergencyOn")).OnSelection(Commands::COMMAND_YES);
		CHECK(&park.m_oStates->GetCurrentGameState() == park.m_pState);
		CHECK(park.park.manager.IsEmergencyMode());
	}
}
#endif
