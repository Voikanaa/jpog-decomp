#include "game/ADinopediaMenuDialogs.h"
#include "game/ADinopediaPointsDialogs.h"
#include "game/ADinopediaPopularityDialog.h"
#include "game/ADinopediaSpeciesDialogs.h"
#include "game/ADinopediaState.h"
#include "game/ADinopediaTextDialogs.h"
#include "game/GuiSystem.h"
#include "game/SpeciesPark.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIListItem.h"

namespace
{

using Commands = AGUICommands;
using jpog::test::g_oLoadedLibraries;
using jpog::test::g_oStates;
using jpog::test::GuiSystem;
using jpog::test::Name;
using Toshi::TGUIWidget;

constexpr int SPECIES_COUNT = 25;
constexpr int LIBRARY_GAME = 2;
constexpr int LIBRARY_DINOPEDIA = 4;

// All dialogs of the Dinopedia, with the widgets that the classes look for.
struct DinopediaPark : jpog::test::SpeciesPark
{
	DinopediaPark() : m_oGui(folder)
	{
		for (const Toshi::TClass* used : {&PGUIListBox::m_sClass, &PGUIListItem::m_sClass})
			REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
		const auto labels = [](std::initializer_list<const char*> names)
		{
			std::string text;
			for (const char* name : names)
				text += GuiSystem::Widget("PGUIDialog", name, "Label");
			return text;
		};
		const auto buttons = [](std::initializer_list<const char*> names)
		{
			std::string text;
			for (const char* name : names)
				text += GuiSystem::Widget("PGUIPushButton", name, "CurrentItem");
			return text;
		};
		GuiSystem::LoadFiles(
		    m_oGui, folder, "",
		    GuiSystem::Style("List", "PGUIListBox") + GuiSystem::Style("Item", "PGUIListItem") +
		        GuiSystem::Dialog("ADinopediaDialog") + buttons({"Basics", "Species", "Diseases", "Management"}) +
		        labels({"PlayerCashTotal"}) + GuiSystem::Dialog("ADinopediaBasicsDialog") +
		        buttons({"Popularity", "Eras", "Size", "Diet", "DNA", "Companions"}) +
		        GuiSystem::Dialog("ADinopediaManagementDialog") +
		        buttons({"Vision", "Visitor", "Experience", "Environment", "Security"}) +
		        GuiSystem::Dialog("ADinopediaTextDialog") + labels({"Heading", "Heading1", "Text1", "Icon1", "Icon2"}) +
		        buttons({"ScrollUp", "ScrollDown"}) + GuiSystem::Dialog("ADinopediaPointsDialog") +
		        labels({"Heading", "IntroText", "Point1", "Point2", "Point3", "Point4", "Point1Text", "Point2Text",
		                "Point3Text", "Point4Text"}) +
		        GuiSystem::Dialog("ADinopediaPopularityDialog") +
		        labels({"Carn1",
		                "Carn2",
		                "Carn3",
		                "Herb1",
		                "Herb2",
		                "Herb3",
		                "Herb4",
		                "Herb5",
		                "Herb6",
		                "Herb7",
		                "Description",
		                "Star1",
		                "Star2",
		                "Star3",
		                "Star4",
		                "Star5",
		                "CarnivoreHeading",
		                "HerbivoreHeading",
		                "Icon1",
		                "Icon2"}) +
		        buttons({"ScrollUp", "ScrollDown"}) + GuiSystem::Dialog("ADinopediaSizeDialog") +
		        labels({"DinoSizeIcon"}) + GuiSystem::Dialog("ADinopediaSpeciesListDialog") +
		        buttons({"DinoView1", "DinoView2", "DinoView3", "DinoView4", "DinoButton1", "DinoButton2",
		                 "DinoButton3", "DinoButton4", "ScrollLeft", "ScrollRight", "More"}) +
		        labels({"Dino1", "Dino2", "Dino3", "Dino4", "DinoPanel", "DinoName", "DinoPop", "DinoDNA", "Digs1",
		                "Digs2"}) +
		        "widget {\ntype = PGUIListBox;\nname = DinoTypeList;\nstyle = List;\nEnabled = true;\n"
		        "Visible = true;\nlistitemstyle = Item;\n}\n" +
		        GuiSystem::Dialog("ADinopediaSpeciesDialog") +
		        labels({"Heading", "Pop2", "Pop3", "Pop4", "Pop5", "Length", "Era", "Diet", "Prey", "Security", "Facts",
		                "Icon1", "PreyTitle"}));
		LoadTexts();
		WriteNotes();
		jpog::test::g_pGuiInterface = m_oGui.m_pInterface;
		jpog::test::g_pGuiScreen = m_oGui.m_pScreen;
		g_oLoadedLibraries = {LIBRARY_GAME};
		jpog::test::g_bParkVisible = true;
		m_pAccess = std::make_unique<jpog::test::GuiSystemAccess>(m_oGui);
		m_pStates = std::make_unique<jpog::test::StateStack>();
		g_oStates.guiSystem = &GetSystem();
		g_oStates.getDialog = [this](const char* name) { return GetSystem().GetSkuDialog(name); };
		g_oStates.getGameDialog = [this](const Toshi::TClass* dialogClass)
		{ return GetSystem().GetCachedGameDialog(dialogClass); };
		GetSystem().SetupGUIMenus();
		m_pState = new jpog::test::HudState();
		(*m_pStates)->TransferControl(m_pState);
	}
	~DinopediaPark()
	{
		while (&GetState() != m_pState)
			GetState().RemoveSelf();
		AGUISystem* system = g_oStates.guiSystem;
		system->FlushDialogCaches();
		m_pStates.reset();
		g_oStates.guiSystem = system;
		m_pAccess.reset();
		g_oStates = {};
		g_oLoadedLibraries.clear();
		jpog::test::g_pGuiInterface = nullptr;
		jpog::test::g_pGuiScreen = nullptr;
	}

	// Texts that are the same as their names; those that no test looks at are empty.
	void LoadTexts()
	{
		std::ofstream file(folder.Get() / "english.txt", std::ios::binary);
		file << "\xFF\xFE";
		const auto write = [&](const std::string& name)
		{
			for (const char letter : name + " \"" + name + "\";\n")
				file << letter << '\0';
		};
		for (const char* name :
		     {"Menu_Start", "Menu_ParkManager", "Menu_ParkManager_Toolbar", "Menu_Fences", "Unit_steg", "Unit_brach",
		      "Unit_raptor", "Unit_trex", "Unit_acro", "Unit_allo", "FossilHunt_Chenini_Title"})
			write(name);
		for (const char* name : {"ErasH",
		                         "Eras1H",
		                         "Eras1",
		                         "Eras2",
		                         "Eras3",
		                         "Eras4H",
		                         "DNAH",
		                         "DNAIntro1",
		                         "MappingInfo2",
		                         "DigsChenini2",
		                         "CompanionsH",
		                         "CompanionsIntro1",
		                         "CompanionsIntro6",
		                         "DietH",
		                         "DietBasicInfo",
		                         "DietSHInfo",
		                         "DiseasesH",
		                         "DiseasesIntro1",
		                         "DiseasesTreatOutro",
		                         "EnvironH",
		                         "EnvironIntro1",
		                         "EnvironTerraIntro2",
		                         "ExperH",
		                         "ExperIntro",
		                         "ExperCruelty2",
		                         "MeasuresH",
		                         "MeasuresIntro1",
		                         "MeasuresDisater3",
		                         "VisitorH",
		                         "VisitorIntro1",
		                         "VisitorEnviron",
		                         "SecurityH",
		                         "VisionH",
		                         "VisionDesc",
		                         "Vision1",
		                         "Vision4",
		                         "Popularity1Star",
		                         "Popularity2Star",
		                         "Popularity5Star",
		                         "Friends",
		                         "Prey",
		                         "Herbivore",
		                         "Carnivore"})
			write(std::string("Dinopedia_") + name);
		for (int i = 0; i < SPECIES_COUNT; ++i)
		{
			for (const char* name : {"Era", "Digs", "Prey", "Security", "Facts"})
				write(name + std::to_string(i));
		}
		file.close();
		Toshi::TSystem::GetLocale()->ChangeLocale("English");
	}
	// The game has 25 species, this park four of them.
	void WriteNotes()
	{
		std::ofstream file(folder.Get() / "Data/GUI/Dinoped.ini");
		const char* const species[] = {"Steg", "Brach", "Raptor", "Trex"};
		for (int i = 0; i < SPECIES_COUNT; ++i)
			file << "DinoNotes[" << species[i % 4] << "]\n{\npopularity = " << i % 5 + 1 << ";\nlength = " << i
			     << ";\nera = $Era" << i << ";\ndiet = $Dinopedia_" << (i % 4 < 2 ? "Herbivore" : "Carnivore")
			     << ";\ndigs1 = $Digs" << i << ";\ndigs2 = " << (i == 12 ? "$Digs0" : "\"\"") << ";\nprey = $Prey" << i
			     << ";\nsecurity = $Security" << i << ";\nfacts = $Facts" << i << ";\n}\n";
	}

	AGUISystem& GetSystem() const { return m_pAccess->m_oSystem; }
	ARootState& GetState() const { return (*m_pStates)->GetCurrentGameState(); }
	void Open(const Toshi::TClass& dialog) const { GetState().TransferControl(new ADinopediaState(&dialog)); }
	template <class Dialog> Dialog& GetDialog() const
	{
		return static_cast<Dialog&>(*GetSystem().GetCachedGameDialog(&Dialog::m_sClass));
	}
	template <class Dialog> bool IsOpen() const
	{
		return GetState().IsA(ADinopediaState::m_sClass) &&
		       g_oStates.gameDialogs.back() == GetSystem().GetCachedGameDialog(&Dialog::m_sClass);
	}
	TGUIWidget& Find(const char* dialog, const char* widget) const
	{
		TGUIWidget* found = GetSystem().GetSkuDialog(dialog)->FindNamedChild(widget);
		REQUIRE(found != nullptr);
		return *found;
	}
	std::string GetName(const char* dialog, const char* widget) const // of the text
	{
		return GuiSystem::GetText(Find(dialog, widget));
	}
	bool IsVisible(const char* dialog, const char* widget) const { return GuiSystem::IsVisible(Find(dialog, widget)); }
	void Press(const char* dialog, const char* button) const
	{
		Toshi::TGUIActionEvent event = {};
		static_cast<PGUIButton&>(Find(dialog, button)).GetActionEmitter()->Throw(&event);
	}
	void Do(Commands::eSimJPCommandEnum command) const { GetState().ProcessCommand(command, nullptr); }
	int GetButton(int button) const { return jpog::HudView{GetState().GetHUDState()}.GetCommand(button); }

	jpog::test::TestGui m_oGui;
	std::unique_ptr<jpog::test::GuiSystemAccess> m_pAccess;
	std::unique_ptr<jpog::test::StateStack> m_pStates;
	jpog::test::HudState* m_pState = nullptr;
};

} // namespace

TEST_SUITE("Dinopedia")
{
	TEST_CASE("The Dinopedia hides the park and leads from page to page")
	{
		DinopediaPark park;
		park.park.vibrations.Activate(true);
		park.GetState().TransferControl(new ADinopediaState());
		CHECK(park.IsOpen<ADinopediaMainDialog>());
		CHECK_FALSE(jpog::test::g_bParkVisible);
		CHECK_FALSE(park.park.vibrations.IsActive());
		CHECK(g_oLoadedLibraries == std::set<int>{LIBRARY_DINOPEDIA});
		CHECK(std::string(jpog::HudView{park.GetState().GetHUDState()}.GetBackgroundMatLib().GetString(0)) ==
		      "Data/Matlibs/bkg_dinoped.tml");
		CHECK(park.GetButton(0) == Commands::COMMAND_CLOSE);
		CHECK(park.GetButton(3) == Commands::COMMAND_NONE);

		park.Press("ADinopediaDialog", "Basics");
		CHECK(park.IsOpen<ADinopediaBasicsDialog>());
		CHECK(park.GetButton(0) == Commands::COMMAND_CLOSE);
		CHECK(park.GetButton(3) == Commands::COMMAND_INDEX);
		park.Press("ADinopediaBasicsDialog", "Size");
		CHECK(park.IsOpen<ADinopediaSizeDialog>());
		CHECK_FALSE(park.IsVisible("ADinopediaSizeDialog", "DinoSizeIcon"));
		CHECK(std::string(jpog::HudView{park.GetState().GetHUDState()}.GetBackgroundMatLib().GetString(0)) ==
		      "Data/Matlibs/bkg_dinosize.tml");
		CHECK(park.GetButton(0) == Commands::COMMAND_BACK);

		// Back to the first page, without those in between.
		park.Do(Commands::COMMAND_INDEX);
		CHECK(park.IsOpen<ADinopediaMainDialog>());
		CHECK(park.GetState().GetParent() == park.m_pState);

		park.GetState().RemoveSelf();
		CHECK(&park.GetState() == park.m_pState);
		CHECK(jpog::test::g_bParkVisible);
		CHECK(park.park.vibrations.IsActive());
		CHECK(g_oLoadedLibraries == std::set<int>{LIBRARY_GAME});
	}

	TEST_CASE("Every button of the menus opens its page")
	{
		DinopediaPark park;
		const auto check =
		    [&](const Toshi::TClass& menu, const char* gui, const char* button, const Toshi::TClass& page)
		{
			CAPTURE(button);
			park.Open(menu);
			park.Press(gui, button);
			CHECK(g_oStates.gameDialogs.back() == park.GetSystem().GetCachedGameDialog(&page));
			park.GetState().RemoveSelf();
			park.GetState().RemoveSelf();
		};
		const Toshi::TClass& main = ADinopediaMainDialog::m_sClass;
		check(main, "ADinopediaDialog", "Species", ADinopediaSpeciesListDialog::m_sClass);
		check(main, "ADinopediaDialog", "Diseases", ADinopediaDiseasesDialog::m_sClass);
		check(main, "ADinopediaDialog", "Management", ADinopediaManagementDialog::m_sClass);
		const Toshi::TClass& basics = ADinopediaBasicsDialog::m_sClass;
		check(basics, "ADinopediaBasicsDialog", "Popularity", ADinopediaPopularityDialog::m_sClass);
		check(basics, "ADinopediaBasicsDialog", "Eras", ADinopediaErasDialog::m_sClass);
		check(basics, "ADinopediaBasicsDialog", "Diet", ADinopediaDietDialog::m_sClass);
		check(basics, "ADinopediaBasicsDialog", "DNA", ADinopediaDNADialog::m_sClass);
		check(basics, "ADinopediaBasicsDialog", "Companions", ADinopediaCompanionsDialog::m_sClass);
		const Toshi::TClass& management = ADinopediaManagementDialog::m_sClass;
		check(management, "ADinopediaManagementDialog", "Vision", ADinopediaVisionDialog::m_sClass);
		check(management, "ADinopediaManagementDialog", "Visitor", ADinopediaVisitorDialog::m_sClass);
		check(management, "ADinopediaManagementDialog", "Experience", ADinopediaExperienceDialog::m_sClass);
		check(management, "ADinopediaManagementDialog", "Environment", ADinopediaEnvironmentDialog::m_sClass);
		check(management, "ADinopediaManagementDialog", "Security", ADinopediaSecurityMeasuresDialog::m_sClass);
	}

	TEST_CASE("The keys go around the pages that a menu leads to")
	{
		DinopediaPark park;
		park.Open(ADinopediaMainDialog::m_sClass);
		const auto& dialog = park.GetDialog<ADinopediaMainDialog>();
		CHECK(&dialog.GetNextDialog() == &ADinopediaBasicsDialog::m_sClass);
		park.Do(Commands::COMMAND_UP);
		CHECK(&dialog.GetNextDialog() == &ADinopediaManagementDialog::m_sClass);
		park.Do(Commands::COMMAND_DOWN);
		park.Do(Commands::COMMAND_NEXT_SELECTION);
		CHECK(&dialog.GetNextDialog() == &ADinopediaSpeciesListDialog::m_sClass);
		park.Do(Commands::COMMAND_PREV_SELECTION);
		CHECK(&dialog.GetNextDialog() == &ADinopediaBasicsDialog::m_sClass);
		CHECK(&ADinopediaDialog().GetNextDialog() == &ADinopediaDialog::m_sClass);
	}

	TEST_CASE("Site B has no money to show")
	{
		DinopediaPark park;
		park.GetState().TransferControl(new ADinopediaState());
		CHECK(park.IsVisible("ADinopediaDialog", "PlayerCashTotal"));
		park.GetState().RemoveSelf();
		jpog::test::g_bMissionSiteB = true;
		park.GetState().TransferControl(new ADinopediaState());
		CHECK_FALSE(park.IsVisible("ADinopediaDialog", "PlayerCashTotal"));
	}

	TEST_CASE("The pages of a text")
	{
		DinopediaPark park;
		const char* const gui = "ADinopediaTextDialog";
		park.Open(ADinopediaErasDialog::m_sClass);
		CHECK(park.GetName(gui, "Heading") == "Dinopedia_ErasH");
		CHECK(park.GetName(gui, "Heading1") == "Dinopedia_Eras1H");
		CHECK(park.GetName(gui, "Text1") == "Dinopedia_Eras1");
		CHECK_FALSE(park.IsVisible(gui, "ScrollUp"));
		CHECK(park.IsVisible(gui, "ScrollDown"));
		CHECK_FALSE(park.IsVisible(gui, "Icon1")); // there is no such picture here
		park.Press(gui, "ScrollDown");
		CHECK(park.GetName(gui, "Text1") == "Dinopedia_Eras2");
		CHECK(park.IsVisible(gui, "ScrollUp"));
		for (int i = 0; i < 5; ++i) // more than there are
			park.Do(Commands::COMMAND_DOWN);
		CHECK(park.GetName(gui, "Heading1") == "Dinopedia_Eras4H");
		CHECK_FALSE(park.IsVisible(gui, "ScrollDown"));
		park.Press(gui, "ScrollUp");
		CHECK(park.GetName(gui, "Text1") == "Dinopedia_Eras3");
		CHECK(park.IsVisible(gui, "ScrollDown"));
		for (int i = 0; i < 5; ++i)
			park.Do(Commands::COMMAND_UP);
		CHECK(park.GetName(gui, "Text1") == "Dinopedia_Eras1");
		CHECK_FALSE(park.IsVisible(gui, "ScrollUp"));

		// It starts again at the first page.
		park.Do(Commands::COMMAND_DOWN);
		park.GetState().RemoveSelf();
		park.Open(ADinopediaErasDialog::m_sClass);
		CHECK(park.GetName(gui, "Text1") == "Dinopedia_Eras1");
	}

	TEST_CASE("All texts have their first and last pages")
	{
		DinopediaPark park;
		const char* const gui = "ADinopediaTextDialog";
		const auto check = [&](const Toshi::TClass& dialog, int pages, const std::string& heading,
		                       const std::string& first, const std::string& last)
		{
			CAPTURE(heading);
			park.Open(dialog);
			CHECK(park.GetName(gui, "Heading") == heading);
			CHECK(park.GetName(gui, "Text1") == first);
			for (int i = 1; i < pages; ++i)
			{
				CHECK(park.IsVisible(gui, "ScrollDown"));
				park.Do(Commands::COMMAND_DOWN);
			}
			CHECK_FALSE(park.IsVisible(gui, "ScrollDown"));
			CHECK(park.GetName(gui, "Text1") == last);
			park.GetState().RemoveSelf();
		};
		check(ADinopediaDNADialog::m_sClass, 19, "Dinopedia_DNAH", "Dinopedia_DNAIntro1", "Dinopedia_MappingInfo2");
		check(ADinopediaCompanionsDialog::m_sClass, 6, "Dinopedia_CompanionsH", "Dinopedia_CompanionsIntro1",
		      "Dinopedia_CompanionsIntro6");
		check(ADinopediaDietDialog::m_sClass, 13, "Dinopedia_DietH", "Dinopedia_DietBasicInfo", "Dinopedia_DietSHInfo");
		check(ADinopediaDiseasesDialog::m_sClass, 17, "Dinopedia_DiseasesH", "Dinopedia_DiseasesIntro1",
		      "Dinopedia_DiseasesTreatOutro");
		check(ADinopediaEnvironmentDialog::m_sClass, 13, "Dinopedia_EnvironH", "Dinopedia_EnvironIntro1",
		      "Dinopedia_EnvironTerraIntro2");
		check(ADinopediaExperienceDialog::m_sClass, 8, "Dinopedia_ExperH", "Dinopedia_ExperIntro",
		      "Dinopedia_ExperCruelty2");
		check(ADinopediaSecurityMeasuresDialog::m_sClass, 12, "Dinopedia_MeasuresH", "Dinopedia_MeasuresIntro1",
		      "Dinopedia_MeasuresDisater3");
		check(ADinopediaVisitorDialog::m_sClass, 12, "Dinopedia_VisitorH", "Dinopedia_VisitorIntro1",
		      "Dinopedia_VisitorEnviron");
		park.Open(ADinopediaSecurityDialog::m_sClass);
		CHECK(park.GetName(gui, "Heading") == "Dinopedia_SecurityH");
		CHECK_FALSE(park.IsVisible(gui, "ScrollDown"));
	}

	TEST_CASE("What the park is about")
	{
		DinopediaPark park;
		const char* const gui = "ADinopediaPointsDialog";
		park.Open(ADinopediaVisionDialog::m_sClass);
		CHECK(park.GetName(gui, "Heading") == "Dinopedia_VisionH");
		CHECK(park.GetName(gui, "IntroText") == "Dinopedia_VisionDesc");
		CHECK(park.GetName(gui, "Point1Text") == "Dinopedia_Vision1");
		CHECK(park.GetName(gui, "Point4Text") == "Dinopedia_Vision4");
		park.GetState().RemoveSelf();
		park.Find(gui, "Point2").SetState(TGUIWidget::STATE_VISIBLE, false);
		park.Open(ADinopediaPointsDialog::m_sClass);
		CHECK(park.IsVisible(gui, "Point2"));
	}

	TEST_CASE("The most popular species")
	{
		DinopediaPark park;
		const char* const gui = "ADinopediaPopularityDialog";
		park.Open(ADinopediaPopularityDialog::m_sClass);
		CHECK(park.GetName(gui, "Description") == "Dinopedia_Popularity5Star");
		CHECK(park.GetName(gui, "Carn2") == "Unit_trex");
		CHECK(park.GetName(gui, "Herb1") == "Unit_brach");
		CHECK(park.IsVisible(gui, "Herb2"));
		CHECK_FALSE(park.IsVisible(gui, "Herb3"));
		CHECK(park.IsVisible(gui, "Star1"));
		CHECK_FALSE(park.IsVisible(gui, "ScrollUp"));

		park.Press(gui, "ScrollDown"); // to four stars
		CHECK(park.GetName(gui, "Carn1") == "Unit_acro");
		CHECK(park.GetName(gui, "Herb2") == "Unit_steg");
		CHECK_FALSE(park.IsVisible(gui, "Star1"));
		CHECK(park.Find(gui, "Star1").GetPlaceMode() == TGUIWidget::PLACE_FIXED);
		CHECK(park.Find(gui, "Star2").GetPlaceMode() == TGUIWidget::PLACE_MANAGED);

		// One star: no carnivores.
		for (int i = 0; i < 3; ++i)
			park.Do(Commands::COMMAND_DOWN);
		CHECK(park.GetName(gui, "Description") == "Dinopedia_Popularity1Star");
		CHECK_FALSE(park.IsVisible(gui, "Carn1"));
		CHECK_FALSE(park.IsVisible(gui, "Icon1"));
		CHECK(park.IsVisible(gui, "Icon2"));
		CHECK_FALSE(park.IsVisible(gui, "ScrollDown"));
		auto& dialog = park.GetDialog<ADinopediaPopularityDialog>();
		dialog.OnUpdate(1.0f); // not yet
		dialog.OnUpdate(0.5f);
		CHECK_FALSE(park.IsVisible(gui, "Icon1"));
		CHECK(park.IsVisible(gui, "Icon2"));
		park.Press(gui, "ScrollUp");
		CHECK(park.GetName(gui, "Description") == "Dinopedia_Popularity2Star");
		CHECK(park.IsVisible(gui, "Icon1"));
	}

	TEST_CASE("The species")
	{
		DinopediaPark park;
		const char* const list = "ADinopediaSpeciesListDialog";
		const char* const page = "ADinopediaSpeciesDialog";
		using List = ADinopediaSpeciesListDialog;
		const auto getCurrent = [] { return static_cast<int>(List::GetCurrentNotes().cLength); };
		const auto isSelected = [&](const char* panel)
		{ return park.Find(list, panel).IsState(TGUIWidget::STATE_SELECTED); };
		park.Dino(2).SetDNA(40); // 8 of 20 fossil points, as 7 are not enough: 45 %
		park.Dino(2).IncreasePopulation(3);

		// Small herbivores: 10, 12, 13, 14, 16 and 20.
		park.Open(List::m_sClass);
		CHECK(getCurrent() == 10);
		CHECK(park.GetName(list, "DinoName") == "Unit_raptor");
		CHECK(GuiSystem::GetText(park.Find(list, "DinoPop")) == "3");
		CHECK(GuiSystem::GetText(park.Find(list, "DinoDNA")) == "45 %");
		CHECK(park.GetName(list, "Digs1") == "Digs10");
		CHECK_FALSE(park.IsVisible(list, "Digs2"));
		CHECK_FALSE(park.IsVisible(list, "ScrollLeft"));

		park.Press(list, "ScrollRight");
		CHECK(getCurrent() == 12);
		CHECK(park.IsVisible(list, "Digs2"));
		CHECK(isSelected("Dino2"));
		CHECK_FALSE(isSelected("Dino1"));
		CHECK(park.IsVisible(list, "ScrollLeft"));
		park.Press(list, "DinoView4"); // the fourth picture
		CHECK(getCurrent() == 14);
		CHECK(isSelected("Dino4"));
		for (int i = 0; i < 3; ++i)
			park.Press(list, "ScrollRight");
		CHECK(getCurrent() == 20);
		CHECK_FALSE(park.IsVisible(list, "ScrollRight"));
		CHECK(park.IsVisible(list, "DinoView4"));
		park.Press(list, "DinoView1"); // the pictures don't move
		CHECK(getCurrent() == 13);
		park.Do(Commands::COMMAND_LEFT);
		park.Do(Commands::COMMAND_LEFT);
		CHECK(getCurrent() == 10);
		CHECK_FALSE(park.IsVisible(list, "ScrollLeft"));

		// The keys change the kind of dinosaurs, or the species after "down".
		park.Do(Commands::COMMAND_UP);
		park.Do(Commands::COMMAND_RIGHT);
		CHECK(getCurrent() == 3);
		park.Do(Commands::COMMAND_RIGHT);
		CHECK(getCurrent() == 1);
		park.Do(Commands::COMMAND_DOWN);
		park.Do(Commands::COMMAND_RIGHT);
		CHECK(getCurrent() == 7);
		park.Do(Commands::COMMAND_UP);
		park.Do(Commands::COMMAND_RIGHT);
		CHECK(getCurrent() == 0);
		park.Do(Commands::COMMAND_RIGHT); // the last kind
		CHECK(getCurrent() == 0);
		park.Do(Commands::COMMAND_LEFT);
		CHECK(getCurrent() == 1);

		// A row of the list.
		auto& rows = static_cast<PGUIListBox&>(park.Find(list, "DinoTypeList"));
		Toshi::PGUIItemChangeEvent change{rows.GetItemData()->Last()};
		rows.GetItemChangeEmitter()->Throw(&change);
		CHECK(getCurrent() == 0);
		change.m_pItem = rows.GetItemData()->Begin();
		rows.GetItemChangeEmitter()->Throw(&change);
		CHECK(getCurrent() == 1); // only one back

		// More about a species.
		park.Press(list, "More");
		REQUIRE(park.IsOpen<ADinopediaSpeciesDialog>());
		CHECK(park.GetName(page, "Heading") == "Unit_brach");
		CHECK(park.IsVisible(page, "Pop2"));
		CHECK_FALSE(park.IsVisible(page, "Pop3"));
		CHECK(park.GetName(page, "Era") == "Era1");
		CHECK(park.GetName(page, "Prey") == "Prey1");
		CHECK(park.GetName(page, "PreyTitle") == "Dinopedia_Friends");
		CHECK(park.GetName(page, "Facts") == "Facts1");
		park.GetState().RemoveSelf();
		park.GetState().RemoveSelf();

		// Straight to a species, or to where fossils are.
		Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
		jpog::GetRootStateController().TransferControl(
		    new ADinopediaState(&ADinopediaSpeciesDialog::m_sClass, locale->Get("Unit_trex")));
		CHECK(getCurrent() == 23);
		CHECK(park.GetName(page, "Heading") == "Unit_trex");
		CHECK(park.GetName(page, "PreyTitle") == "Dinopedia_Prey");
		park.GetState().RemoveSelf();
		jpog::GetRootStateController().TransferControl(
		    new ADinopediaState(&ADinopediaDNADialog::m_sClass, locale->Get("FossilHunt_Chenini_Title")));
		CHECK(park.GetName("ADinopediaTextDialog", "Text1") == "Dinopedia_DigsChenini2");
	}
}
