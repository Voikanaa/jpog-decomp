// Programs that crash on purpose: this one starts itself again for that.

#define DOCTEST_CONFIG_IMPLEMENT
#include "game/CrashHandler.h"

#include <windows.h>
#include <algorithm>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

namespace
{

const char* const MESSAGE_FILE = "message.txt"; // instead of a message box

volatile int g_iAlways = 1;

__declspec(noinline) void WriteToNull()
{
	int* volatile nowhere = nullptr;
	*nowhere = g_iAlways;
}

__declspec(noinline) void CallNull()
{
	using Function = void (*)();
	const volatile Function nothing = nullptr;
	nothing();
	g_iAlways = 2; // or the call would be a jump that leaves no return address
}

__declspec(noinline) int UseAllStack(int depth)
{
	volatile char block[4096];
	block[0] = static_cast<char>(depth);
	return g_iAlways != 0 ? UseAllStack(depth + 1) + block[0] : 0;
}

void Crash(const std::string& kind)
{
	if (kind == "write")
		WriteToNull();
	else if (kind == "call")
		CallNull();
	else if (kind == "stack")
		UseAllStack(0);
}

std::string ReadText(const fs::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), {}};
}

struct Folder
{
	explicit Folder(const wchar_t* name) : path(fs::temp_directory_path() / name)
	{
		fs::remove_all(path);
		fs::create_directories(path);
	}
	Folder(const Folder&) = delete;
	Folder& operator=(const Folder&) = delete;
	~Folder()
	{
		std::error_code error; // the second program may still be ending there
		fs::remove_all(path, error);
	}

	const fs::path path;
};

struct Report
{
	DWORD exitCode = 0;
	std::string text;
	std::uintmax_t dumpSize = 0;
	std::string message; // the report that the second program was told about
	std::size_t count = 0;
};

Report RunAndCrash(const fs::path& folder, const wchar_t* kind)
{
	wchar_t program[MAX_PATH] = L"";
	GetModuleFileNameW(nullptr, program, MAX_PATH);
	std::wstring command = L"\"" + std::wstring(program) + L"\" --crash " + kind;
	STARTUPINFOW startup{};
	startup.cb = sizeof(startup);
	PROCESS_INFORMATION process{};
	REQUIRE(CreateProcessW(program, command.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &startup,
	                       &process));
	CHECK(WaitForSingleObject(process.hProcess, 60'000) == WAIT_OBJECT_0);
	Report report;
	GetExitCodeProcess(process.hProcess, &report.exitCode);
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);

	for (int i = 0; i < 200 && report.message.empty(); ++i)
	{
		Sleep(50);
		report.message = ReadText(folder / MESSAGE_FILE);
	}
	fs::path newest;
	for (const auto& entry : fs::directory_iterator(folder / "crashes"))
	{
		if (entry.path().extension() != ".log")
			continue;
		++report.count;
		newest = std::max(newest, entry.path());
	}
	report.text = ReadText(newest);
	CHECK(report.message == newest.filename().string());
	report.dumpSize = fs::file_size(newest.replace_extension(".dmp"));
	return report;
}

bool Contains(const std::string& text, const char* part)
{
	return text.find(part) != std::string::npos;
}

} // namespace

TEST_SUITE("crash reports")
{
	TEST_CASE("the exception, the calls and the system")
	{
		const Folder folder(L"jpog_crash_\u00E4");
		const Report report = RunAndCrash(folder.path, L"write");
		INFO(report.text);
		CHECK(report.exitCode == EXCEPTION_ACCESS_VIOLATION);
		CHECK(report.dumpSize > 10'000);
		CHECK(report.count == 1);
		CHECK(Contains(report.text, "(access violation) at crash_tests.exe+0x"));
		CHECK(Contains(report.text, "writing address 0x0\r\n"));
		CHECK(Contains(report.text, "WriteToNull (tests\\game\\CrashTests.cpp:"));
		CHECK(Contains(report.text, "main (tests\\game\\CrashTests.cpp:"));
		CHECK(Contains(report.text, "\r\nVersion: "));
		CHECK(Contains(report.text, "\r\nWindows: "));
		CHECK(Contains(report.text, "crash_tests.exe            ours"));
	}

	TEST_CASE("a call through a null pointer, and no stack left")
	{
		const Folder folder(L"jpog_crash_kinds");
		const Report call = RunAndCrash(folder.path, L"call");
		INFO(call.text);
		CHECK(Contains(call.text, "executing address 0x0\r\n"));
		CHECK(Contains(call.text, " 0 crash_tests.exe+0x"));
		CHECK(Contains(call.text, "CallNull (tests\\game\\CrashTests.cpp:"));

		const Folder other(L"jpog_crash_stack");
		const Report stack = RunAndCrash(other.path, L"stack");
		INFO(stack.text);
		CHECK(stack.exitCode == EXCEPTION_STACK_OVERFLOW);
		CHECK(Contains(stack.text, "(stack overflow)"));
		CHECK(Contains(stack.text, "UseAllStack (tests\\game\\CrashTests.cpp:"));
	}

	TEST_CASE("keeps the ten newest, and other files")
	{
		const Folder folder(L"jpog_crash_old");
		const fs::path crashes = folder.path / "crashes";
		fs::create_directories(crashes);
		const auto write = [&crashes](const std::string& name) { std::ofstream(crashes / name) << name; };
		for (int day = 10; day < 22; ++day)
			for (const char* extension : {".log", ".dmp"})
				write("2026-01-" + std::to_string(day) + "_12-00-00" + extension);
		write("notes.txt");
		const Report report = RunAndCrash(folder.path, L"write");
		CHECK(report.count == 10);
		CHECK_FALSE(fs::exists(crashes / "2026-01-12_12-00-00.log"));
		CHECK_FALSE(fs::exists(crashes / "2026-01-12_12-00-00.dmp"));
		CHECK(fs::exists(crashes / "2026-01-13_12-00-00.log"));
		CHECK(fs::exists(crashes / "2026-01-13_12-00-00.dmp"));
		CHECK(fs::exists(crashes / "notes.txt"));
	}
}

int main(int argc, char** argv)
{
	if (const auto report = jpog::GetCrashToReport())
	{
		std::ofstream(MESSAGE_FILE) << report->filename().string();
		return 0;
	}
	if (argc == 3 && std::string(argv[1]) == "--crash")
	{
		jpog::InstallCrashHandler();
		Crash(argv[2]);
		return 0;
	}
	doctest::Context context(argc, argv);
	return context.run();
}
