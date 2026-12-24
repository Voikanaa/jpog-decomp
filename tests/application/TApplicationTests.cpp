#include "support/Differential.h"
#include "support/OriginalModule.h"
#include "toshi/application/TApplication.h"

#include <doctest/doctest.h>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace jpog::test;
using Toshi::TApplication;
using Toshi::TKernelInterface;

namespace
{

// An application hides the console the tests may run in: puts it back as it was.
class ConsoleRestorer
{
public:
#ifdef _WIN32
	ConsoleRestorer() : m_bVisible(IsWindowVisible(GetConsoleWindow()) != FALSE) {}
	~ConsoleRestorer() { ShowWindow(GetConsoleWindow(), m_bVisible ? SW_SHOWNA : SW_HIDE); }

private:
	bool m_bVisible;
#endif
};

std::vector<std::string> g_oCalls;
int g_iFrames = 0;         // OnUpdate returns false after this many
int g_iDestroyAtFrame = 0; // or calls Destroy() in this one
bool g_bDestroyResult = true;

class FakeApplication : public TApplication
{
public:
	bool OnCreate(int argc, char** const argv) override
	{
		g_oCalls.push_back("OnCreate " + std::to_string(argc) + " " + argv[0]);
		return argc == 1 && TApplication::OnCreate(argc, argv);
	}
	bool OnUpdate(float deltaTime) override
	{
		g_oCalls.push_back("OnUpdate");
		CHECK(deltaTime >= 0.0f);
		--g_iFrames;
		if (--g_iDestroyAtFrame == 0)
			Destroy();
		return g_iFrames > 0;
	}
	bool OnDestroy() override
	{
		g_oCalls.push_back("OnDestroy");
		return g_bDestroyResult;
	}
};

void Reset(int frames, int destroyAtFrame, bool destroyResult)
{
	g_oCalls.clear();
	g_iFrames = frames;
	g_iDestroyAtFrame = destroyAtFrame;
	g_bDestroyResult = destroyResult;
}

char g_szProgram[] = "jpog";
char* g_aArguments[] = {g_szProgram, nullptr};

} // namespace

// ---------------------------------------------------------------------------------------------
// Unit tests (all platforms)
// ---------------------------------------------------------------------------------------------

TEST_SUITE("TApplication")
{
	TEST_CASE("runs until OnUpdate returns false or Destroy is called")
	{
		[[maybe_unused]] const ConsoleRestorer console;
		FakeApplication application;
		CHECK_FALSE(application.IsCreated());
		CHECK(application.GetKernel() == nullptr);
		application.SetVerbose(false);
		Reset(3, 0, true);
		CHECK(application.Create("Test", 1, g_aArguments));
		CHECK(application.IsCreated());
		CHECK(application.GetKernel() != nullptr);
		CHECK(application.Execute());
		CHECK(g_oCalls == std::vector<std::string>{"OnCreate 1 jpog", "OnUpdate", "OnUpdate", "OnUpdate", "OnDestroy"});
		Reset(100, 2, false);
		CHECK_FALSE(application.Execute());
		CHECK(g_oCalls == std::vector<std::string>{"OnUpdate", "OnUpdate", "OnDestroy"});
	}

	TEST_CASE("copies share the kernel")
	{
		[[maybe_unused]] const ConsoleRestorer console;
		FakeApplication application;
		application.SetVerbose(false);
		CHECK(application.Create("Test", 1, g_aArguments));
		{
			const TApplication copy(application);
			CHECK(application.GetKernel()->GetRefCount() == 2);
			FakeApplication assigned;
			static_cast<TApplication&>(assigned) = application;
			CHECK(application.GetKernel()->GetRefCount() == 3);
			CHECK(assigned.GetKernel() == application.GetKernel());
			CHECK(assigned.IsCreated());
		}
		CHECK(application.GetKernel()->GetRefCount() == 1);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

// ---------------------------------------------------------------------------------------------
// Differential tests
// ---------------------------------------------------------------------------------------------

namespace
{

bool ApplicationMissing()
{
	return !OriginalModule::TApplication().IsLoaded();
}

template <typename Fn> Fn OriginalApplication(const char* mangledName)
{
	const Fn fn = OriginalModule::TApplication().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

} // namespace

TEST_SUITE("TApplication vs original" * doctest::skip(ApplicationMissing()))
{
	TEST_CASE("the same calls in the same order")
	{
		[[maybe_unused]] const ConsoleRestorer console;
		const auto create =
		    OriginalApplication<Method<bool, const char*, int, char**>>("?Create@TApplication@Toshi@@QAE_NPBDHQAPAD@Z");
		const auto execute = OriginalApplication<Method<bool>>("?Execute@TApplication@Toshi@@QAE_NXZ");
		const auto destroy = OriginalApplication<Method<void>>("?Destroy@TApplication@Toshi@@QAEXXZ");
		const auto isCreated = OriginalApplication<Method<bool>>("?IsCreated@TApplication@Toshi@@QAE_NXZ");
		const auto getKernel = OriginalApplication<Method<TKernelInterface*>>(
		    "?GetKernel@TApplication@Toshi@@QAEPAVTKernelInterface@2@XZ");
		const auto setVerbose = OriginalApplication<Method<void, bool>>("?SetVerbose@TApplication@Toshi@@QAEX_N@Z");
		const auto onUpdate = OriginalApplication<Method<bool, float>>("?OnUpdate@TApplication@Toshi@@UAE_NM@Z");

		struct Run
		{
			int argc;
			int frames;
			int destroyAtFrame;
			bool destroyResult;
		};
		for (const Run& run : {Run{1, 1, 0, true}, Run{1, 5, 0, false}, Run{1, 9, 4, true}, Run{0, 2, 0, true}})
		{
			CAPTURE(run.argc);
			CAPTURE(run.frames);
			OriginalObject<FakeApplication> original(OriginalModule::TApplication(), "??0TApplication@Toshi@@QAE@XZ",
			                                         "??1TApplication@Toshi@@UAE@XZ");
			FakeApplication ours;
			setVerbose(original.Get(), false);
			ours.SetVerbose(false);
			CHECK(isCreated(original.Get()) == ours.IsCreated());

			Reset(run.frames, run.destroyAtFrame, run.destroyResult);
			const bool originalCreated = create(original.Get(), "Test", run.argc, g_aArguments);
			const bool originalResult = execute(original.Get());
			const std::vector<std::string> originalCalls = g_oCalls;
			Reset(run.frames, run.destroyAtFrame, run.destroyResult);
			CHECK(ours.Create("Test", run.argc, g_aArguments) == originalCreated);
			CHECK(ours.Execute() == originalResult);
			CHECK(g_oCalls == originalCalls);

			CHECK(isCreated(original.Get()) == ours.IsCreated());
			CHECK(getKernel(original.Get())->GetRefCount() == ours.GetKernel()->GetRefCount());
			CHECK(onUpdate(original.Get(), 0.0f) == ours.TApplication::OnUpdate(0.0f));
			destroy(original.Get());
			ours.Destroy();
			CHECK(onUpdate(original.Get(), 0.0f) == ours.TApplication::OnUpdate(0.0f));
		}
	}

	TEST_CASE("the console")
	{
		[[maybe_unused]] const ConsoleRestorer console;
		const auto show = OriginalApplication<Method<bool, bool>>("?ShowConsole@TApplication@Toshi@@QAE_N_N@Z");
		const auto toggle = OriginalApplication<Method<bool>>("?ToggleConsole@TApplication@Toshi@@QAE_NXZ");
		OriginalObject<FakeApplication> original(OriginalModule::TApplication(), "??0TApplication@Toshi@@QAE@XZ",
		                                         "??1TApplication@Toshi@@UAE@XZ");
		TApplication ours;
		CHECK(show(original.Get(), true) == ours.ShowConsole(true));
		CHECK(show(original.Get(), true) == ours.ShowConsole(true));
		CHECK(toggle(original.Get()) == ours.ToggleConsole());
		CHECK(toggle(original.Get()) == ours.ToggleConsole());
	}
}

#endif
