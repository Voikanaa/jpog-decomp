// AParkEventSystem and its events. This is a program of its own, as the other tests only write down the numbers of the
// events.

#include "game/AConstants.h"
#include "game/AParkEventSystem.h"
#include "game/OriginalSaves.h"
#include "game/SaveFixture.h"
#include "game/TestGameKernel.h"
#include "game/TestParkManagers.h"
#include "game/TestParkState.h"
#include "game/TestSoundManager.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "toshi/kernel/TLocale.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using jpog::test::g_aChannels;
using Toshi::TPCString;
using Toshi::TPWString;
using Toshi::TSystem;

namespace
{

enum : int // the places in Events.ini
{
	START,
	ATTACK,
	CROWD,
	FOR_EVER,
	LUDLOW,
	HAMMOND,
	HATCHED,
	REPAIRED,
	RESEARCHED,
	OLD_STYLE,
	SILENT,
	DIALOG
};

const char* const EVENTS = R"(
Data { lifetime { Low = 180; Medium = 300; High = 420; } }
Start { type = Arnold; priority = Medium; message = Text; param[1] = "%s"; }
Attack { type = Arnold; priority = High; message = Text; param[1] = "%s"; param[2] = "%d"; }
Crowd { type = Arnold; priority = Low; message[2] = Two; message[4] = Four; }
ForEver { type = Wu; priority = Low; message = Text; lifetime = -1; }
FromLudlow { type = Ludlow; priority = Low; message = Text; lifetime = 60; }
FromHammond { type = Hammond; priority = High; message = Text; delete = { FromLudlow }; }
Hatched { type = Wu; priority = Medium; message = Text; delete { event = Hatched; matchparams = { 2 }; } }
Repaired { type = Virtual; delete = { Attack, Hatched }; }
Researched { type = Virtual; delete { event = Attack; matchparams = { 1, 2 }; } }
OldStyle = { Grant, High, Text };
Silent { type = Grant; priority = High; message = NoText; }
Dialog { type = Grant; priority = Low; message = Text; dialog = AParkEvent; reset_period = 2.5; }
)";

void AddText(const char* name, const char* text)
{
	TSystem::GetLocale()->Insert(name, TSystem::GetWStringPool()->Get(Toshi::TWString(text).GetString(0)));
}

struct EventFixture
{
	EventFixture() : folder("jpog_events"), events(managers.events)
	{
		std::filesystem::create_directories(folder.Get() / "Data/GUI");
		std::ofstream(folder.Get() / "Data/GUI/Events.ini") << EVENTS;
		jpog::test::SetGameFolder(folder.Get());
		for (const char* name : {"Text", "Two", "Four"})
			AddText(name, name);
		AddText("NoText", "");
		jpog::test::g_oFeatures.ClearAll();
		jpog::test::g_bNoParkEvents = false;
		REQUIRE(events.OnCreate());
		managers.time.Create();
	}
	~EventFixture() { events.RemoveAllEvents(); }

	void Add(int event) const { events.AddEvent(event, false, 0, 0.0f); }
	void Add(int event, int value, int value2) const
	{
		events.AddEvent(event, PPropertyValue(value), PPropertyValue(value2), false, 0, 0.0f);
	}
	void Wait(float seconds) { managers.time.IncrementTime(seconds, true); }
	// The numbers of the events in each folder.
	std::vector<std::vector<int>> GetFolders() const
	{
		std::vector<std::vector<int>> folders;
		for (const auto* list = events.GetFolders().Begin(); list != events.GetFolders().End(); list = list->Next())
		{
			auto& numbers = folders.emplace_back();
			for (const AParkEvent* event = list->m_oEvents.Begin(); event != list->m_oEvents.End();
			     event = event->Next())
				numbers.push_back(event->GetInfo().m_iId);
		}
		return folders;
	}
	AParkEvent& GetFirst() const { return *events.GetFolders().Begin()->m_oEvents.Begin(); }

	using Folders = std::vector<std::vector<int>>;

	jpog::test::TemporaryFolder folder;
	TestGameKernel kernel;
	AUnitManager units;
	jpog::test::ParkManagerAccess managers;
	ASoundManager sounds;
	AParkEventSystem& events;
};

struct Counter
{
	static bool TSTDCALL OnEvent(Counter* counter, AParkEventSystem*, AParkEvent* event)
	{
		counter->events.push_back(event != nullptr ? event->GetInfo().m_iId : -1);
		return true;
	}
	static bool TSTDCALL OnFolder(Counter* counter, AParkEventSystem*, AParkEventSystem::Folder* folder)
	{
		counter->events.push_back(folder != nullptr ? 100 + folder->m_iSender : -100);
		return true;
	}
	std::vector<int> events;
};

} // namespace

TEST_SUITE("AParkEventSystem")
{
	TEST_CASE_FIXTURE(EventFixture, "descriptions")
	{
		CHECK(AParkEventSystem::GetParkEventSystem() == &events);
		const AParkEventInfo& attack = *events.GetParkEventInfo(ATTACK);
		CHECK(attack.m_iId == ATTACK);
		CHECK(attack.m_iPriority == AParkEventInfo::PRIORITY_HIGH);
		CHECK(attack.m_iSender == AParkEventInfo::SENDER_ARNOLD);
		CHECK(attack.m_fLifeTime == 420.0f);
		CHECK(attack.m_aMessages.GetNumElements() == 1);
		CHECK(attack.m_aMessages[0].count == 1);
		REQUIRE(attack.m_aValues.GetNumElements() == 2);
		CHECK(attack.m_aValues[1] == TSystem::GetWStringPool()->Get(Toshi::TWString("%d").GetString(0)));
		CHECK(events.GetParkEventInfo(CROWD)->m_aMessages[1].count == 4);
		CHECK(events.GetParkEventInfo(FOR_EVER)->m_fLifeTime == -1.0f);
		CHECK(events.GetParkEventInfo(LUDLOW)->m_fLifeTime == 60.0f);
		const AParkEventInfo& old = *events.GetParkEventInfo(OLD_STYLE);
		CHECK(old.m_iSender == AParkEventInfo::SENDER_GRANT);
		CHECK(old.m_iPriority == AParkEventInfo::PRIORITY_HIGH);
		CHECK(old.m_aMessages.GetNumElements() == 1);
		const AParkEventInfo& dialog = *events.GetParkEventInfo(DIALOG);
		CHECK(dialog.m_pDialog == &AParkEvent::m_sClass);
		CHECK(dialog.m_fResetPeriod == 2.5f);
		const AParkEventInfo& researched = *events.GetParkEventInfo(RESEARCHED);
		REQUIRE(researched.m_oFilters.Count() == 1);
		CHECK(researched.m_oFilters.Begin()->m_iEvent == ATTACK);
		CHECK(researched.m_oFilters.Begin()->m_aMatchingValues[1] == 1);
		CHECK(events.EventNameToId(TSystem::GetCStringPool()->Get("FromHammond")) == HAMMOND);
		CHECK(events.EventNameToId(TSystem::GetCStringPool()->Get("Nothing")) == 0);
	}

	TEST_CASE_FIXTURE(EventFixture, "folders")
	{
		CHECK(events.IsFolderSetEmpty());
		Add(START);
		Wait(1.0f);
		Add(ATTACK);
		Wait(1.0f);
		Add(START);
		Add(FOR_EVER);
		CHECK(GetFolders() == Folders{{ATTACK, START, START}, {FOR_EVER}});
		CHECK(events.GetFolderCount() == 2);
		CHECK(events.CountTotalMessages() == 4);
		CHECK(events.CountUnreadMessages() == 4);
		GetFirst().SetRead(true);
		CHECK(events.CountUnreadMessages() == 3);
		const AParkEventSystem::Folder& arnold = *events.GetFolders().Begin();
		CHECK(arnold.m_iPriority == AParkEventInfo::PRIORITY_HIGH);
		CHECK(arnold.m_iSender == AParkEventInfo::SENDER_ARNOLD);
		AParkEvent* newest = GetFirst().Next();
		CHECK(newest->GetTime() == 2.0f);
		int index = 0;
		int count = 0;
		events.FindEventIndex(newest, index, count);
		CHECK(index == 2);
		CHECK(count == 3);

		events.RemoveEvent(&GetFirst());
		CHECK(arnold.m_iPriority == AParkEventInfo::PRIORITY_MEDIUM);
		events.RemoveEvent(events.GetFolders().Last()->m_oEvents.Begin());
		CHECK(GetFolders() == Folders{{START, START}});
		events.RemoveAllEvents();
		CHECK(events.IsFolderSetEmpty());

		// The owners share one.
		Add(HAMMOND);
		Add(LUDLOW);
		CHECK(GetFolders() == Folders{{HAMMOND, LUDLOW}});
	}

	TEST_CASE_FIXTURE(EventFixture, "listeners")
	{
		Counter counter;
		Toshi::TListener<Counter, AParkEventSystem, AParkEvent> added;
		Toshi::TListener<Counter, AParkEventSystem, AParkEvent> removed;
		Toshi::TListener<Counter, AParkEventSystem, AParkEventSystem::Folder> folderAdded;
		Toshi::TListener<Counter, AParkEventSystem, AParkEventSystem::Folder> folderRemoved;
		added.Connect(&events.GetEventAddedEmitter(), &counter, Counter::OnEvent, 0);
		removed.Connect(&events.GetEventRemovedEmitter(), &counter, Counter::OnEvent, 0);
		folderAdded.Connect(&events.GetFolderAddedEmitter(), &counter, Counter::OnFolder, 0);
		folderRemoved.Connect(&events.GetFolderRemovedEmitter(), &counter, Counter::OnFolder, 0);
		Add(START);
		CHECK(counter.events == std::vector<int>{103, START});
		Add(ATTACK);
		counter.events.clear();
		events.RemoveEvent(&GetFirst());
		CHECK(counter.events == std::vector<int>{ATTACK});
		events.RemoveEvent(&GetFirst());
		CHECK(counter.events == std::vector<int>{ATTACK, 103, START});
		Add(FOR_EVER);
		counter.events.clear();
		events.RemoveAllEvents();
		CHECK(counter.events == std::vector<int>{102, -1});
		added.Disconnect();
		removed.Disconnect();
		folderAdded.Disconnect();
		folderRemoved.Disconnect();
	}

	TEST_CASE_FIXTURE(EventFixture, "which message")
	{
		std::vector<std::string> texts;
		for (int i = 0; i < 8; ++i)
		{
			Add(CROWD);
			if (events.IsFolderSetEmpty())
				texts.emplace_back();
			else
				texts.emplace_back(GetFirst().GetMessageText().GetIdentifierString().GetString(0));
			events.RemoveAllEvents();
		}
		CHECK(texts == std::vector<std::string>{"", "Two", "", "Four", "", "", "", "Four"});
		Add(SILENT);
		CHECK(events.IsFolderSetEmpty());
	}

	TEST_CASE_FIXTURE(EventFixture, "features and pauses")
	{
		jpog::test::g_oFeatures.SetFeatureAllowed(TSystem::GetCStringPool()->Get("Start"), false);
		Add(START);
		CHECK(events.IsFolderSetEmpty());
		events.AddLocationEvent(START, Toshi::TVector3(0.0f, 0.0f, 0.0f)); // these don't ask
		CHECK(events.CountTotalMessages() == 1);
		events.RemoveAllEvents();
		jpog::test::g_bNoParkEvents = true;
		Add(ATTACK);
		events.AddLocationEvent(ATTACK, Toshi::TVector3(0.0f, 0.0f, 0.0f));
		events.AddUnitEvent(ATTACK, Toshi::TManagedPtr<AUnitProxy>());
		CHECK(events.IsFolderSetEmpty());
		jpog::test::g_bNoParkEvents = false;
		jpog::test::g_oFeatures.ClearAll();
	}

	TEST_CASE_FIXTURE(EventFixture, "sounds")
	{
		const auto play = [&](int event)
		{
			g_aChannels.clear();
			Add(event);
			return g_aChannels.empty() ? -1 : g_aChannels.begin()->second.sound;
		};
		CHECK(play(START) == -1); // the park has just begun
		Wait(1.0f);
		CHECK(play(START) == 0x227);
		CHECK(play(ATTACK) == 0x228);
		CHECK(play(FOR_EVER) == 0x223);
		CHECK(play(LUDLOW) == 0x22B);
		CHECK(play(HAMMOND) == 0x22A);
		CHECK(play(OLD_STYLE) == 0x220);
	}

	TEST_CASE_FIXTURE(EventFixture, "old messages go")
	{
		std::ofstream(folder.Get() / "Data/Constant.ini")
		    << "FloatConstants { ParkEventCheckForExpiredMailPeriod = 5; }\nIntConstants { }\n";
		AConstants::Initialise();
		Add(LUDLOW);
		Add(FOR_EVER);
		Add(START);
		events.OnUpdate(1.0f);
		Wait(60.0f);
		events.OnUpdate(4.0f); // looks every five seconds
		CHECK(events.CountTotalMessages() == 3);
		events.OnUpdate(1.5f);
		CHECK(GetFolders() == Folders{{FOR_EVER}, {START}});
		Wait(1000.0f);
		events.OnUpdate(6.0f);
		CHECK(GetFolders() == Folders{{FOR_EVER}});
	}

	TEST_CASE_FIXTURE(EventFixture, "events that remove others")
	{
		Add(LUDLOW);
		Add(HAMMOND);
		CHECK(GetFolders() == Folders{{HAMMOND}});
		events.RemoveAllEvents();

		Add(HATCHED, 1, 7);
		Add(HATCHED, 2, 8);
		Add(HATCHED, 3, 7); // instead of the first
		REQUIRE(events.CountTotalMessages() == 2);
		CHECK(GetFirst().GetValue(0) == 3);
		CHECK(GetFirst().Next()->GetValue(0) == 2);

		Add(ATTACK, 1, 2);
		Add(RESEARCHED, 1, 3);
		CHECK(events.CountTotalMessages() == 3);
		Add(RESEARCHED, 1, 2);
		CHECK(GetFolders() == Folders{{HATCHED, HATCHED}});
		Add(REPAIRED);
		CHECK(events.IsFolderSetEmpty());
	}

	TEST_CASE_FIXTURE(EventFixture, "units")
	{
		TestUnit unit;
		TestUnit other;
		Toshi::TManagedPtr<AUnitProxy> proxy;
		Toshi::TManagedPtr<AUnitProxy> otherProxy;
		units.UnitRetrieveByUID(7, proxy);
		units.UnitRetrieveByUID(8, otherProxy);
		proxy->SetUnit(&unit);
		otherProxy->SetUnit(&other);
		events.AddUnitEvent(ATTACK, proxy, PPropertyValue(1));
		events.AddUnitEvent(ATTACK, otherProxy, PPropertyValue(1), PPropertyValue(2));
		Add(ATTACK);
		REQUIRE(events.CountTotalMessages() == 3);
		AParkEvent::ActionType action = AParkEvent::ACTION_NONE;
		CHECK_FALSE(GetFirst().CanDoAction(action));
		events.AddUnitEvent(REPAIRED, proxy); // only about the unit
		CHECK(events.CountTotalMessages() == 2);

		AParkEvent& event = *GetFirst().Next();
		REQUIRE(event.IsA(AParkEventUnit::m_sClass));
		CHECK(static_cast<AParkEventUnit&>(event).GetUnit().Get() == otherProxy.Get());
		CHECK(event.GetNumValues() == 2);
		CHECK(event.CanDoAction(action));
		CHECK(action == AParkEvent::ACTION_GO_TO);
		otherProxy->SetUnit(nullptr);
		CHECK_FALSE(event.CanDoAction(action));
		event.DoAction(); // nothing
		proxy->SetUnit(nullptr);
		events.RemoveAllEvents();
	}

	TEST_CASE_FIXTURE(EventFixture, "saving")
	{
		Wait(3.5f);
		Add(ATTACK, 4, 5);
		events.AddLocationEvent(START, Toshi::TVector3(1.0f, 2.0f, 3.0f), PPropertyValue(6));
		GetFirst().SetRead(true);
		Toshi::TManagedPtr<AUnitProxy> proxy;
		units.UnitRetrieveByUID(7, proxy);
		events.AddUnitEvent(FOR_EVER, proxy);
		Add(DIALOG);
		AParkEventSystem other;
		other.OnCreate();
		const std::string text = jpog::test::CheckSaved(events, other);
		CHECK(text.find("NumFolders = 3;") != std::string::npos);
		CHECK(text.find("Type = AParkEventLocation;") != std::string::npos);
		CHECK(text.find("Location = {1f,2f,3f};") != std::string::npos);
		CHECK(text.find("Message = $Text;") != std::string::npos);
		CHECK(other.CountUnreadMessages() == 3);
		AParkEvent::ActionType action = AParkEvent::ACTION_NONE;
		CHECK(other.GetFolders().Last()->m_oEvents.Begin()->CanDoAction(action));
		CHECK(action == AParkEvent::ACTION_GO_TO);
		other.RemoveAllEvents();
	}

	TEST_CASE("the original's data")
	{
		const std::filesystem::path original = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/GUI/Events.ini";
		if (!std::filesystem::exists(original))
			return;
		EventFixture fixture;
		const std::filesystem::path file = fixture.folder.Get() / "Data/GUI/Events.ini";
		std::filesystem::copy_file(original, file, std::filesystem::copy_options::overwrite_existing);
		AParkEventSystem& events = fixture.events;
		REQUIRE(events.OnCreate());
		CHECK(events.EventNameToId(TSystem::GetCStringPool()->Get("ParkHerbAttackFence")) == 4);
		const int anti = events.EventNameToId(TSystem::GetCStringPool()->Get("GeneticsLabAntiEvent"));
		CHECK(anti > 140);
		CHECK(events.GetParkEventInfo(anti)->m_iSender == AParkEventInfo::SENDER_VIRTUAL);
		CHECK(events.GetParkEventInfo(anti)->m_oFilters.Count() > 5);

		// The saves were written with an older file, where the events had other numbers. All that they have were of
		// medium priority but one.
		{
			std::ofstream events155(file);
			for (int i = 0; i < 155; ++i)
				events155 << "Event" << i << " { type = Grant; priority = " << (i == 138 ? "Low" : "Medium")
				          << "; message = Text; }\n";
		}
		REQUIRE(events.OnCreate());
		// The units don't exist here. Loading turns around events of the same time, as in the original.
		CHECK(jpog::test::CheckOriginalSaves(
		          "ParkEvents", [&](ASaveData& data) { events.DeserialiseFolders(data); }, [&](ASaveData& data)
		          { events.SerialiseFolders(data); }, "\tUnit = |EventID = 9[23];|\\$Fossil_(Idle|NewTeamHint);", "$^",
		          std::string(), std::string(), "AParkEventSystem") > 10);
	}
}
