#include "game/ADefaultState.h"
#include "game/AMessagePopupState.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/AUnitDinosaurDebugDialog.h"
#include "game/AUnitVaccinationOrderPopup.h"
#include "game/AVaccinateServiceTarget.h"
#include "game/ParkGui.h"
#include "game/TestDinosaur.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUIToggleButton.h"

using jpog::test::GuiSystem;
using Toshi::TGUIWidget;

namespace
{

const char* const VACCINES = "AUnitVaccinationOrderPopup";
const char* const NEEDS = "AUnitDinosaurDebugDialog";

std::string GetDialogs()
{
	REQUIRE(Toshi::TClass::Find("PGUISliderBar", nullptr) == &PGUISliderBar::m_sClass); // or the linker drops it
	REQUIRE(Toshi::TClass::Find("PGUIToggleButton", nullptr) == &PGUIToggleButton::m_sClass);
	std::string text =
	    "[style]\ntype = TGUIStyle;\nname = Toggle;\nwidget = PGUIToggleButton;\nparam = {ICON,LABEL};\n\n" +
	    GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Style("Button", "PGUIPushButton") +
	    GuiSystem::Dialog(VACCINES);
	const auto add = [&](const char* type, const std::string& name, const char* style)
	{ text += GuiSystem::Widget(type, name.c_str(), style); };
	for (int row = 1; row <= 6; ++row)
	{
		const std::string name = "Vaccine" + std::to_string(row);
		add("PGUIToggleButton", name + "Button", "Toggle");
		add("PGUIDialog", name + "Remaining", "Label");
		add("PGUIDialog", name + "Cost", "Label");
	}
	for (const char* name : {"VaccinateUnit", "VaccinateSpecies", "CancelButton"})
		add("PGUIPushButton", name, "Button");
	for (const char* name : {"UnitTotalCost", "UnitCostEquation", "SpeciesTotalCost", "SpeciesCostEquation"})
		add("PGUIDialog", name, "Label");
	text += GuiSystem::Dialog("AMessagePopup");
	for (const char* name : {"Heading", "Message", "ButtonBox"})
		add("PGUIDialog", name, "Label");
	for (const char* name : {"Button1", "Button2", "Button3", "Button4"})
		add("PGUIPushButton", name, "Button");
	text += GuiSystem::Dialog(NEEDS);
	for (const char* name : {"Heading", "Age", "Length", "Activity"})
		add("PGUIDialog", name, "Label");
	for (const char* name : {"Health", "Energy", "Hunger", "Thirst", "Waste", "Fatigue", "Socialise", "Stress"})
		add("PGUISliderBar", name, "Slider");
	add("PGUIPushButton", "Delete", "Button");
	return text;
}

// Deleting a dinosaur returns to this.
struct DefaultState : ARootState
{
	Toshi::TClass& GetClass() const override { return ADefaultState::m_sClass; }
};

struct OrderPark : jpog::test::ParkGui<jpog::test::DinosaurPark>
{
	OrderPark()
	    : ParkGui(GetDialogs(), {{"4135", "Yes"}, // 0x1027
	                             {"4136", "No"},
	                             {"4137", "%1 x %2"},
	                             {"4138", "%1 of %2 x %3"},
	                             {"13313", "Belly"},
	                             {"13315", "Ticks"},
	                             {"13318", "Rabies"}})
	{
	}
	// Opens the vaccines for a dinosaur.
	AUnitVaccinationOrderPopup& Ask(AUnit& unit)
	{
		auto& dialog = Open<AUnitVaccinationOrderPopup>();
		dialog.AttachUnit(jpog::GetUnitProxy(unit));
		dialog.OnActivate();
		return dialog;
	}
	void Find(DISEASE_TYPES vaccine) { units->GetDiseaseManager()->FoundVaccine(vaccine); }
	std::string GetName(int row) const
	{
		const TGUIWidget& button = ParkGui::Find(VACCINES, ("Vaccine" + std::to_string(row) + "Button").c_str());
		return Toshi::TCString(button.GetParameter(1).GetTLString().GetLocalisedString()).GetString(0);
	}
	bool IsChosen(int row) const
	{
		return ParkGui::Find(VACCINES, ("Vaccine" + std::to_string(row) + "Button").c_str())
		    .IsState(PGUIToggleButton::STATE_TOGGLED);
	}
	bool IsRowVisible(int row) const
	{
		const std::string name = "Vaccine" + std::to_string(row);
		const bool isVisible = IsVisible(VACCINES, (name + "Button").c_str());
		CHECK(IsVisible(VACCINES, (name + "Remaining").c_str()) == isVisible);
		CHECK(IsVisible(VACCINES, (name + "Cost").c_str()) == isVisible);
		return isVisible;
	}
	bool IsEnabled(const char* button) const
	{
		return ParkGui::Find(VACCINES, button).IsState(TGUIWidget::STATE_ENABLED);
	}
	std::string GetLabel(const char* widget) const { return GetText(VACCINES, widget); }
	void Slide(const char* slider, float value) const
	{
		Toshi::TGUIValueChangeEvent event(value);
		static_cast<PGUISliderBar&>(ParkGui::Find(NEEDS, slider)).GetValueEmitter()->Throw(&event);
	}
	float GetSlider(const char* slider) const
	{
		return static_cast<PGUISliderBar&>(ParkGui::Find(NEEDS, slider)).GetCurrentValue();
	}
	static int GetMoney() { return AParkManager::GetPlayerInfo()->GetPlayerMoney(); }
	static void SetMoney(int money)
	{
		AParkManager::GetPlayerInfo()->HaveCost(GetMoney() - money, APlayerInfo::MONEY_UPKEEP);
	}
};

} // namespace

TEST_SUITE("AUnitDinosaurOrderDialog")
{
	TEST_CASE("vaccines for a dinosaur and its species")
	{
		OrderPark park;
		TestDinosaur& first = park.Create("steg");
		TestDinosaur& second = park.Create("steg");
		park.Create("trex");
		auto& dialog = park.Ask(first);
		CHECK(dialog.GetLocation() == AGUISystem::DIALOG_POPUP);
		for (int row = 1; row <= 6; ++row)
			CHECK_FALSE(park.IsRowVisible(row));
		CHECK_FALSE(park.IsEnabled("VaccinateUnit"));
		CHECK_FALSE(park.IsEnabled("VaccinateSpecies"));

		park.Find(DISEASE_RABIES);
		dialog.OnActivate();
		park.Find(DISEASE_TICKS);
		second.Vaccinate(DISEASE_TICKS);
		dialog.OnActivate();
		CHECK(park.IsRowVisible(1));
		CHECK(park.IsRowVisible(2));
		CHECK_FALSE(park.IsRowVisible(3));
		CHECK(park.GetName(1) == "Rabies"); // in the order that they were found in
		CHECK(park.GetName(2) == "Ticks");
		CHECK(park.IsChosen(1));
		CHECK(park.GetLabel("Vaccine1Cost") == "1000");
		CHECK(park.GetLabel("Vaccine2Cost") == "400");
		CHECK(park.GetLabel("Vaccine2Remaining") == "No");
		CHECK(park.GetLabel("UnitTotalCost") == "1000");
		CHECK(park.GetLabel("UnitCostEquation") == "1 x 1000");
		CHECK(park.GetLabel("SpeciesTotalCost") == "2000");
		CHECK(park.GetLabel("SpeciesCostEquation") == "2 of 2 x 1000");

		park.Press(VACCINES, "Vaccine2Button");
		CHECK_FALSE(park.IsChosen(1));
		CHECK(park.IsChosen(2));
		CHECK(park.GetLabel("SpeciesCostEquation") == "1 of 2 x 400");
		CHECK(park.IsEnabled("VaccinateUnit"));

		// The other one has the vaccine, but the rest of its species doesn't.
		dialog.AttachUnit(jpog::GetUnitProxy(second));
		park.Press(VACCINES, "Vaccine2Button");
		CHECK(park.GetLabel("Vaccine2Remaining") == "Yes");
		CHECK_FALSE(park.IsEnabled("VaccinateUnit"));
		CHECK(park.IsEnabled("VaccinateSpecies"));
		CHECK(park.GetLabel("UnitTotalCost") == "0");
		dialog.DetachUnit();
	}

	TEST_CASE("the orders cost money")
	{
		OrderPark park;
		TestDinosaur& first = park.Create("steg");
		park.Create("steg");
		park.Create("trex");
		park.Find(DISEASE_TICKS);
		auto& targets = jpog::test::g_oRangers.GetTargets();
		AUnitVaccinationOrderPopup* dialog = &park.Ask(first);

		park.SetMoney(399);
		dialog->ProcessCommand(AGUICommands::COMMAND_VACCINATE_UNIT, nullptr);
		CHECK(targets.IsEmpty());
		CHECK(park.GetMoney() == 399);
		REQUIRE(park.GetState().IsA(AMessagePopupState::m_sClass));
		park.GetState().RemoveSelf();

		park.SetMoney(1000);
		park.Press(VACCINES, "VaccinateUnit");
		CHECK(park.GetMoney() == 600);
		CHECK_FALSE(park.GetState().IsA(AModalDialogState::m_sClass));
		REQUIRE(targets.Count() == 1);
		auto& target = static_cast<AVaccinateServiceTarget&>(*targets.Begin());
		CHECK(target.GetUnit() == &first);
		CHECK(target.GetVaccinate(DISEASE_TICKS));
		CHECK_FALSE(target.GetVaccinate(DISEASE_RABIES));
		targets.DeleteAll();

		dialog = &park.Ask(first);
		park.SetMoney(1000);
		dialog->ProcessCommand(AGUICommands::COMMAND_VACCINATE_SPECIES, nullptr);
		CHECK(park.GetMoney() == 200);
		CHECK(targets.Count() == 2);
		targets.DeleteAll();

		// Nothing is selected for a dead one, whose buttons are still on.
		dialog = &park.Ask(first);
		first.SetVar(AActiveUnit::VAR_HEALTH, 0.0f);
		park.Press(VACCINES, "VaccinateUnit");
		CHECK(targets.IsEmpty());
		CHECK(park.GetState().IsA(AModalDialogState::m_sClass));
		park.Press(VACCINES, "CancelButton");
		CHECK_FALSE(park.GetState().IsA(AModalDialogState::m_sClass));
		dialog->DetachUnit();
	}

	TEST_CASE("the developers' sliders change a dinosaur's needs")
	{
		OrderPark park;
		TestDinosaur& dinosaur = park.Create("steg");
		dinosaur.m_afTraits[0] = 200.0f;
		dinosaur.SetVar(AActiveUnit::VAR_HEALTH, 50.0f);
		dinosaur.SetVar(AActiveUnit::VAR_FOOD_ENERGY, 0.25f);
		dinosaur.SetVar(AActiveUnit::VAR_STRESS, 0.5f);
		auto* state = new DefaultState;
		park.GetState().TransferControl(state);
		auto& dialog = park.GetDialog<AUnitDinosaurDebugDialog>();
		CHECK(dialog.GetLocation() == AGUISystem::DIALOG_RIGHT);
		dialog.AttachUnit(jpog::GetUnitProxy(dinosaur));
		park.Open<AUnitDinosaurDebugDialog>();
		dialog.ForceUpdateFields();
		CHECK(park.GetSlider("Health") == 0.25f);
		CHECK(park.GetSlider("Hunger") == 0.75f);
		CHECK(park.GetSlider("Stress") == 0.5f);
		CHECK(park.GetText(NEEDS, "Heading") != "");

		const char* const sliders[] = {"Energy", "Waste", "Fatigue", "Socialise", "Stress"};
		const int needs[] = {AActiveUnit::VAR_USABLE_ENERGY, AActiveUnit::VAR_WASTE, AActiveUnit::VAR_SLEEPYNESS,
		                     AActiveUnit::VAR_SOCIALIZE, AActiveUnit::VAR_STRESS};
		for (int i = 0; i < 5; ++i)
		{
			park.Slide(sliders[i], 0.125f * static_cast<float>(i + 1));
			CHECK(dinosaur.GetVar(needs[i]) == 0.125f * static_cast<float>(i + 1));
		}
		park.Slide("Health", 0.5f);
		CHECK(dinosaur.GetVar(AActiveUnit::VAR_HEALTH) == 100.0f);
		park.Slide("Hunger", 0.25f);
		CHECK(dinosaur.GetVar(AActiveUnit::VAR_FOOD_ENERGY) == 0.75f);
		park.Slide("Thirst", 1.0f);
		CHECK(dinosaur.GetVar(AActiveUnit::VAR_WATER) == 0.0f);

		park.Press(NEEDS, "Delete");
		CHECK(dinosaur.IsDying());
		CHECK(&park.GetState() == state);
		dialog.DetachUnit();
	}
}
