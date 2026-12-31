// The dialogs about the park: its buildings, money, visitors and safety.

#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/AEntertainmentSummaryDialog.h"
#include "game/ALocale.h"
#include "game/AParkFinanceDialog.h"
#include "game/AParkGuestbookDialog.h"
#include "game/AParkSafetyDialog.h"
#include "game/AParkStatistics.h"
#include "game/AStructureSummaryDialog.h"
#include "game/AVisViewingComponent.h"
#include "game/BuildingFixture.h"
#include "game/SpeciesGui.h"
#include "pguicore/PGUIRowData.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUITableBox.h"

#include <string>
#include <vector>

namespace
{

using Commands = AGUICommands;
using Names = std::vector<std::string>;
using jpog::test::GuiSystem;

constexpr const char* STRUCTURES = "AStructureSummaryDialog";
constexpr const char* ENTERTAINMENT = "AEntertainmentSummaryDialog";
constexpr const char* FINANCE = "AParkFinanceDialog";
constexpr const char* GUESTBOOK = "AParkGuestbookDialog";
constexpr const char* SAFETY = "AParkSafetyDialog";

std::string GetTableDialog(const char* name)
{
	std::string text = GuiSystem::Dialog(name) +
	                   "widget {\ntype = PGUITableBox;\nname = Table;\nstyle = Table;\nEnabled = true;\n"
	                   "Visible = true;\nsizemode_vert = fixed;\nheight = 100;\ncolumns = 4;\n";
	for (int i = 0; i < 8; ++i) // the headers, and what draws the rows
		text += GuiSystem::Widget("PGUIDialog", "Cell", "Label");
	return text + "}\n";
}

std::string GetDialogs()
{
	for (const Toshi::TClass* used : {&PGUISliderBar::m_sClass, &PGUITableBox::m_sClass})
		REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
	const auto label = [](const std::string& name) { return GuiSystem::Widget("PGUIDialog", name.c_str(), "Label"); };
	const auto slider = [](const std::string& name)
	{ return GuiSystem::Widget("PGUISliderBar", name.c_str(), "Slider"); };
	std::string text = GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Style("Table", "PGUITableBox") +
	                   "[texturesections]\nstatus_good\tPictures\t0\t0\t10\t10\t0\tfalse\tfalse\tfalse;\n"
	                   "status_bad\tPictures\t0\t0\t10\t10\t0\tfalse\tfalse\tfalse;\n"
	                   "status_warning\tPictures\t0\t0\t10\t10\t0\tfalse\tfalse\tfalse;\n\n" +
	                   GetTableDialog(STRUCTURES) + GetTableDialog(ENTERTAINMENT);
	text += GuiSystem::Dialog(FINANCE);
	for (const char* value : {"ParkGateIncome", "StructureIncome", "StructureExpense", "InfrastructureExpense",
	                          "TotalProfit", "DinosaurIncome", "DinosaurAndFatalityExpense", "ResearchExpense"})
		text += label(std::string(value) + "NewQuarter") + label(std::string(value) + "LastQuarter");
	text += GuiSystem::Dialog(GUESTBOOK);
	for (const char* type : {"Neutral", "Violent", "NonViolent", "Environmental"})
	{
		const std::string name = std::string("Visitor") + type;
		text += label(name + "Population") + label(name + "ThoughtDesc") + slider(name + "Sat") + slider(name + "DExp");
	}
	text += GuiSystem::Dialog(SAFETY);
	for (const char* value : {"BreakoutsTotal", "BreakoutsRecent", "VisFatalityTotal", "VisFatalityRecent",
	                          "StaffFatalityTotal", "StaffFatalityRecent"})
		text += label(value);
	return text + slider("SecurityRating");
}

struct DialogPark : jpog::test::ParkGui<jpog::test::BuildingFixture>
{
	DialogPark()
	    : ParkGui(GetDialogs(),
	              {{"4195", "Any dinosaurs"},
	               {"4197", "Peaceful dinosaurs"},
	               {"4177", "First hint"},
	               {"4178", "Second hint"},
	               {"4179", "Money hint"},
	               {"4184", "Guestbook hint"},
	               {"4185", "Safety hint"},
	               {"FieldFormat_Money", "Money %{1:$}"},
	               {"FieldFormat_Number", "Number %1"},
	               {"Unit_tower", "Tower"},
	               {"Unit_hut", "Hut"}},
	              "jpog_park_dialogs")
	{
		if (!AUnitComponent::m_sClass.IsStaticInitialised())
			AUnitComponent::InitialiseAllToshiStatics(); // the components' accessors
		jpog::test::g_oStates.fieldManager = &transforms;
	}
	~DialogPark() { jpog::test::g_fillParkAccessors = nullptr; }

	AnimatedBuilding& Build(const char* type, const std::string& sections = "")
	{
		jpog::test::WriteUnit(folder, (std::string(type) + ".ini").c_str(),
		                      "Unit { TClass = AnimatedBuilding; FootprintX = 1; FootprintY = 1; ScreenName = $Unit_" +
		                          std::string(type) +
		                          "; }\n"
		                          "Animations { Model = tower; }\nTraits { Health = 100; }\n"
		                          "Flags { UnitFlags = 8192; }\n" +
		                          sections);
		AUnit* unit = manager->CreateUnit(type, Toshi::TVector3(0.0f, 0.0f, 0.0f), Toshi::TVector3(0.0f, 0.0f, 1.0f));
		REQUIRE(unit != nullptr);
		return static_cast<AnimatedBuilding&>(*unit);
	}
	std::string GetHint() const
	{
		return Toshi::TCString(GetState().GetHUDState().GetHintMessage().GetLocalisedString()).GetString(0);
	}
	void Close() const { GetState().RemoveSelf(); }
	void SetMaxQuality(const char* value) const
	{
		const std::string text = std::string("FloatConstants { EAMaxInternalQuality = ") + value + "; }\n";
		folder.Write("Data/Constant.ini", jpog::test::Bytes(text.begin(), text.end()));
		AConstants::Initialise();
	}

	ADialogFieldManager transforms;
};

} // namespace

TEST_SUITE("AStructureSummaryDialog")
{
	PGUITableBox& GetTable(const DialogPark& park, const char* dialog = STRUCTURES)
	{
		return static_cast<PGUITableBox&>(park.Find(dialog, "Table"));
	}

	Names GetColumn(const DialogPark& park, int column, const char* dialog = STRUCTURES)
	{
		Names values;
		Toshi::TNodeList<PGUIRowData>& rows = *GetTable(park, dialog).GetItemData();
		for (PGUIRowData* row = rows.Begin(); row != rows.End(); row = row->Next())
			values.push_back(
			    Toshi::TCString(row->GetParameterValues(column)->GetTLString().GetLocalisedString()).GetString(0));
		return values;
	}

	TEST_CASE_FIXTURE(DialogPark, "the buildings of the park")
	{
		AnimatedBuilding& tower = Build("tower");
		AnimatedBuilding& hut = Build("hut");
		AnimatedBuilding& tower2 = Build("tower");
		tower.GetCommonBuildingComponent()->HaveIncome(300, APlayerInfo::MONEY_VISITORS);
		hut.SetBuildingClosed(true);
		tower2.GetCommonBuildingComponent()->SetHealth(98);
		const std::string first = Toshi::TCString(tower.GetScreenName().GetLocalisedString()).GetString(0);
		const std::string second = Toshi::TCString(tower2.GetScreenName().GetLocalisedString()).GetString(0);

		auto& dialog = Open<AStructureSummaryDialog>();
		const Names names = GetColumn(*this, 0);
		REQUIRE(names.size() == 3);
		CHECK(names[0].substr(0, 3) == "Hut");
		CHECK(names[1] == first);
		CHECK(names[2] == second);
		CHECK(first.substr(0, 5) == "Tower");
		CHECK(first != second);
		const std::string income = Toshi::TCString(ALocale::FormatMoney(300).GetLocalisedString()).GetString(0);
		CHECK(GetColumn(*this, 1)[1] == income);
		CHECK(GetColumn(*this, 1)[0] != income);
		CHECK(GetColumn(*this, 2) == Names{"0", "0", "0"});
		const auto icon = [this](int row)
		{
			PGUIRowData* data = GetTable(*this).GetItemData()->Begin();
			for (; row > 0; --row)
				data = data->Next();
			return data->GetParameterValues(3)->GetTObject();
		};
		const auto picture = [this](const char* name) -> Toshi::TObject*
		{ return m_oGui.m_pInterface->FindTextureSection(jpog::test::Name(name)); };
		REQUIRE(picture("status_good") != nullptr);
		CHECK(icon(0) == picture("status_bad"));
		CHECK(icon(1) == picture("status_good"));
		CHECK(icon(2) == picture("status_warning"));

		// The selected one stays so when the table is made again.
		dialog.SelectStructure(&tower2);
		CHECK(GetTable(*this).GetSelectedItem() == GetTable(*this).GetItemData()->Last());
		manager->DestroyUnit(&tower);
		dialog.OnUpdate(1000.0f);
		CHECK(GetColumn(*this, 0).size() == 2);
		CHECK(GetTable(*this).GetSelectedItem() == GetTable(*this).GetItemData()->Last());
	}

	TEST_CASE_FIXTURE(DialogPark, "AEntertainmentSummaryDialog: where visitors watch dinosaurs")
	{
		REQUIRE(Toshi::TClass::Find("AVisViewingComponent", nullptr) == &AVisViewingComponent::m_sClass);
		Build("hut");
		AnimatedBuilding& tower =
		    Build("tower", "Building { NumComponents = 1;\nComponent[0] { Type = AVisViewingComponent; } }\n");
		tower.GetCommonBuildingComponent()->HaveIncome(300, APlayerInfo::MONEY_VISITORS);
		auto& component = static_cast<AVisComponent&>(*tower.GetComponent(AVisComponent::m_sClass));
		auto& qualities = const_cast<AHQualities&>(component.GetEnclosureAnalyser()->GetCurrentQualities());
		SetMaxQuality("3");
		qualities.ApplyHabitatEffect(AQualities::QUALITY_VIOLENT, 0.75f, 1.0f);

		auto& dialog = Open<AEntertainmentSummaryDialog>();
		const auto name = Toshi::TCString(tower.GetScreenName().GetLocalisedString());
		const auto income = Toshi::TCString(ALocale::FormatMoney(300).GetLocalisedString());
		CHECK(GetColumn(*this, 0, ENTERTAINMENT) == Names{name.GetString(0)});
		CHECK(GetColumn(*this, 1, ENTERTAINMENT) == Names{"25%"});
		CHECK(GetColumn(*this, 2, ENTERTAINMENT) == Names{"Any dinosaurs"});
		CHECK(GetColumn(*this, 3, ENTERTAINMENT) == Names{income.GetString(0)});

		qualities.SetSpecialisedQuality(AQualities::QUALITY_NON_VIOLENT);
		dialog.OnUpdate(1000.0f);
		CHECK(GetColumn(*this, 1, ENTERTAINMENT) == Names{"0%"});
		CHECK(GetColumn(*this, 2, ENTERTAINMENT) == Names{"Peaceful dinosaurs"});
		SetMaxQuality("0"); // other tests expect that nothing is set
	}

	TEST_CASE_FIXTURE(DialogPark, "the hints take turns")
	{
		Open<AStructureSummaryDialog>();
		const std::string hint = GetHint();
		Close();
		CHECK(GetHint().empty());
		Open<AStructureSummaryDialog>();
		const std::string other = GetHint();
		CHECK(((hint == "First hint" && other == "Second hint") || (hint == "Second hint" && other == "First hint")));
		Close();
		Open<AStructureSummaryDialog>();
		CHECK(GetHint() == hint);
	}
}

TEST_SUITE("The park's dialogs")
{
	TEST_CASE_FIXTURE(DialogPark, "money")
	{
		AParkStatistics& statistics = *AParkManager::GetParkStats();
		jpog::test::g_fillParkAccessors = [&statistics](AAccessorCollection& collection)
		{ collection.AddTable(statistics.GetAccessorTable(), &statistics); };
		statistics.SetStatistic(AParkStatistics::STATISTIC_PARK_GATE_INCOME, 250.0f);
		Open<AParkFinanceDialog>().OnUpdate(1.0f);
		const std::string money = Toshi::TCString(ALocale::FormatMoney(250).GetLocalisedString()).GetString(0);
		CHECK(GetText(FINANCE, "ParkGateIncomeNewQuarter") == "Money " + money);
		CHECK(GetText(FINANCE, "ParkGateIncomeLastQuarter") == "Money 0");
		CHECK(GetHint() == "Money hint");
		Close();
		CHECK(GetHint().empty());
	}

	TEST_CASE("visitors and safety")
	{
		const jpog::test::SpeciesGui park(
		    GetDialogs(), {{"4184", "Guestbook hint"}, {"4185", "Safety hint"}, {"FieldFormat_Number", "Number %1"}});
		const auto getHint = [&park]
		{
			const Toshi::TLString& hint = park.GetState().GetHUDState().GetHintMessage();
			return std::string(Toshi::TCString(hint.GetLocalisedString()).GetString(0));
		};
		AParkInfo& info = *AParkManager::GetParkInfo();
		info.Create();
		jpog::test::g_fillParkAccessors = [&info](AAccessorCollection& collection)
		{ collection.AddTable(info.GetAccessorTable(), &info); };
		park.Open<AParkGuestbookDialog>().ForceUpdateFields();
		CHECK(park.GetText(GUESTBOOK, "VisitorNeutralPopulation") == "0");
		const auto& satisfaction = static_cast<PGUISliderBar&>(park.Find(GUESTBOOK, "VisitorViolentSat"));
		CHECK(satisfaction.GetMaximumValue() == 1.0f);
		CHECK(satisfaction.GetStepValue() == 0.1f);
		CHECK(getHint() == "Guestbook hint");
		park.GetState().RemoveSelf();

		park.Open<AParkSafetyDialog>().ForceUpdateFields();
		CHECK(park.GetText(SAFETY, "BreakoutsTotal") == "Number 0");
		CHECK(static_cast<PGUISliderBar&>(park.Find(SAFETY, "SecurityRating")).GetMaximumValue() == 1.0f);
		CHECK(getHint() == "Safety hint");
		park.GetState().RemoveSelf();
		CHECK(getHint().empty());
		jpog::test::g_fillParkAccessors = nullptr;
	}
}
