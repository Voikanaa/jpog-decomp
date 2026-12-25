#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/APlayerInfo.h"
#include "game/AResearchManager.h"
#include "game/AUnitBuildingDialog.h"
#include "game/AUnitComponent.h"
#include "game/BuildingFixture.h"
#include "game/PopupGui.h"
#include "game/TestUnit.h"

using jpog::test::PopupGui;
using Toshi::TLString;

namespace
{

const char* const RESEARCH = "Laser { effect[UpgradeUnit] { unit = tower; icon = Box; } time = 1; price = 1; "
                             "category = Genetics; icon = Box; }\n"
                             "Other { effect[UpgradeUnit] { unit = shop; icon = Box; } time = 1; price = 1; "
                             "category = Genetics; icon = Box; }\n";

std::string GetDialogs()
{
	std::string text = PopupGui::Dialog("AnimatedBuildingDialog");
	for (const char* name : {"Heading", "Identifier", "Health", "UpgradePanel"})
		text += PopupGui::Widget("PGUIDialog", name, "Label");
	return text + PopupGui::Dialog("Special");
}

struct DialogPark : jpog::test::BuildingFixture
{
	DialogPark() : BuildingFixture("jpog_unit_dialog"), gui(folder, GetDialogs())
	{
		if (!AUnitComponent::m_sClass.IsStaticInitialised())
			AUnitComponent::InitialiseAllToshiStatics(); // the components' accessors
		std::string text = "FloatConstants { BuildingRepairCostProportion = 0.5; }\n";
		folder.Write("Data/Constant.ini", jpog::test::Bytes(text.begin(), text.end()));
		AConstants::Initialise();
		text = RESEARCH;
		folder.Write("Data/Research.ini", jpog::test::Bytes(text.begin(), text.end()));
		folder.Write("Data/Awards.ini", jpog::test::Bytes());
		building = &CreateBuilding("Traits { Health = 200; BuildCost = 1000; }\nFlags { UnitFlags = 8192; }\n"
		                           "Dialog { Field[Health] { type = ADialogLabelField; } }\n");
		REQUIRE(AParkManager::GetResearchManager()->Create());
		health = building->GetCommonBuildingComponent();
		AParkManager::GetPlayerInfo()->SetInitialMoney(400);
		jpog::test::g_oStates.fieldManager = &transforms;
	}

	std::string GetText(const char* widget)
	{
		return PopupGui::GetText(*gui.FindDialog("AnimatedBuildingDialog")->FindNamedChild(widget));
	}
	bool IsPopupShown() { return states->GetCurrentGameState().IsA(AMessagePopupState::m_sClass); }
	int GetMoney() { return AParkManager::GetPlayerInfo()->GetPlayerMoney(); }

	jpog::test::StateStack states;
	PopupGui gui;
	ADialogFieldManager transforms;
	AnimatedBuilding* building;
	ACommonBuildingComponent* health;
};

} // namespace

TEST_SUITE("AUnitDialog")
{
	TEST_CASE_FIXTURE(DialogPark, "the values of a unit")
	{
		AUnitBuildingDialog dialog(building->GetTypeInfo());
		CHECK(dialog.GetGUIDialog() == gui.FindDialog("AnimatedBuildingDialog")); // by the class
		CHECK(dialog.GetLocation() == AGUISystem::DIALOG_CENTER);
		REQUIRE(dialog.Create());
		CHECK(dialog.GetGUIDialog()->FindNamedChild("UpgradePanel")->GetChildCount() == 1); // the other isn't for it

		health->SetHealth(150);
		dialog.AttachUnit(jpog::GetUnitProxy(*building));
		CHECK(GetText("Health") == "150");
		CHECK(GetText("Identifier").find('/') != std::string::npos);
		health->SetHealth(140);
		dialog.ForceUpdateFields();
		CHECK(GetText("Health") == "140");
		dialog.DetachUnit();
		health->SetHealth(130);
		dialog.ForceUpdateFields();
		CHECK(GetText("Health") == "140");
		CHECK(dialog.ProcessCommand(AGUICommands::COMMAND_TAC_MAP_ACTIVATE, nullptr));
		CHECK_FALSE(dialog.ProcessCommand(AGUICommands::COMMAND_CLOSE, nullptr));
	}

	TEST_CASE_FIXTURE(DialogPark, "a dialog that the type names")
	{
		jpog::test::WriteUnit(
		    folder, "hut.ini",
		    "Unit { TClass = AnimatedBuilding; GUIDialog = Special; }\nAnimations { Model = tower; }\n");
		AUnit* hut = manager->CreateUnit("hut", Toshi::TVector3(50.0f, 0.0f, 20.0f), Toshi::TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(hut != nullptr);
		AUnitDialog dialog(hut->GetTypeInfo(), AGUISystem::DIALOG_RIGHT);
		CHECK(dialog.GetGUIDialog() == gui.FindDialog("Special"));
		CHECK(dialog.GetLocation() == AGUISystem::DIALOG_RIGHT);
		CHECK(dialog.Create());
		CHECK_FALSE(AUnitDialog().Create()); // none
	}

	TEST_CASE_FIXTURE(DialogPark, "a damaged building can be repaired")
	{
		AUnitBuildingDialog dialog(building->GetTypeInfo());
		REQUIRE(dialog.Create());
		dialog.AttachUnit(jpog::GetUnitProxy(*building));
		dialog.OnUpdate(0.1f);
		CHECK_FALSE(IsPopupShown());
		dialog.ShowMaintenancePopup(false); // the player asked
		CHECK(IsPopupShown());
		CHECK_FALSE(gui.Find("Button2").IsVisible());
		gui.Press("Button1");
		CHECK_FALSE(IsPopupShown());

		// 1000 * 0.5 * 50 / 200
		health->SetHealth(150);
		dialog.OnDeactivate();
		dialog.OnUpdate(0.1f);
		REQUIRE(IsPopupShown());
		CHECK(gui.Find("Button2").IsVisible());
		gui.Press("Button2");
		CHECK(health->GetHealth() == 150);
		dialog.OnUpdate(0.1f); // asks only once
		CHECK_FALSE(IsPopupShown());
		dialog.ShowMaintenancePopup(true);
		gui.Press("Button1");
		CHECK(health->GetHealth() == 200);
		CHECK(GetMoney() == 275);

		// 450 are too much.
		health->SetHealth(20);
		dialog.ShowMaintenancePopup(true);
		REQUIRE(IsPopupShown());
		CHECK_FALSE(gui.Find("Button2").IsVisible());
		gui.Press("Button1");
		CHECK(health->GetHealth() == 20);
		CHECK(GetMoney() == 275);
	}
}
