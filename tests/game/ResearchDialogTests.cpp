#include "game/ADNAModificationDialog.h"
#include "game/AModalDialogState.h"
#include "game/AResearchDialog.h"
#include "game/AResearchItem.h"
#include "game/SpeciesGui.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIListItem.h"
#include "pguicore/PGUISliderBar.h"

#include <cmath>
#include <vector>

namespace
{

using jpog::test::GuiSystem;
using Toshi::TGUIWidget;

constexpr const char* RESEARCH = "AResearchDialog";
constexpr const char* GENES = "ADNAModificationDialog";
constexpr const char* CATEGORIES[] = {"Visitors", "Vehicles", "Genetics", "Vaccines", "Serums", "Weapons"};

// "Fast" and "Slow" can be researched, "Dear" is too expensive.
const char* const ITEMS = R"(
Fast { time = 10; price = 50; category = Visitors; icon = x; name = $Fast; description = $About; }
Slow { time = 100; price = 40; category = Visitors; icon = x; name = $Slow; description = $About; }
Dear { time = 100; price = 5000; category = Genetics; icon = x; name = $Dear; description = $About; }
)";

std::string Slider(const char* name)
{
	return std::string("widget {\ntype = PGUISliderBar;\nname = ") + name +
	       ";\nstyle = Slider;\nEnabled = true;\nVisible = true;\n}\n";
}

std::string GetDialogs()
{
	for (const Toshi::TClass* used : {&PGUIListBox::m_sClass, &PGUIListItem::m_sClass, &PGUISliderBar::m_sClass})
		REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
	const auto label = [](const char* name) { return GuiSystem::Widget("PGUIDialog", name, "Label"); };
	std::string text = GuiSystem::Style("List", "PGUIListBox") + GuiSystem::Style("Item", "PGUIListItem") +
	                   GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Dialog(RESEARCH);
	for (const char* category : CATEGORIES)
		text += GuiSystem::Widget("PGUIPushButton", category, "CurrentItem");
	text += "widget {\ntype = PGUIListBox;\nname = ItemList;\nstyle = List;\nEnabled = true;\nVisible = true;\n"
	        "listitemstyle = Item;\n}\n" +
	        Slider("CurrentProgress");
	for (const char* name : {"CurrentIcon", "CurrentLabel", "InfoTime", "InfoPrice", "InfoName", "InfoDescription"})
		text += label(name);
	text += "}\n" + GuiSystem::Dialog(GENES) + Slider("Species") + label("Info");
	for (int i = 0; i < AGeneticMod::GENE_COUNT; ++i)
		text += Slider(("Slider" + std::to_string(i)).c_str());
	text += "}\n" + GuiSystem::Dialog("AMessagePopup") + label("Heading") + label("Message") + label("ButtonBox");
	for (const char* button : {"Button1", "Button2", "Button3", "Button4"})
		text += GuiSystem::Widget("PGUIPushButton", button, "CurrentItem");
	return text + "}\n";
}

struct ResearchGui : jpog::test::SpeciesGui
{
	ResearchGui()
	    : SpeciesGui(GetDialogs(), {{"Fast", "Fast"},
	                                {"Slow", "Slow"},
	                                {"Dear", "Dear"},
	                                {"About", "About"},
	                                {"4125", "Change?"},
	                                {"4126", "Too expensive"},
	                                {"4134", "Nothing"},
	                                {"4139", "Aggression"},
	                                {"4144", "Lethal"}})
	{
		park.player.SetInitialMoney(1000);
		SetConstant("ResearchWorkPerScientist", "2");
		const std::string text = ITEMS;
		folder.Write("Data/Research.ini", jpog::test::Bytes(text.begin(), text.end()));
		folder.Write("Data/Awards.ini", {});
		REQUIRE(research.Create());
		research.SetTeamSize(2);
		research.SetTeamSize(1); // with the constant above
	}

	template <class Dialog> Dialog& Open() const
	{
		GetState().TransferControl(new AModalDialogState(&Dialog::m_sClass));
		return GetDialog<Dialog>();
	}
	PGUIListBox& GetList() const { return static_cast<PGUIListBox&>(Find(RESEARCH, "ItemList")); }
	std::vector<std::string> GetItems() const
	{
		std::vector<std::string> names;
		Toshi::TNodeList<PGUIItemData>& items = *GetList().GetItemData();
		for (PGUIItemData* data = items.Begin(); data != items.End(); data = data->Next())
			names.push_back(
			    Toshi::TCString(data->GetParameterValues()[0].GetTLString().GetLocalisedString()).GetString(0));
		return names;
	}
	void Choose() const // the selected item
	{
		Toshi::TGUIActionEvent event = {};
		GetList().GetActionEmitter()->Throw(&event);
	}
	std::string GetCurrent() const
	{
		const AResearchItem* item = research.GetCurrentResearch();
		return item != nullptr ? item->GetName().GetCString().GetString(0) : "";
	}
	PGUISliderBar& GetSlider(const char* name) const { return static_cast<PGUISliderBar&>(Find(GENES, name)); }
	void Use(PGUISliderBar& slider, int doodad) const // the action
	{
		for (Toshi::TGUIWidgetAction* action = slider.GetActionList().Head(); action != nullptr;
		     action = slider.GetActionList().Next(action))
			if (action->GetDoodadID() == doodad)
				action->Throw(&slider);
	}

	AResearchManager& research = *AParkManager::GetResearchManager();
};

using Names = std::vector<std::string>;

} // namespace

TEST_SUITE("AResearchDialog")
{
	TEST_CASE("the items of a category")
	{
		ResearchGui park;
		AResearchDialog& dialog = park.Open<AResearchDialog>();
		CHECK(jpog::test::g_aEvents.back() == 0x8F);
		dialog.GotoCategory(AResearchManager::CATEGORY_VEHICLES);
		CHECK(park.GetItems().empty());
		CHECK_FALSE(park.GetList().IsState(TGUIWidget::STATE_ENABLED));
		CHECK_FALSE(park.IsVisible(RESEARCH, "InfoName"));
		dialog.GotoCategory(AResearchManager::CATEGORY_VISITORS);
		CHECK(park.GetItems() == Names{"Fast", "Slow"});
		CHECK(park.GetList().IsState(TGUIWidget::STATE_ENABLED));
		CHECK(park.Find(RESEARCH, "Visitors").IsState(TGUIWidget::STATE_SELECTED));
		CHECK_FALSE(park.Find(RESEARCH, "Vehicles").IsState(TGUIWidget::STATE_SELECTED));

		park.Press(RESEARCH, "Visitors");
		CHECK(park.GetButton(0) == AGUICommands::COMMAND_BACK);
		park.GetList().SelectItem(park.GetList().GetItemData()->Last());
		CHECK(park.IsVisible(RESEARCH, "InfoName"));
		CHECK(park.GetText(RESEARCH, "InfoName") == "Slow");
		CHECK(park.GetText(RESEARCH, "InfoDescription") == "About");
	}

	TEST_CASE("starting and changing")
	{
		ResearchGui park;
		AResearchDialog& dialog = park.Open<AResearchDialog>();
		dialog.OnUpdate(0.0f);
		CHECK(park.GetText(RESEARCH, "CurrentLabel") == "Nothing");
		CHECK_FALSE(park.IsVisible(RESEARCH, "CurrentIcon"));
		dialog.GotoCategory(AResearchManager::CATEGORY_VISITORS);
		park.GetList().SelectItem(park.GetList().GetItemData()->Begin());
		park.Choose();
		CHECK(park.GetCurrent() == "Fast");
		CHECK(park.GetItems() == Names{"Slow"});
		dialog.OnUpdate(0.0f);
		CHECK(park.GetText(RESEARCH, "CurrentLabel") == "Fast");
		CHECK(park.IsVisible(RESEARCH, "CurrentIcon"));

		park.GetList().SelectItem(park.GetList().GetItemData()->Begin());
		park.Choose();
		CHECK(park.GetText("AMessagePopup", "Message") == "Change?");
		park.Press("AMessagePopup", "Button3");
		CHECK(park.GetCurrent() == "Fast");
		park.GetList().SelectItem(park.GetList().GetItemData()->Begin());
		park.Choose();
		park.Press("AMessagePopup", "Button1");
		CHECK(park.GetCurrent() == "Slow");
		CHECK(park.GetItems() == Names{"Fast"});
	}

	TEST_CASE("without enough money")
	{
		ResearchGui park;
		AResearchDialog& dialog = park.Open<AResearchDialog>();
		dialog.GotoCategory(AResearchManager::CATEGORY_GENETICS);
		park.GetList().SelectItem(park.GetList().GetItemData()->Begin());
		park.Choose();
		CHECK(park.GetText("AMessagePopup", "Message") == "Too expensive");
		CHECK(park.GetCurrent().empty());
	}
}

TEST_SUITE("ADNAModificationDialog")
{
	TEST_CASE("changes the genes of species with all DNA")
	{
		ResearchGui park;
		park.Dino(1).SetDNA(100);
		park.Dino(3).SetDNA(100);
		park.Open<ADNAModificationDialog>();
		PGUISliderBar& species = park.GetSlider("Species");
		const auto change = [&](float value)
		{
			Toshi::TGUIValueChangeEvent event(value);
			species.GetValueEmitter()->Throw(&event);
		};
		CHECK(park.GetText(GENES, "Species") == "Unit_brach v1");
		CHECK(species.IsState(TGUIWidget::STATE_ENABLED));
		change(1.0f);
		CHECK(park.GetText(GENES, "Species") == "Unit_trex v1");
		change(1.0f); // the last one
		CHECK(park.GetText(GENES, "Species") == "Unit_trex v1");
		CHECK(park.GetSlider("Slider0").GetCurrentValue() == 0.75f); // 3 of 4
		CHECK(park.GetSlider("Slider1").GetCurrentValue() == -1.0f);
		CHECK(park.GetSlider("Slider4").GetStepValue() == 1.0f);
		CHECK(park.GetSlider("Slider5").GetStepValue() == 2.0f);

		park.Use(species, 0x1000B);
		CHECK_FALSE(species.IsState(TGUIWidget::STATE_ENABLED));
		CHECK(park.GetText(GENES, "Info") == "Aggression");
		park.GetSlider("Slider5").RequestFocus();
		CHECK(park.GetText(GENES, "Info") == "Lethal");
		park.GetSlider("Slider1").SetCurrentValue(0.5f);
		park.GetSlider("Slider2").SetCurrentValue(-0.3f);
		park.Use(park.GetSlider("Slider5"), 0x10009);
		CHECK(species.IsState(TGUIWidget::STATE_ENABLED));
		CHECK(park.GetText(GENES, "Info").empty());
		CHECK(park.GetText(GENES, "Species") == "Unit_trex v2");
		CHECK(park.Dino(3).GetDNAMod().m_aGenes[1] == 2);
		CHECK(park.Dino(3).GetDNAMod().m_aGenes[2] == -1);
		change(-1.0f);
		CHECK(park.GetText(GENES, "Species") == "Unit_brach v1");
	}

	TEST_CASE("without a species")
	{
		ResearchGui park;
		park.Open<ADNAModificationDialog>();
		CHECK(park.GetText(GENES, "Species").empty());
		for (const char* slider : {"Slider0", "Slider5"})
			CHECK(std::fabs(park.GetSlider(slider).GetCurrentValue()) <= 1.0f);
	}
}
