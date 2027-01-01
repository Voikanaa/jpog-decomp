#include "game/BuildingFixture.h"
#include "game/ParkGui.h"
#include "game/TestParkState.h"
#include "game/TestUnit.h"
#include "game/units/AUnitHatcheryDialog.h"
#include "pguicore/PGUISliderBar.h"

using jpog::test::GuiSystem;

namespace
{

using FlushEvent = AGameController::FlushDinosaurModelsEvent;

class TestEmitter : public Toshi::TEmitter<AGameController, FlushEvent>
{
public:
	TestEmitter() : TEmitter(nullptr) {}
	using TGenericPriList::IsEmpty;
};

TestEmitter g_oFlushEmitter;

const char* const DIALOG = "AUnitHatcheryDialog";

std::string GetDialogs()
{
	REQUIRE(Toshi::TClass::Find("PGUISliderBar", nullptr) == &PGUISliderBar::m_sClass); // or the linker drops it
	std::string text = GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog(DIALOG) +
	                   GuiSystem::Widget("PGUISliderBar", "DinoRating", "Slider");
	for (const char* name : {"DinoInfoPanel", "DinoCost", "DinoDNA", "DinoLifespan", "DinoPopulation", "Preview",
	                         "Progress", "SpeciesLabel"})
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	return text;
}

class TestDialog : public AUnitHatcheryDialog
{
public:
	// They would outlive the locale, which the game never deletes.
	static void ForgetTexts()
	{
		for (int i = 0; i <= MAX_NUMBER; ++i)
			sm_aoNumberNames[i] = Toshi::TLString();
	}
};

struct HatcheryPark : jpog::test::ParkGui<jpog::test::BuildingFixture>
{
	HatcheryPark() : ParkGui(GetDialogs(), {}, "jpog_hatchery_dialog")
	{
		jpog::test::WriteUnit(folder, "hatchery.ini", "Unit { TClass = AnimatedBuilding; }\n");
		jpog::test::g_oStates.renderer = &renderer;
		jpog::test::CreateSceneLights(renderer); // the dialog copies them
	}
	~HatcheryPark() { TestDialog::ForgetTexts(); }
};

} // namespace

Toshi::TEmitter<AGameController, FlushEvent>& jpog::GetFlushDinosaurModelsEmitter()
{
	return g_oFlushEmitter;
}

TEST_SUITE("AUnitHatcheryDialog")
{
	TEST_CASE_FIXTURE(HatcheryPark, "listens to the game controller while it exists")
	{
		CHECK(g_oFlushEmitter.IsEmpty());
		{
			AUnitHatcheryDialog dialog;
			CHECK(dialog.GetGUIDialog() == GetSystem().GetSkuDialog(DIALOG));
			CHECK_FALSE(g_oFlushEmitter.IsEmpty());
			FlushEvent event;
			g_oFlushEmitter.Throw(&event); // forgets the model that it shows
		}
		CHECK(g_oFlushEmitter.IsEmpty());
	}
}
