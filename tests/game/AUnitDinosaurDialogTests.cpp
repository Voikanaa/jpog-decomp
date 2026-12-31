#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/AUnitDinosaurDialog.h"
#include "game/ParkGui.h"
#include "game/TestDinosaur.h"
#include "pguicore/PGUISliderBar.h"

using Toshi::TGUIWidget;

namespace
{

const char* const DIALOG = "AUnitDinosaurDialog";

std::string GetDialogs()
{
	using jpog::test::GuiSystem;
	REQUIRE(Toshi::TClass::Find("PGUISliderBar", nullptr) == &PGUISliderBar::m_sClass); // or the linker drops it
	std::string text = GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog(DIALOG) +
	                   GuiSystem::Widget("PGUISliderBar", "SpeciesRating", "Slider");
	const auto label = [&](const std::string& name) { text += GuiSystem::Widget("PGUIDialog", name.c_str(), "Label"); };
	for (const char* name : {"SpeciesName", "SpeciesEra", "Age", "Lifespan", "Health", "DNA", "Experience", "Activity",
	                         "CurrDiseaseName", "CurrDiseaseIcon", "LivePanel", "DeadPanel"})
		label(name);
	for (int i = 1; i < DISEASE_COUNT; ++i)
	{
		label("VaccineIcon" + std::to_string(i));
		label("VaccineName" + std::to_string(i));
	}
	return text;
}

struct DinosaurDialogPark : jpog::test::ParkGui<jpog::test::DinosaurPark>
{
	DinosaurDialogPark()
	    : ParkGui(GetDialogs(), {{"13313", "First vaccine"},
	                             {"13321", "Last vaccine"},
	                             {"FieldFormat_Time", "Time %1"},
	                             {"FieldFormat_Number", "Number %1"},
	                             {"FieldFormat_NumberPercent", "%1 percent"}})
	{
	}
	bool IsEnabled(const char* widget) const { return Find(DIALOG, widget).IsState(TGUIWidget::STATE_ENABLED); }
};

} // namespace

TEST_SUITE("AUnitDinosaurDialog")
{
	TEST_CASE("a dinosaur's vaccines, disease and death")
	{
		DinosaurDialogPark park;
		TestDinosaur& dinosaur = park.Create("steg");
		auto& dialog = park.GetDialog<AUnitDinosaurDialog>();
		CHECK(dialog.GetLocation() == AGUISystem::DIALOG_RIGHT);
		CHECK(park.GetText(DIALOG, "VaccineName1") == "First vaccine");
		CHECK(park.GetText(DIALOG, "VaccineName6") == "Last vaccine");
		CHECK_FALSE(park.IsVisible(DIALOG, "CurrDiseaseIcon"));

		dinosaur.Vaccinate(DISEASE_TICKS);
		CHECK(dinosaur.IsVaccinated(DISEASE_TICKS));
		dialog.AttachUnit(jpog::GetUnitProxy(dinosaur));
		CHECK(park.IsEnabled("VaccineIcon2"));
		CHECK(park.IsEnabled("VaccineName2"));
		CHECK_FALSE(park.IsEnabled("VaccineIcon1"));
		CHECK_FALSE(park.IsEnabled("VaccineName3"));
		CHECK_FALSE(park.IsVisible(DIALOG, "CurrDiseaseIcon"));
		CHECK(park.IsVisible(DIALOG, "LivePanel"));
		CHECK_FALSE(park.IsVisible(DIALOG, "DeadPanel"));

		dinosaur.SetVar(AActiveUnit::VAR_HEALTH, 0.0f);
		REQUIRE(dinosaur.IsUnitDead());
		dialog.ForceUpdateFields();
		CHECK(park.IsVisible(DIALOG, "CurrDiseaseIcon"));
		CHECK_FALSE(park.IsVisible(DIALOG, "LivePanel"));
		CHECK(park.IsVisible(DIALOG, "DeadPanel"));
		dialog.DetachUnit();
	}
}
