#include "game/AFeatureInfo.h"
#include "game/ASelectState.h"
#include "game/AUnitComponent.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitOrders.h"
#include "game/AUnitOrdersState.h"
#include "game/AUnitRepairPopup.h"
#include "game/GuiSystem.h"
#include "game/ScrollingFixture.h"

using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::Name;
using Toshi::TVector3;

#if JPOG_TEST_TERRAIN
namespace
{

struct SelectFixture : jpog::test::ScrollingFixture
{
	explicit SelectFixture(const char* folderName) : ScrollingFixture(folderName)
	{
		if (!AUnitComponent::m_sClass.IsStaticInitialised())
			AUnitComponent::InitialiseAllToshiStatics(); // the components' accessors
		GuiSystem::LoadFiles(m_oGui, folder, "",
		                     GuiSystem::Dialog("AUnitRepairPopup") +
		                         GuiSystem::Widget("PGUIDialog", "RepairCost", "Label"));
		jpog::test::g_pGuiInterface = m_oGui.m_pInterface;
		access = std::make_unique<jpog::test::GuiSystemAccess>(m_oGui);
		g_oStates.guiSystem = &GetSystem();
		g_oStates.getDialog = [this](const char* name) { return GetSystem().GetSkuDialog(name); };
		g_oStates.getGameDialog = [this](const Toshi::TClass* dialogClass)
		{ return GetSystem().GetCachedGameDialog(dialogClass); };
		GetSystem().SetupGUIMenus();

		jpog::test::UnitManagerAccess::CreateDiseaseManager(*manager); // dialogs show what it knows
		allowed.m_fnIsAllowed = &AUnit::IsOrderAllowed_Info;
		first = &CreateBuilding(FILE);
		second = &CreateBuilding(FILE, TVector3(0.0f, 0.0f, 1.0f), TVector3(50.0f, 0.0f, 20.0f));
		first->m_pOrders = second->m_pOrders = &orders;
	}
	~SelectFixture()
	{
		while (&m_oStates->GetCurrentGameState() != m_pState)
			m_oStates->GetCurrentGameState().RemoveSelf();
		AParkManager::GetUnitSelection()->SetSelectedUnit(nullptr);
		access->m_oSystem.FlushDialogCaches();
		access.reset();
		g_oStates.guiSystem = nullptr;
		g_oStates.getDialog = {};
		g_oStates.getGameDialog = {};
		jpog::test::g_pGuiInterface = nullptr;
	}

	AGUISystem& GetSystem() const { return access->m_oSystem; }
	void AddOrder(int type, const char* name, AUnitOrder::Hack& functions)
	{
		jpog::GetFeatureInfo().SetFeatureAllowed(Name(name), true);
		orders.AddOrder(static_cast<AUnitOrder::Type>(type), Name(name), GuiSystem::Text(name), GuiSystem::Text(name),
		                functions);
	}
	static std::string GetLabel(ARootState& state, int button)
	{
		const Toshi::TLString& label = jpog::HudView{state.GetHUDState()}.GetLabel(button);
		return Toshi::TCString(label.GetLocalisedString()).GetString(0);
	}
	static bool Do(ARootState& state, AGUICommands::eSimJPCommandEnum command)
	{
		return state.ProcessCommand(command, nullptr);
	}

	static constexpr const char* FILE = "Traits { Health = 200; }\nFlags { UnitFlags = 8201; }\n";

	std::unique_ptr<jpog::test::GuiSystemAccess> access;
	jpog::test::TestOrders orders;
	AUnitOrder::Hack forbidden = {nullptr, static_cast<AUnitOrder::Hack::Function>(&AnimatedBuilding::CountOrder)};
	AUnitOrder::Hack allowed = forbidden;
	AnimatedBuilding* first;
	AnimatedBuilding* second;
};

} // namespace

TEST_SUITE("ASelectState")
{
	TEST_CASE("the buttons give the unit orders")
	{
		SelectFixture park("jpog_select_orders");
		auto* state = new ASelectState(jpog::GetUnitProxy(*park.first));
		CHECK(park.first->GetTypeInfo()->BeenSelected());
		park.m_pState->TransferControl(state);
		CHECK(state->GetHUDState().GetHUD() == static_cast<AGUIGameHUD::HUDComponents>(0x59F4B));
		CHECK_FALSE(park.Do(*state, AGUICommands::COMMAND_CONTEXT2)); // there are no orders

		park.AddOrder(0x20, "Order_Forbidden", park.forbidden);
		park.AddOrder(0x20, "Order_Third", park.allowed);
		park.AddOrder(0x23, "Order_Second", park.allowed);
		park.AddOrder(0x22, "Order_Fourth", park.forbidden);
		state->OnUpdate(0.0625f);
		CHECK(park.GetLabel(*state, 2) == "Order_Third"); // the first update looks at once
		CHECK(park.GetLabel(*state, 1) == "Order_Second");
		CHECK(park.Do(*state, AGUICommands::COMMAND_CONTEXT2));
		CHECK(park.first->m_iOrderCount == 1);
		CHECK(park.Do(*state, AGUICommands::COMMAND_CONTEXT3));
		CHECK(park.first->m_iOrderCount == 2);
		CHECK_FALSE(park.Do(*state, AGUICommands::COMMAND_CONTEXT4));
		CHECK(park.first->m_iOrderCount == 2);

		park.AddOrder(0x22, "Order_Late", park.allowed);
		state->OnUpdate(0.0625f);
		CHECK_FALSE(park.Do(*state, AGUICommands::COMMAND_CONTEXT4)); // not yet looked again
		state->OnUpdate(0.0625f);
		CHECK(park.Do(*state, AGUICommands::COMMAND_CONTEXT4));
		CHECK(park.first->m_iOrderCount == 3);
	}

	TEST_CASE("other units, the menu and the HUD")
	{
		SelectFixture park("jpog_select_commands");
		AUnitSelection& selection = *AParkManager::GetUnitSelection();
		auto* state = new ASelectState(jpog::GetUnitProxy(*park.first));
		park.m_pState->TransferControl(state);
		CHECK(park.Do(*state, AGUICommands::COMMAND_NEXT_SELECTION));
		CHECK(state->GetSelectedUnit() == park.second);
		CHECK(selection.GetSelectedUnit() == park.second);
		CHECK(park.Do(*state, AGUICommands::COMMAND_PREV_SELECTION));
		CHECK(state->GetSelectedUnit() == park.first);

		AGUISystem& gui = park.GetSystem();
		CHECK(gui.IsHUDVisible());
		CHECK(park.Do(*state, AGUICommands::COMMAND_TOGGLE_HUD));
		CHECK_FALSE(gui.IsHUDVisible());

		// Without orders there is no menu.
		park.Do(*state, AGUICommands::COMMAND_MENU);
		CHECK(&park.m_oStates->GetCurrentGameState() == state);
		park.AddOrder(0x20, "Order_Third", park.allowed);
		CHECK(park.Do(*state, AGUICommands::COMMAND_MENU));
		CHECK(gui.IsHUDVisible()); // for the next state
		CHECK(park.m_oStates->GetCurrentGameState().IsA(AUnitOrdersState::m_sClass));
		park.m_oStates->GetCurrentGameState().RemoveSelf();

		// Leaving keeps the HUD as it is.
		CHECK(park.Do(*state, AGUICommands::COMMAND_TOGGLE_HUD));
		park.Do(*state, AGUICommands::COMMAND_BACK);
		CHECK(&park.m_oStates->GetCurrentGameState() == park.m_pState);
		CHECK_FALSE(gui.IsHUDVisible());
		gui.SetHUDVisible(true);
		CHECK(ASelectState::m_sClass.CreateObject() == nullptr);
	}
}

TEST_SUITE("AUnitInfoState")
{
	TEST_CASE("a unit with a dialog")
	{
		SelectFixture park("jpog_info_dialog");
		park.AddOrder(0x43, "Order_Second", park.allowed);
		auto* state = new AUnitInfoState(jpog::GetUnitProxy(*park.first), &AUnitRepairPopup::m_sClass);
		AUnitDialog* dialog = state->GetActiveDialog();
		REQUIRE(dialog != nullptr);
		CHECK(dialog->IsA(AUnitRepairPopup::m_sClass));
		park.m_pState->TransferControl(state);
		CHECK(state->GetHUDState().GetHUD() == static_cast<AGUIGameHUD::HUDComponents>(0x4414B));
		CHECK(GuiSystem::IsVisible(*dialog->GetGUIDialog()));

		CHECK(park.GetLabel(*state, 1) == "Order_Second");
		CHECK(park.Do(*state, AGUICommands::COMMAND_CONTEXT2));
		CHECK(park.first->m_iOrderCount == 1);
		CHECK_FALSE(park.Do(*state, AGUICommands::COMMAND_CONTEXT3));
		CHECK(park.Do(*state, AGUICommands::COMMAND_TOGGLE_HUD)); // does nothing here
		CHECK(park.GetSystem().IsHUDVisible());
		CHECK(park.Do(*state, AGUICommands::COMMAND_CANCEL));
		CHECK(&park.m_oStates->GetCurrentGameState() == park.m_pState);
		CHECK(dialog->GetGUIDialog()->GetParentWidget() == nullptr);
	}
}
#endif
