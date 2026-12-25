// The park's messages in the HUD (AParkEventHudElement) and the state that reads them (AMailReadingState). In the
// program of ParkEventTests.cpp, as they need the real AParkEventSystem.

#include "game/AMailReadingState.h"
#include "game/AParkEventHudElement.h"
#include "game/GuiSystem.h"
#include "game/TestSoundManager.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIListItem.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUITextureSection.h"

#include <algorithm>
#include <doctest/doctest.h>
#include <string>

using jpog::test::GuiSystem;
using jpog::test::Name;
using Toshi::TGUIWidget;
using Commands = AGUICommands;

namespace jpog::test
{

struct MailWindowAccess
{
	// The original keeps the window for ever, but each test has a screen of its own.
	static void Forget() { AMailReadingState::m_pParkEventMessageWindow = nullptr; }
	static TGUIWidget& GetWindow() { return *AMailReadingState::m_pParkEventMessageWindow; }
	static AParkEvent* FindItem(AMailReadingState& state, AParkEventSystem::Folder* folder, int index)
	{
		return state.FindItem(folder, index);
	}
};

} // namespace jpog::test

namespace
{

using jpog::test::MailWindowAccess;

enum : int // the places in Events.ini
{
	START,
	ATTACK,
	PLACE,
	MONEY,
	WEATHER
};

const char* const EVENTS = R"(
Data { lifetime { Low = 180; Medium = 300; High = 420; } }
Start { type = Arnold; priority = Medium; message = Plain; }
Attack { type = Arnold; priority = High; message = Values; param[1] = "%s"; param[2] = "%s"; }
Place { type = Grant; priority = Low; message = Plain; }
Money { type = Grant; priority = High; message = Plain; }
Weather { type = Wu; priority = Low; message = List; param[1] = { $Sun, $Rain }; }
)";

std::string GetDialogs()
{
	std::string text = "[style]\ntype = TGUIStyle;\nname = Mail;\nwidget = PGUIListItem;\n"
	                   "param = {ICON_SEL,ICON_NOTSEL,BACKGROUND};\n\n" +
	                   GuiSystem::Dialog("EventQueueHUD") +
	                   "Visible = true;\nxpos = 10;\nypos = 300;\nwidth = 200;\nheight = 40;\n"
	                   "widget {\ntype = PGUIListBox;\nname = ListBox;\nlistitemstyle = Mail;\n"
	                   "orientation = horizontal;\nEnabled = true;\nVisible = true;\nwidth = 100;\nheight = 30;\n}\n" +
	                   GuiSystem::Widget("PGUIPushButton", "MailIcon", "CurrentItem") +
	                   GuiSystem::Widget("PGUIDialog", "MessageCount", "Label") +
	                   GuiSystem::Dialog("EventMessagePopup");
	for (const char* name : {"SourceTitle", "SourceName", "Urgency", "MailCount", "Message"})
		text += GuiSystem::Widget("PGUIDialog", name, "Label");
	for (const char* name : {"Goto", "Delete"})
		text += GuiSystem::Widget("PGUIPushButton", name, "CurrentItem");
	return text + "widget {\ntype = PGUISliderBar;\nname = PositionBar;\nEnabled = true;\nVisible = true;\n}\n";
}

const char* const PICTURES[] = {"MailGrant",          "MailSattler",         "MailWu",          "MailArnold",
                                "MailIconBackingLow", "MailIconBackingHigh", "MailIconFlagLow", "MailIconFlagHigh"};

class MailSystem : public GuiSystem
{
public:
	MailSystem() : GuiSystem("", GetDialogs()), m_oEvents(m_oManagers.events)
	{
		REQUIRE(Toshi::TClass::Find("PGUIListItem", nullptr) == &PGUIListItem::m_sClass);
		REQUIRE(Toshi::TClass::Find("PGUISliderBar", nullptr) == &PGUISliderBar::m_sClass);
		std::string pictures = "[texturesections]\n";
		for (const char* name : PICTURES)
			pictures += std::string(name) + "\tPictures\t0\t0\t10\t10\t0\tfalse\tfalse\tfalse;\n";
		REQUIRE(m_oGui.Load(pictures));
		std::ofstream(m_oFolder.Get() / "Data/GUI/Events.ini") << EVENTS;
		AddText("Plain", "plain");
		AddText("Values", "%1 attacks %2");
		AddText("List", "Now %1");
		AddText("Sun", "sun");
		AddText("Rain", "rain");
		AddText(8274, "medium");
		AddText(0x1401, "%1 of %2");
		MailWindowAccess::Forget();
		jpog::test::g_bNoParkEvents = false;
		REQUIRE(m_oEvents.OnCreate());
		m_oManagers.time.Create();
	}
	~MailSystem()
	{
		if (&GetStates().GetCurrentGameState() != m_pState)
			GetStates().GetCurrentGameState().RemoveSelf();
		m_oEvents.RemoveAllEvents();
	}

	template <class Name> static void AddText(Name name, const char* text)
	{
		Toshi::TSystem::GetLocale()->Insert(name,
		                                    Toshi::TSystem::GetWStringPool()->Get(Toshi::TWString(text).GetString(0)));
	}
	// As AGameController does.
	AParkEventHudElement& AddElement()
	{
		auto* element = new AParkEventHudElement();
		REQUIRE(element->Init());
		GetSystem().AddHudElement(element);
		element->m_oFolderAddedListener.Connect(&m_oEvents.GetFolderAddedEmitter(), element,
		                                        AParkEventHudElement::OnFolderAdded, 0);
		element->m_oFolderRemovedListener.Connect(&m_oEvents.GetFolderRemovedEmitter(), element,
		                                          AParkEventHudElement::OnFolderRemoved, 0);
		element->m_oEventAddedListener.Connect(&m_oEvents.GetEventAddedEmitter(), element,
		                                       AParkEventHudElement::OnEventChange, 0);
		element->m_oEventRemovedListener.Connect(&m_oEvents.GetEventRemovedEmitter(), element,
		                                         AParkEventHudElement::OnEventChange, 0);
		return *element;
	}
	void Add(int event) { m_oEvents.AddEvent(event, false, 0, 0.0f); }
	Toshi::TObject* FindPicture(const char* name) const
	{
		Toshi::TObject* picture = m_oGui.m_pInterface->FindTextureSection(Name(name));
		REQUIRE(picture != nullptr);
		return picture;
	}

	AParkEventSystem& m_oEvents;
};

TGUIWidget& Child(TGUIWidget& widget, const char* name)
{
	TGUIWidget* child = widget.FindNamedChild(name);
	REQUIRE(child != nullptr);
	return *child;
}

} // namespace

TEST_SUITE("AMailReadingState")
{
	TEST_CASE("the senders in the HUD")
	{
		MailSystem mail;
		mail.Add(START);
		AParkEventHudElement& element = mail.AddElement();
		PGUIListBox& list = element.GetList();
		CHECK(list.GetItemData()->Count() == 1); // that were there before
		CHECK(list.GetSelectedItem() == nullptr);
		PPropertyValue* values = list.GetItemData()->Begin()->GetParameterValues();
		CHECK(values[0].GetTObject() == mail.FindPicture("MailArnold"));
		CHECK(values[1].GetTObject() == mail.FindPicture("MailArnold"));
		CHECK(values[2].GetTObject() == mail.FindPicture("MailIconBackingLow"));
		CHECK_FALSE(element.IsShown()); // until something changes

		TGUIWidget& count = Child(*element.GetWidget(), "MessageCount");
		TGUIWidget& icon = Child(*element.GetWidget(), "MailIcon");
		mail.Add(START);
		CHECK(element.IsShown());
		CHECK(GuiSystem::GetText(count) == "2");
		CHECK(icon.GetParameter(0).GetTObject() == mail.FindPicture("MailIconFlagLow"));
		mail.Add(MONEY);
		CHECK(list.GetItemData()->Count() == 2);
		CHECK(GuiSystem::GetText(count) == "3");
		CHECK(icon.GetParameter(0).GetTObject() == mail.FindPicture("MailIconFlagHigh"));
		values = list.GetItemData()->Last()->GetParameterValues();
		CHECK(values[0].GetTObject() == mail.FindPicture("MailGrant"));
		CHECK(values[2].GetTObject() == mail.FindPicture("MailIconBackingHigh"));

		// Read messages don't count.
		for (AParkEventSystem::Folder* folder = mail.m_oEvents.GetFolders().Begin();
		     folder != mail.m_oEvents.GetFolders().End(); folder = folder->Next())
			for (AParkEvent* event = folder->m_oEvents.Begin(); event != folder->m_oEvents.End(); event = event->Next())
				event->SetRead(true);
		element.UpdateMessages();
		CHECK_FALSE(GuiSystem::IsVisible(count));
		CHECK(element.IsShown());

		// It is there for the button or the list.
		element.SetHudVisibility(static_cast<AGUIGameHUD::HUDComponents>(0x40));
		CHECK(element.IsShown());
		CHECK_FALSE(GuiSystem::IsVisible(list));
		element.SetHudVisibility(static_cast<AGUIGameHUD::HUDComponents>(0x20));
		CHECK(GuiSystem::IsVisible(list));
		element.SetHudVisibility(static_cast<AGUIGameHUD::HUDComponents>(1));
		CHECK_FALSE(element.IsShown());

		CHECK(mail.m_pState->m_aCommands.empty());
		Toshi::TGUIActionEvent action{1};
		static_cast<PGUIButton&>(icon).GetActionEmitter()->Throw(&action);
		CHECK(mail.m_pState->m_aCommands == std::vector<int>{Commands::COMMAND_MAIL});

		mail.m_oEvents.RemoveEvent(mail.m_oEvents.GetFolders().Begin()->m_oEvents.Begin());
		mail.m_oEvents.RemoveAllEvents();
		CHECK(list.GetItemData()->Count() == 0);
		CHECK_FALSE(element.IsVisible());
	}

	TEST_CASE("the size of the HUD's part")
	{
		MailSystem mail;
		mail.Add(START);
		AParkEventHudElement& element = mail.AddElement();
		const int right = mail.m_oGui.m_pScreen->GetWidth() - AGUISystem::SCREEN_MARGIN_RIGHT;
		int x = 0;
		int y = 0;
		element.GetPosition(x, y);
		CHECK(x + element.GetWidth() == right);
		TGUIWidget* back = mail.GetSystem().GetHUDDialog(AGUISystem::HUD_BACK);
		int backX = 0;
		int backY = 0;
		back->GetPosition(backX, backY);
		element.SetOpen(true);
		element.GetPosition(x, y);
		CHECK(x == backX + back->GetWidth());
		CHECK(x + element.GetWidth() == right);
	}

	TEST_CASE("reads the messages")
	{
		MailSystem mail;
		AParkEventHudElement& element = mail.AddElement();
		mail.Add(START);
		mail.m_oEvents.AddEvent(ATTACK, PPropertyValue(GuiSystem::Text("Rex")), PPropertyValue(GuiSystem::Text("Bob")),
		                        false, 0, 0.0f);
		mail.m_oEvents.AddLocationEvent(PLACE, Toshi::TVector3(1.0f, 0.0f, 2.0f));
		mail.m_oEvents.AddEvent(WEATHER, PPropertyValue(1), false, 0, 0.0f);
		auto* state = new AMailReadingState();
		TGUIWidget& window = MailWindowAccess::GetWindow();
		CHECK_FALSE(GuiSystem::IsVisible(window));
		mail.GetStates().TransferControl(state);
		CHECK(state->GetHUDState().GetHUD() == ((0x5924B | 0x4020) & ~0x8002));

		// The first sender's oldest message, in a window above the senders. The newest was there for a moment.
		CHECK(GuiSystem::IsVisible(window));
		AParkEventSystem::Folder* arnold = element.GetFolder(element.GetList().GetSelectedItem());
		REQUIRE(arnold != nullptr);
		REQUIRE(arnold->m_iSender == AParkEventInfo::SENDER_ARNOLD);
		const auto text = [&window](const char* name) { return GuiSystem::GetText(Child(window, name)); };
		CHECK(text("Message") == "plain");
		CHECK(text("MailCount") == "2 of 2");
		CHECK(text("Urgency") == "medium");
		CHECK(arnold->m_oEvents.Last()->IsRead());
		CHECK(arnold->m_oEvents.Begin()->IsRead());
		CHECK_FALSE(GuiSystem::IsVisible(Child(window, "Goto")));
		auto& slider = static_cast<PGUISliderBar&>(Child(window, "PositionBar"));
		CHECK(slider.GetMaximumValue() == 1.0f);
		CHECK(slider.GetCurrentValue() == 1.0f);
		int x = 0;
		int y = 0;
		element.GetPosition(x, y);
		int windowX = 0;
		int windowY = 0;
		window.GetPosition(windowX, windowY);
		CHECK(windowX == x);
		CHECK(windowY + window.GetHeight() == y - 8);
		CHECK(window.GetWidth() == std::min(element.GetWidth(), 400));

		CHECK(state->ProcessCommand(Commands::COMMAND_DOWN, nullptr)); // there is none after it
		CHECK(text("MailCount") == "2 of 2");
		CHECK(state->ProcessCommand(Commands::COMMAND_UP, nullptr));
		CHECK(text("MailCount") == "1 of 2");
		CHECK(text("Message") == "Rex attacks Bob");
		CHECK_FALSE(GuiSystem::IsVisible(Child(window, "Urgency"))); // without a text
		CHECK(state->ProcessCommand(Commands::COMMAND_PREV_SELECTION, nullptr));
		CHECK(text("MailCount") == "1 of 2");
		CHECK(state->ProcessCommand(Commands::COMMAND_NEXT_SELECTION, nullptr));
		CHECK(text("MailCount") == "2 of 2");
		Toshi::TGUIValueChangeEvent moved(0);
		slider.GetValueEmitter()->Throw(&moved);
		CHECK(text("MailCount") == "1 of 2");
		CHECK(MailWindowAccess::FindItem(*state, arnold, 0) == arnold->m_oEvents.Begin());
		CHECK(MailWindowAccess::FindItem(*state, arnold, 1) == arnold->m_oEvents.Last());
		CHECK(MailWindowAccess::FindItem(*state, arnold, 5) == arnold->m_oEvents.End());

		// A new message changes the number of the one that is shown.
		mail.Add(START);
		CHECK(text("MailCount") == "1 of 3");

		// The other senders, by their faces.
		PGUIItemData* item = element.GetList().GetItemData()->Begin();
		while (element.GetFolder(item)->m_iSender != AParkEventInfo::SENDER_WU)
			item = item->Next();
		element.GetList().SelectItem(item);
		CHECK(text("Message") == "Now rain");
		CHECK(text("MailCount") == "1 of 1");

		// Deleting the only one of a sender goes to the next sender.
		CHECK(state->ProcessCommand(Commands::COMMAND_MAIL_DELETE, nullptr));
		CHECK(element.GetList().GetItemData()->Count() == 2);
		CHECK(text("Message") != "Now rain");

		CHECK(state->ProcessCommand(Commands::COMMAND_MAIL, nullptr));
		CHECK(&mail.GetStates().GetCurrentGameState() == mail.m_pState);
		CHECK_FALSE(GuiSystem::IsVisible(window));
		CHECK(element.GetList().GetSelectedItem() == nullptr);
		CHECK(GuiSystem::GetText(Child(window, "Message")).empty());
	}

	TEST_CASE("deletes messages")
	{
		MailSystem mail;
		mail.AddElement();
		for (int i = 0; i < 3; ++i)
			mail.Add(START);
		auto* state = new AMailReadingState();
		mail.GetStates().TransferControl(state);
		TGUIWidget& window = MailWindowAccess::GetWindow();
		const auto count = [&window] { return GuiSystem::GetText(Child(window, "MailCount")); };
		CHECK(count() == "3 of 3");
		Toshi::TGUIActionEvent action{1};
		auto& button = static_cast<PGUIButton&>(Child(window, "Delete"));
		button.GetActionEmitter()->Throw(&action);
		CHECK(count() == "2 of 2"); // the one before it
		// Another one goes.
		mail.m_oEvents.RemoveEvent(mail.m_oEvents.GetFolders().Begin()->m_oEvents.Begin());
		CHECK(count() == "1 of 1");
		// This message has nothing to go to.
		static_cast<PGUIButton&>(Child(window, "Goto")).GetActionEmitter()->Throw(&action);
		CHECK(&mail.GetStates().GetCurrentGameState() == state);
		// The state goes with the last one.
		button.GetActionEmitter()->Throw(&action);
		CHECK(&mail.GetStates().GetCurrentGameState() == mail.m_pState);
	}
}
