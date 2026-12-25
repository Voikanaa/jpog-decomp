#include "game/ALoadTimeProfiler.h"
#include "game/AMainTask.h"
#include "game/ATrigger.h"
#include "game/ATriggerManager.h"
#include "game/SaveFixture.h"
#include "game/TestGameKernel.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <doctest/doctest.h>
#include <fstream>
#include <iterator>
#include <string>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

namespace
{

class TestTrigger : public ATrigger
{
public:
	TestTrigger() = default;
	explicit TestTrigger(const char* name) : ATrigger(TCString(name)) {}
	TClass& GetClass() const override;
	int GetId() const { return m_iId; }

	static TClass m_sClass;
	bool m_bCondition = false;

protected:
	bool IsConditionMet(float) override { return m_bCondition; }

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};
JPOG_DEFINE_CLASS(TestTrigger, ATrigger)

} // namespace

TEST_CASE("ATrigger: once, or again after a delay")
{
	TestGameKernel kernel; // no time passes
	TestTrigger trigger("gate");
	CHECK_FALSE(trigger.IsTriggered());
	trigger.m_bCondition = true;
	CHECK(trigger.IsTriggered());
	CHECK_FALSE(trigger.IsTriggered());
	trigger.ResetTrigger();
	CHECK(trigger.IsTriggered());
	trigger.SetResetDelay(0.0f);
	trigger.SetNeverReset(false);
	trigger.ResetTrigger();
	CHECK(trigger.IsTriggered());
	CHECK(trigger.IsTriggered()); // no delay
}

TEST_CASE("ATriggerManager: a list of triggers")
{
	TestGameKernel kernel;
	ATriggerManager manager;
	auto* first = new TestTrigger("first");
	auto* second = new TestTrigger("second");
	CHECK(manager.AddTrigger(first) == 0);
	CHECK(manager.AddTrigger(second) == 1);
	CHECK(manager.GetTriggerCount() == 2);
	CHECK(manager.GetTriggerFromIndex(1) == second);
	CHECK(manager.GetTriggerFromIndex(2) == nullptr);
	CHECK(manager.GetTriggerFromName(TCString("first")) == second); // quirk: any other name
	CHECK(manager.OnUpdate(0.1f));

	ATriggerManager other;
	const std::string text = jpog::test::CheckSaved(manager, other);
	CHECK(text.find("ClassIndex") != std::string::npos); // the second one is of a known class
	REQUIRE(other.GetTriggerCount() == 2);
	CHECK(static_cast<TestTrigger*>(other.GetTriggerFromIndex(1))->GetId() == 1);

	manager.DeleteTrigger(0);
	CHECK(manager.GetTriggerFromIndex(0) == second);
	manager.DeleteTrigger(TCString("nonsense"));
	CHECK(manager.GetTriggerCount() == 0);
}

TEST_CASE("AMainTask: counts its time")
{
	TestGameKernel kernel;
	AMainTask task;
	CHECK(task.OnUpdate(0.5f));
	CHECK(task.OnChildDying(nullptr));
}

TEST_CASE("ALoadTimeProfiler: writes a file")
{
	TestGameKernel kernel;
	const jpog::test::TemporaryFolder folder("jpog_profiler");
	const TCString log(("abs:" + (folder.Get() / "load.txt").generic_string()).c_str());
	ALoadTimeProfiler* profiler = ALoadTimeProfiler::Instance();
	CHECK(profiler == ALoadTimeProfiler::Instance());
	profiler->ProfileBegin(log, TCString("all"));
	profiler->ProfileBegin(log, TCString("part"));
	profiler->ProfileEnd();
	profiler->ProfileEnd();
	profiler->ProfileEnd(); // nothing left
	std::ifstream file(folder.Get() / "load.txt", std::ios::binary);
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	CHECK(text.rfind("Test String.", 0) == 0);
	const size_t part = text.find("\t   part\n");
	CHECK(text.find("LoadTime\tProfile Name\n") < part);
	CHECK(part < text.find("\tall\n"));

	Toshi::TDateTime time = {};
	time.m_usYear = 2003;
	time.m_ucMonth = 2;
	time.m_ucDay = 14;
	time.m_ucHour = 9;
	time.m_ucMinute = 5;
	TCString name;
	profiler->FormatFileName(time, TCString("log.txt"), name);
	CHECK(std::string(name.GetString(0)) == "1422003_95_log.txt");
}
