#include "game/ADNAInventoryDialog.h"
#include "game/ADefaultState.h"
#include "game/ADinoSummaryDialog.h"
#include "game/ADinopediaState.h"
#include "game/AFossilMarketDialog.h"
#include "game/AModalDialogState.h"
#include "game/SpeciesGui.h"
#include "pguicore/PGUIListItem.h"
#include "pguicore/PGUIRowData.h"
#include "pguicore/PGUITableBox.h"

namespace
{

using Commands = AGUICommands;
using Item = ADinoConstants;
using jpog::test::GuiSystem;
using Toshi::TGUIWidget;

constexpr const char* INVENTORY = "ADNAInventoryDialog";
constexpr const char* MARKET = "AFossilMarketDialog";
constexpr const char* SUMMARY = "ADinoSummaryDialog";

enum : int
{
	STEG,
	BRACH,
	RAPTOR,
	TREX
};

std::string GetDialogs()
{
	for (const Toshi::TClass* used :
	     {&PGUIListBox::m_sClass, &PGUIListItem::m_sClass, &PGUISliderBar::m_sClass, &PGUITableBox::m_sClass})
		REQUIRE(Toshi::TClass::Find(used->GetName(), nullptr) == used);
	const auto labels = [](std::initializer_list<const char*> names)
	{
		std::string text;
		for (const char* name : names)
			text += GuiSystem::Widget("PGUIDialog", name, "Label");
		return text;
	};
	const auto slider = [](const char* name, int maximum)
	{
		return std::string("widget {\ntype = PGUISliderBar;\nname = ") + name +
		       ";\nstyle = Slider;\nEnabled = true;\nVisible = true;\nminvalue = 0;\nmaxvalue = " +
		       std::to_string(maximum) + ";\n}\n";
	};
	std::string text = GuiSystem::Style("List", "PGUIListBox") + GuiSystem::Style("Item", "PGUIListItem") +
	                   GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Style("Table", "PGUITableBox");
	for (const char* dialog : {INVENTORY, MARKET})
		text += GuiSystem::Dialog(dialog) +
		        "widget {\ntype = PGUIListBox;\nname = ItemList;\nstyle = List;\nEnabled = true;\nVisible = true;\n"
		        "listitemstyle = Item;\n}\n" +
		        labels({"ItemListEmpty", "ItemEra", "ItemLocation", "ItemQuality", "ItemQualityLabel", "ItemDiet",
		                "ItemName", "ItemValue", "CurrentHeading", "CurrentDNA", "CurrentLifespan", "CurrentName"}) +
		        GuiSystem::Widget("PGUIPushButton", "CurrentIcon", "CurrentItem") + slider("ItemRating", 5) +
		        slider("CurrentProgress", 1) + GuiSystem::Widget("PGUIPushButton", "QueueIcon4", "CurrentItem") +
		        GuiSystem::Widget("PGUIPushButton", "QueueIcon3", "CurrentItem") +
		        GuiSystem::Widget("PGUIPushButton", "QueueIcon2", "CurrentItem") +
		        GuiSystem::Widget("PGUIPushButton", "QueueIcon1", "CurrentItem");
	text += GuiSystem::Dialog(SUMMARY) +
	        "widget {\ntype = PGUITableBox;\nname = Table;\nstyle = Table;\nEnabled = true;\nVisible = true;\n"
	        "sizemode_vert = fixed;\nheight = 100;\ncolumns = 4;\n";
	for (int i = 0; i < 8; ++i) // the headers, and what draws the rows
		text += GuiSystem::Widget("PGUIDialog", "Cell", "Label");
	text += "}\n" + GuiSystem::Dialog("AMessagePopup") + labels({"Heading", "Message", "ButtonBox"});
	for (const char* button : {"Button1", "Button2", "Button3", "Button4"})
		text += GuiSystem::Widget("PGUIPushButton", button, "CurrentItem");
	return text;
}

struct FossilPark : jpog::test::SpeciesGui
{
	FossilPark()
	    : SpeciesGui(GetDialogs(), {{"4096", "Amber"},
	                                {"4098", "Fossil"},
	                                {"4122", "Buy?"},
	                                {"4123", "Too expensive"},
	                                {"4124", "Warehouse full"},
	                                {"4104", "No room"},
	                                {"4103", "Queue full"},
	                                {"4099", "Sell?"},
	                                {"4121", "Not enough DNA"},
	                                {"4186", "Inventory hint"}})
	{
		park.player.SetInitialMoney(100000);
	}

	ADNAItem* Store(Item::ItemType type, int dino, int crp = 2)
	{
		auto* item = new ADNAItem(type, dino, crp, 0);
		dna->GetItemsStored().InsertTail(item);
		return item;
	}
	ADNAItem* Offer(Item::ItemType type, int dino)
	{
		auto* item = new ADNAItem(type, dino, type == Item::ITEM_TYPE_AMBER ? 5 : 2, 0);
		dna->GetMarketItems().InsertTail(item);
		return item;
	}
	template <class Dialog> Dialog& Open() const
	{
		GetState().TransferControl(new AModalDialogState(&Dialog::m_sClass));
		return GetDialog<Dialog>();
	}
	PGUIListBox& GetList(const char* dialog) const { return static_cast<PGUIListBox&>(Find(dialog, "ItemList")); }
	void Select(const char* dialog, const ADNAItem* item) const
	{
		PGUIListBox& list = GetList(dialog);
		Toshi::TNodeList<PGUIItemData>& items = *list.GetItemData();
		for (PGUIItemData* data = items.Begin(); data != items.End(); data = data->Next())
			if (static_cast<jpog::DNAItemData*>(data)->m_pItem == item)
				list.SelectItem(data);
		CHECK(jpog::GetSelectedDNAItem(list) == item);
	}
	std::vector<std::string> GetItems(const char* dialog) const
	{
		std::vector<std::string> names;
		Toshi::TNodeList<PGUIItemData>& items = *GetList(dialog).GetItemData();
		for (PGUIItemData* data = items.Begin(); data != items.End(); data = data->Next())
			names.push_back(
			    Toshi::TCString(data->GetParameterValues()[0].GetTLString().GetLocalisedString()).GetString(0));
		return names;
	}
	void Answer(bool isYes) const { Press("AMessagePopup", isYes ? "Button1" : "Button3"); }
	bool IsAsking() const { return GetState().IsA(AMessagePopupState::m_sClass); }
	std::string GetMessage() const { return GetText("AMessagePopup", "Message"); }
};

using Names = std::vector<std::string>;

} // namespace

TEST_SUITE("ADNAInventoryDialog")
{
	TEST_CASE("shows the fossils and what they are")
	{
		FossilPark park;
		const ADNAItem* fossil = park.Store(Item::ITEM_TYPE_FOSSIL, RAPTOR);
		const ADNAItem* gold = park.Store(Item::ITEM_TYPE_GOLD, -1);
		park.Dino(RAPTOR).SetDNA(50);
		park.Open<ADNAInventoryDialog>();
		CHECK(jpog::test::g_aEvents.back() == 0x90);
		CHECK(park.GetItems(INVENTORY).size() == 2);
		CHECK(park.GetItems(INVENTORY)[0] == "Unit_raptor");
		CHECK(park.IsVisible(INVENTORY, "ItemList"));
		CHECK_FALSE(park.IsVisible(INVENTORY, "ItemListEmpty"));
		CHECK_FALSE(park.IsVisible(INVENTORY, "CurrentName"));
		CHECK_FALSE(park.IsVisible(INVENTORY, "QueueIcon4"));

		park.Select(INVENTORY, fossil);
		CHECK(park.GetText(INVENTORY, "ItemName") == "Unit_raptor");
		CHECK(park.GetText(INVENTORY, "CurrentDNA") == std::to_string(park.Dino(RAPTOR).GetDNALevel()) + "%");
		CHECK(park.IsVisible(INVENTORY, "CurrentHeading"));
		CHECK(static_cast<PGUISliderBar&>(park.Find(INVENTORY, "ItemRating")).GetCurrentValue() == 2.0f);
		park.Select(INVENTORY, gold);
		CHECK_FALSE(park.IsVisible(INVENTORY, "CurrentHeading"));
		CHECK(static_cast<PGUISliderBar&>(park.Find(INVENTORY, "ItemRating")).GetCurrentValue() == 5.0f);
	}

	TEST_CASE("getting the DNA")
	{
		FossilPark park;
		ADNAItem* items[6];
		for (ADNAItem*& item : items)
			item = park.Store(Item::ITEM_TYPE_FOSSIL, STEG);
		ADNAInventoryDialog& dialog = park.Open<ADNAInventoryDialog>();
		TGUIWidget& list = park.GetList(INVENTORY);
		const auto sequence = [&](const ADNAItem* item)
		{
			park.Select(INVENTORY, item);
			dialog.ProcessCommand(Commands::COMMAND_SEQUENCE, &list);
		};
		sequence(items[1]);
		CHECK(jpog::GetSelectedDNAItem(park.GetList(INVENTORY)) == items[0]); // an original bug: not the next one
		CHECK(park.dna->GetItemsStored().Count() == 5);
		park.dna->UpdateSequencingQueue();
		park.dna->GetAcquisitionEmitter()->Throw(nullptr);
		CHECK(park.dna->GetSequenceItem() == items[1]);
		CHECK(park.IsVisible(INVENTORY, "CurrentName"));
		CHECK(park.GetText(INVENTORY, "CurrentName") == "Unit_steg");
		sequence(items[0]);
		sequence(items[2]);
		CHECK(park.IsVisible(INVENTORY, "QueueIcon4"));
		CHECK(park.IsVisible(INVENTORY, "QueueIcon3"));
		CHECK_FALSE(park.IsVisible(INVENTORY, "QueueIcon2"));

		// The second one in the queue comes first, and goes back to the others.
		dialog.ProcessCommand(Commands::COMMAND_MOVE_UP, &park.Find(INVENTORY, "QueueIcon3"));
		CHECK(park.dna->GetItemsQueued().Begin() == items[2]);
		dialog.ProcessCommand(Commands::COMMAND_REMOVE, &park.Find(INVENTORY, "QueueIcon4"));
		CHECK(park.IsAsking()); // the warehouse has room for two
		CHECK(park.GetMessage() == "No room");
		CHECK(park.dna->GetItemsQueued().Begin() == items[2]);
	}

	TEST_CASE("selling")
	{
		FossilPark park;
		ADNAItem* first = park.Store(Item::ITEM_TYPE_FOSSIL, STEG);
		ADNAItem* second = park.Store(Item::ITEM_TYPE_FOSSIL, BRACH);
		ADNAInventoryDialog& dialog = park.Open<ADNAInventoryDialog>();
		park.Select(INVENTORY, second);
		dialog.ProcessCommand(Commands::COMMAND_SELL, &park.GetList(INVENTORY));
		CHECK(park.GetMessage() == "Sell?");
		park.Answer(false);
		CHECK_FALSE(park.IsAsking());
		CHECK(park.dna->GetItemsStored().Count() == 2);
		park.Select(INVENTORY, second);
		dialog.ProcessCommand(Commands::COMMAND_SELL, &park.GetList(INVENTORY));
		park.Answer(true);
		CHECK_FALSE(park.IsAsking());
		CHECK(park.GetItems(INVENTORY) == Names{"Unit_steg"});
		CHECK(jpog::GetSelectedDNAItem(park.GetList(INVENTORY)) == first); // the one before it
		dialog.ProcessCommand(Commands::COMMAND_SELL, &park.GetList(INVENTORY));
		park.Answer(true);
		CHECK(park.IsVisible(INVENTORY, "ItemListEmpty"));
		CHECK_FALSE(park.IsVisible(INVENTORY, "ItemList"));
	}

	TEST_CASE("leads to the Dinopedia")
	{
		FossilPark park;
		Toshi::TClass* used = &ADinopediaState::m_sClass;
		CHECK(used->IsA(AModalDialogState::m_sClass));
		park.Open<ADNAInventoryDialog>();
		CHECK(park.GetState().ProcessCommand(Commands::COMMAND_CLOSE, nullptr));
		CHECK(&park.GetState() == park.m_pState);
		CHECK(park.GetItems(INVENTORY).empty());
	}
}

TEST_SUITE("AFossilMarketDialog")
{
	TEST_CASE("buying")
	{
		FossilPark park;
		ADNAItem* fossil = park.Offer(Item::ITEM_TYPE_FOSSIL, STEG);
		ADNAItem* amber = park.Offer(Item::ITEM_TYPE_AMBER, TREX);
		AFossilMarketDialog& dialog = park.Open<AFossilMarketDialog>();
		CHECK(jpog::test::g_aEvents.back() == 0x92);
		CHECK(park.GetItems(MARKET) == Names{"Unit_steg Fossil", "Amber"});
		park.Select(MARKET, amber);
		CHECK(park.GetText(MARKET, "ItemName") == "Amber");
		CHECK_FALSE(park.IsVisible(MARKET, "CurrentHeading"));
		park.Select(MARKET, fossil);
		CHECK(park.GetText(MARKET, "ItemName") == "Unit_steg");

		const int money = park.park.player.GetPlayerMoney();
		const int price = fossil->GetBuyValue();
		dialog.ProcessCommand(Commands::COMMAND_PURCHASE, &park.GetList(MARKET));
		CHECK(park.GetMessage() == "Buy?");
		park.Answer(false);
		CHECK_FALSE(park.IsAsking());
		CHECK(park.park.player.GetPlayerMoney() == money);
		dialog.ProcessCommand(Commands::COMMAND_PURCHASE, &park.GetList(MARKET));
		park.Answer(true);
		CHECK_FALSE(park.IsAsking());
		CHECK(park.park.player.GetPlayerMoney() == money - price);
		CHECK(park.GetItems(MARKET) == Names{"Amber"});
		CHECK(jpog::GetSelectedDNAItem(park.GetList(MARKET)) == amber);
		CHECK(park.dna->GetItemsStored().Count() == 1);

		park.Store(Item::ITEM_TYPE_FOSSIL, STEG);
		dialog.ProcessCommand(Commands::COMMAND_PURCHASE, &park.GetList(MARKET));
		CHECK(park.GetMessage() == "Warehouse full");
	}

	TEST_CASE("without money")
	{
		FossilPark park;
		park.park.player.SetInitialMoney(0);
		const ADNAItem* fossil = park.Offer(Item::ITEM_TYPE_FOSSIL, STEG);
		AFossilMarketDialog& dialog = park.Open<AFossilMarketDialog>();
		CHECK((park.GetList(MARKET).GetItemData()->Begin()->GetState() & TGUIWidget::STATE_ENABLED) == 0);
		park.Select(MARKET, fossil);
		dialog.ProcessCommand(Commands::COMMAND_PURCHASE, &park.GetList(MARKET));
		CHECK(park.GetMessage() == "Too expensive");
	}

	TEST_CASE("an empty market")
	{
		FossilPark park;
		park.Open<AFossilMarketDialog>();
		CHECK(park.IsVisible(MARKET, "ItemListEmpty"));
		CHECK_FALSE(park.IsVisible(MARKET, "ItemList"));
		park.Offer(Item::ITEM_TYPE_FOSSIL, STEG);
		park.dna->GetMarketUpdateEmitter()->Throw(nullptr);
		CHECK(park.IsVisible(MARKET, "ItemList"));
		CHECK(park.GetItems(MARKET).size() == 1);
	}
}

TEST_SUITE("ADinoSummaryDialog")
{
	Names GetTable(const FossilPark& park, int column)
	{
		Names values;
		Toshi::TNodeList<PGUIRowData>& rows = *static_cast<PGUITableBox&>(park.Find(SUMMARY, "Table")).GetItemData();
		for (PGUIRowData* row = rows.Begin(); row != rows.End(); row = row->Next())
			values.push_back(
			    Toshi::TCString(row->GetParameterValues(column)->GetTLString().GetLocalisedString()).GetString(0));
		return values;
	}

	TEST_CASE("the species of the park")
	{
		FossilPark park;
		park.Dino(TREX).SetDNA(100);
		park.Dino(BRACH).SetDNA(20);
		park.Dino(STEG).IncreasePopulation(2);
		ADinoSummaryDialog& dialog = park.Open<ADinoSummaryDialog>();
		CHECK(GetTable(park, 0) == Names{"Unit_brach", "Unit_steg", "Unit_trex"});
		CHECK(GetTable(park, 1) == Names{"0", "2", "0"});
		CHECK(GetTable(park, 2) == Names{std::to_string(park.Dino(BRACH).GetDNALevel()) + "%", "0%", "100%"});
		CHECK(GetTable(park, 3)[0] == "Not enough DNA");
		CHECK(GetTable(park, 3)[2] != "Not enough DNA");

		dialog.SelectSpecies(&park.Dino(TREX));
		park.Dino(BRACH).SetCRP(0);
		dialog.OnUpdate(1000.0f);
		CHECK(GetTable(park, 0) == Names{"Unit_steg", "Unit_trex"});
		auto& table = static_cast<PGUITableBox&>(park.Find(SUMMARY, "Table"));
		CHECK(table.GetSelectedItem() == table.GetItemData()->Last());
		CHECK(dialog.ProcessCommand(Commands::COMMAND_GOTO, nullptr)); // there is none
		CHECK(park.IsShown<ADinoSummaryDialog>());
	}
}
