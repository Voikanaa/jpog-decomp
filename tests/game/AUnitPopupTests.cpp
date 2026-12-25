#include "game/ACommonBuildingComponent.h"
#include "game/ADialogField.h"
#include "game/ADiseaseManager.h"
#include "game/AFeatureInfo.h"
#include "game/AUnitComponent.h"
#include "game/AUnitOrders.h"
#include "game/AUnitOrdersPopup.h"
#include "game/AUnitRangerDepotVaccineDialog.h"
#include "game/AUnitRepairPopup.h"
#include "game/AUnitStaffDialog.h"
#include "game/BuildingFixture.h"
#include "game/PopupGui.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

using jpog::test::Name;
using jpog::test::PopupGui;
using Toshi::TGUIWidget;

namespace
{

std::string GetDialogs()
{
	std::string text = PopupGui::Style("tActionButton", "PGUIPushButton");
	for (const char* name : {"AUnitRepairPopup", "AUnitCleanPopup"})
		text += PopupGui::Dialog(name) + PopupGui::Widget("PGUIDialog", "RepairCost", "Label") +
		        PopupGui::Widget("PGUIDialog", "CleanPriority", "Label");
	text += PopupGui::Dialog("Staff") + PopupGui::Dialog("AUnitOrdersPopup") +
	        PopupGui::Widget("PGUIDialog", "ButtonBucket", "Label") + PopupGui::Dialog("AUnitRangerDepotVaccinePopup");
	for (int i = 1; i <= 6; ++i)
		for (const char* name : {"VaccineIcon", "VaccineName"})
			text += PopupGui::Widget("PGUIDialog", (name + std::to_string(i)).c_str(), "Label");
	return text;
}

struct PopupPark : jpog::test::BuildingFixture
{
	PopupPark() : BuildingFixture("jpog_unit_popups"), gui(folder, GetDialogs())
	{
		if (!AUnitComponent::m_sClass.IsStaticInitialised())
			AUnitComponent::InitialiseAllToshiStatics(); // the components' accessors
		jpog::test::UnitManagerAccess::CreateDiseaseManager(*manager);
		building = &CreateBuilding("Traits { Health = 200; }\nFlags { UnitFlags = 8192; }\n");
	}

	jpog::test::StateStack states;
	PopupGui gui;
	AnimatedBuilding* building;
};

struct DialogView : AGameDialog
{
	static std::vector<std::string> GetFields(AGameDialog& dialog)
	{
		std::vector<std::string> names;
		auto& fields = dialog.*(&DialogView::m_oFields);
		for (ADialogField* field = fields.Begin(); field != fields.End(); field = field->Next())
			names.push_back(field->GetVarName().GetCString().GetString(0));
		return names;
	}
};

using Names = std::vector<std::string>;

} // namespace

TEST_SUITE("AUnitDialog")
{
	TEST_CASE_FIXTURE(PopupPark, "repairing, cleaning and the staff")
	{
		AUnitRepairPopup repair;
		CHECK(repair.GetGUIDialog() == gui.FindDialog("AUnitRepairPopup"));
		CHECK(repair.GetLocation() == AGUISystem::DIALOG_POPUP);
		CHECK(DialogView::GetFields(repair) == Names{"RepairCost"});

		AUnitCleanPopup clean;
		CHECK(clean.GetGUIDialog() == gui.FindDialog("AUnitCleanPopup"));
		CHECK(clean.GetLocation() == AGUISystem::DIALOG_POPUP);
		CHECK(DialogView::GetFields(clean) == Names{"RepairCost", "CleanPriority"});

		AUnitStaffDialog staff("Staff");
		CHECK(staff.GetGUIDialog() == gui.FindDialog("Staff"));
		CHECK(staff.GetLocation() == AGUISystem::DIALOG_RIGHT);
		CHECK(staff.Create());
		staff.AttachUnit(jpog::GetUnitProxy(*building));
		CHECK(AUnitStaffDialog::m_sClass.CreateObject() == nullptr);
	}

	TEST_CASE_FIXTURE(PopupPark, "the vaccines that are found are lit")
	{
		AUnitRangerDepotVaccineDialog dialog;
		REQUIRE(dialog.Create());
		CHECK(dialog.GetLocation() == AGUISystem::DIALOG_CENTER);
		const auto isLit = [&](const char* name, int disease)
		{
			return dialog.GetGUIDialog()
			    ->FindNamedChild((name + std::to_string(disease)).c_str())
			    ->IsState(TGUIWidget::STATE_ENABLED);
		};
		for (int disease = 1; disease < DISEASE_COUNT; ++disease)
		{
			CHECK_FALSE(isLit("VaccineIcon", disease));
			CHECK_FALSE(isLit("VaccineName", disease));
		}
		manager->GetDiseaseManager()->FoundVaccine(DISEASE_RABIES);
		dialog.ForceUpdateFields();
		for (int disease = 1; disease < DISEASE_COUNT; ++disease)
		{
			CHECK(isLit("VaccineIcon", disease) == (disease == DISEASE_RABIES));
			CHECK(isLit("VaccineName", disease) == (disease == DISEASE_RABIES));
		}
	}

	TEST_CASE_FIXTURE(PopupPark, "a button for every order")
	{
		AUnitOrdersPopup dialog;
		REQUIRE(dialog.Create());
		CHECK(dialog.GetLocation() == AGUISystem::DIALOG_RIGHT);
		TGUIWidget& bucket = *dialog.GetGUIDialog()->FindNamedChild("ButtonBucket");
		REQUIRE(bucket.GetChildCount() == 8);

		jpog::test::TestOrders orders;
		AUnitOrder::Hack forbidden = {nullptr, static_cast<AUnitOrder::Hack::Function>(&AnimatedBuilding::CountOrder)};
		AUnitOrder::Hack allowed = forbidden;
		allowed.m_fnIsAllowed = &AUnit::IsOrderAllowed_Info;
		const auto add = [&](AUnitOrder::Type type, const char* name, AUnitOrder::Hack& functions)
		{
			const Toshi::TLString label = Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(name));
			jpog::GetFeatureInfo().SetFeatureAllowed(Name(name), true);
			orders.AddOrder(type, Name(name), label, label, functions);
		};
		add(AUnitOrder::TYPE_COMMAND, "Order_Orders", allowed); // opens the menu with the others, so not in it
		add(AUnitOrder::TYPE_ORDERS, "Sleep", forbidden);
		add(AUnitOrder::TYPE_ORDERS, "Move", allowed);
		add(AUnitOrder::TYPE_ORDERS, "Sell", allowed);
		building->m_pOrders = &orders;
		dialog.AttachUnit(jpog::GetUnitProxy(*building));

		std::vector<PGUIButton*> buttons;
		for (int i = 0; i < 8; ++i)
			buttons.push_back(static_cast<PGUIButton*>(bucket.FindIndexedChild(i)));
		const char* const names[] = {"Sleep", "Move", "Sell"};
		for (int i = 0; i < 8; ++i)
		{
			CHECK(buttons[i]->IsState(TGUIWidget::STATE_VISIBLE) == (i < 3));
			if (i < 3)
				CHECK(PopupGui::GetText(*buttons[i]) == names[i]);
		}
		CHECK_FALSE(buttons[0]->IsState(TGUIWidget::STATE_ENABLED));
		CHECK(buttons[1]->IsState(TGUIWidget::STATE_ENABLED));
		CHECK(dialog.GetGUIDialog()->GetDefaultFocus() == buttons[1]);
		CHECK(dialog.GetGUIDialog()->GetFocusNeighbour(buttons[0], TGUIWidget::NEIGHBOUR_UP) == buttons[7]);
		CHECK(dialog.GetGUIDialog()->GetFocusNeighbour(buttons[7], TGUIWidget::NEIGHBOUR_DOWN) == buttons[0]);

		Toshi::TGUIActionEvent event{};
		buttons[2]->GetActionEmitter()->Throw(&event);
		CHECK(building->m_iOrderCount == 1);
		buttons[3]->GetActionEmitter()->Throw(&event); // has no order
		CHECK(building->m_iOrderCount == 1);
		building->m_pOrders = nullptr;
	}
}
