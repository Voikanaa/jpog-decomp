#include "game/CrashHandler.h"

#include "BuildVersion.h"

#include <windows.h>
#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dbghelp.h>
#include <shellapi.h>
#include <string>
#include <string_view>
#include <system_error>
#include <tlhelp32.h>
#include <vector>

// The report is written by a thread of its own, as the one that crashed may have no stack left. It doesn't use the
// C++ heap, which may be damaged.

namespace
{

constexpr int MAX_REPORTS = 10;
constexpr int MAX_CALLS = 64;
constexpr DWORD REPORT_TIMEOUT = 30'000; // milliseconds
constexpr DWORD EXIT_TIMEOUT = 10'000;
constexpr ULONG STACK_FOR_HANDLER = 0x8000;
constexpr const wchar_t* MESSAGE_ARGUMENT = L"--crash-report";

std::array<wchar_t, MAX_PATH> g_aFolder{}; // of the reports; empty if the path is too long

struct Crash
{
	EXCEPTION_POINTERS* info;
	DWORD threadId;
};

class ReportFile
{
public:
	explicit ReportFile(const wchar_t* path)
	    : m_hFile(
	          CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr))
	{
	}
	ReportFile(const ReportFile&) = delete;
	ReportFile& operator=(const ReportFile&) = delete;
	~ReportFile()
	{
		if (IsOpen())
			CloseHandle(m_hFile);
	}

	bool IsOpen() const { return m_hFile != INVALID_HANDLE_VALUE; }
	HANDLE Get() const { return m_hFile; }
	void Print(const char* format, ...)
	{
		std::array<char, 2048> text{};
		va_list arguments;
		va_start(arguments, format);
		const int length = std::vsnprintf(text.data(), text.size(), format, arguments);
		va_end(arguments);
		if (length <= 0)
			return;
		DWORD written = 0;
		WriteFile(m_hFile, text.data(), static_cast<DWORD>(std::min<std::size_t>(length, text.size() - 1)), &written,
		          nullptr);
	}

private:
	HANDLE m_hFile;
};

const char* GetExceptionName(DWORD code)
{
	constexpr DWORD CPP_EXCEPTION = 0xE06D7363;
	switch (code)
	{
	case EXCEPTION_ACCESS_VIOLATION:
		return "access violation";
	case EXCEPTION_STACK_OVERFLOW:
		return "stack overflow";
	case EXCEPTION_INT_DIVIDE_BY_ZERO:
		return "division by zero";
	case EXCEPTION_ILLEGAL_INSTRUCTION:
		return "illegal instruction";
	case EXCEPTION_BREAKPOINT:
		return "breakpoint";
	case CPP_EXCEPTION:
		return "C++ exception";
	default:
		return "other";
	}
}

const char* GetFileName(const char* path)
{
	const char* name = std::strrchr(path, '\\');
	return name ? name + 1 : path;
}

// Without the folders of whoever built it: relative to the project, or only the name.
const char* GetSourceName(const char* path)
{
	constexpr std::string_view ROOT = JPOG_SOURCE_DIR "/";
	const bool isOurs = std::strlen(path) > ROOT.size() && std::equal(ROOT.begin(), ROOT.end(), path, [](char a, char b)
	                                                                  { return a == b || (a == '/' && b == '\\'); });
	return isOurs ? path + ROOT.size() : GetFileName(path);
}

HMODULE FindModule(DWORD64 address)
{
	HMODULE module = nullptr;
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
	                   reinterpret_cast<LPCSTR>(static_cast<std::uintptr_t>(address)), &module);
	return module;
}

// "TKernelInterface.dll+0x1234 Toshi::TGenericPriList::Insert (src\...\TGenericPriList.cpp:111)"; the name and the line
// only with the debug files of the build. A return address belongs to the instruction before it.
void PrintAddress(ReportFile& file, DWORD64 address, bool isReturnAddress)
{
	std::array<char, MAX_PATH> path{};
	const HMODULE module = FindModule(address);
	if (module == nullptr || GetModuleFileNameA(module, path.data(), static_cast<DWORD>(path.size())) == 0)
	{
		file.Print("0x%llx\r\n", address);
		return;
	}
	file.Print("%s+0x%llx", GetFileName(path.data()), address - reinterpret_cast<std::uintptr_t>(module));

	const HANDLE process = GetCurrentProcess();
	const DWORD64 instruction = isReturnAddress ? address - 1 : address;
	constexpr ULONG MAX_NAME = 512;
	alignas(SYMBOL_INFO) std::array<std::byte, sizeof(SYMBOL_INFO) + MAX_NAME> memory{};
	auto* symbol = reinterpret_cast<SYMBOL_INFO*>(memory.data());
	symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
	symbol->MaxNameLen = MAX_NAME;
	DWORD64 offset = 0;
	if (SymFromAddr(process, instruction, &offset, symbol))
	{
		// Without debug files only the exported functions have names, so it may be another one after that.
		const bool isExport = (symbol->Flags & SYMFLAG_EXPORT) != 0;
		file.Print(isExport ? " after %s" : " %s", symbol->Name);
	}
	IMAGEHLP_LINE64 line{};
	line.SizeOfStruct = sizeof(line);
	DWORD column = 0;
	if (SymGetLineFromAddr64(process, instruction, &column, &line))
		file.Print(" (%s:%lu)", GetSourceName(line.FileName), line.LineNumber);
	file.Print("\r\n");
}

void PrintSystem(ReportFile& file)
{
	file.Print("Version: %s, built for %s\r\n", JPOG_BUILD_COMMIT, sizeof(void*) == 4 ? "x86" : "x64");

	using GetVersionFunction = LONG(WINAPI*)(OSVERSIONINFOW*); // GetVersionEx tells programs an old version
	const auto getVersion = reinterpret_cast<GetVersionFunction>(
	    reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")));
	OSVERSIONINFOW version{};
	version.dwOSVersionInfoSize = sizeof(version);
	if (getVersion && getVersion(&version) == 0)
		file.Print("Windows: %lu.%lu.%lu\r\n", version.dwMajorVersion, version.dwMinorVersion, version.dwBuildNumber);

	DISPLAY_DEVICEA device{};
	device.cb = sizeof(device);
	for (DWORD i = 0; EnumDisplayDevicesA(nullptr, i, &device, 0); ++i)
		if (device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE)
			file.Print("Graphics: %s\r\n", device.DeviceString);
}

void PrintException(ReportFile& file, const EXCEPTION_RECORD& record)
{
	file.Print("\r\nException 0x%08lx (%s) at ", record.ExceptionCode, GetExceptionName(record.ExceptionCode));
	PrintAddress(file, reinterpret_cast<std::uintptr_t>(record.ExceptionAddress), false);
	if (record.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record.NumberParameters >= 2)
	{
		const ULONG_PTR access = record.ExceptionInformation[0];
		file.Print("  %s address 0x%llx\r\n",
		           access == 0   ? "reading"
		           : access == 1 ? "writing"
		                         : "executing",
		           static_cast<unsigned long long>(record.ExceptionInformation[1]));
	}
}

void PrintCalls(ReportFile& file, const Crash& crash)
{
	CONTEXT context = *crash.info->ContextRecord;
	bool isReturnAddress = false;
	STACKFRAME64 frame{};
	frame.AddrPC.Mode = frame.AddrFrame.Mode = frame.AddrStack.Mode = AddrModeFlat;
#if defined(_M_IX86)
	constexpr DWORD MACHINE = IMAGE_FILE_MACHINE_I386;
	DWORD& instruction = context.Eip;
	DWORD& stack = context.Esp;
	const DWORD base = context.Ebp;
#else
	constexpr DWORD MACHINE = IMAGE_FILE_MACHINE_AMD64;
	DWORD64& instruction = context.Rip;
	DWORD64& stack = context.Rsp;
	const DWORD64 base = context.Rbp;
#endif
	// A call through a null or wrong function pointer: the return address on top of the stack shows the caller.
	std::uintptr_t returnAddress = 0;
	SIZE_T size = 0;
	if (FindModule(instruction) == nullptr &&
	    ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(stack), &returnAddress,
	                      sizeof(returnAddress), &size))
	{
		instruction = returnAddress;
		stack += sizeof(returnAddress);
		isReturnAddress = true;
	}
	frame.AddrPC.Offset = instruction;
	frame.AddrFrame.Offset = base;
	frame.AddrStack.Offset = stack;

	file.Print("\r\nCalls, the last one first:\r\n");
	const HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, crash.threadId);
	for (int i = 0; i < MAX_CALLS; ++i)
	{
		if (!StackWalk64(MACHINE, GetCurrentProcess(), thread, &frame, &context, nullptr, SymFunctionTableAccess64,
		                 SymGetModuleBase64, nullptr) ||
		    frame.AddrPC.Offset == 0)
			break;
		file.Print("  %2d ", i);
		PrintAddress(file, frame.AddrPC.Offset, isReturnAddress || i > 0);
	}
	if (thread)
		CloseHandle(thread);
}

// The program and the DLLs in its folder. Those of the original are from 2003.
void PrintModules(ReportFile& file)
{
	std::array<char, MAX_PATH> folder{};
	GetModuleFileNameA(nullptr, folder.data(), static_cast<DWORD>(folder.size()));
	const auto folderLength = static_cast<std::size_t>(GetFileName(folder.data()) - folder.data());

	file.Print("\r\nFiles of the game:\r\n");
	const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
	if (snapshot == INVALID_HANDLE_VALUE)
		return;
	MODULEENTRY32 module{};
	module.dwSize = sizeof(module);
	for (BOOL isFound = Module32First(snapshot, &module); isFound; isFound = Module32Next(snapshot, &module))
	{
		if (_strnicmp(module.szExePath, folder.data(), folderLength) != 0)
			continue;
		const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module.modBaseAddr);
		const auto* headers = reinterpret_cast<const IMAGE_NT_HEADERS*>(module.modBaseAddr + dos->e_lfanew);
		const std::time_t built = headers->FileHeader.TimeDateStamp;
		std::tm date{};
		gmtime_s(&date, &built);
		constexpr int FIRST_YEAR = 2020; // of this project, and a little before
		const int year = date.tm_year + 1900;
		file.Print("  %-26s %-8s built %04d-%02d-%02d\r\n", module.szModule, year >= FIRST_YEAR ? "ours" : "original",
		           year, date.tm_mon + 1, date.tm_mday);
	}
	CloseHandle(snapshot);
}

void WriteText(const wchar_t* path, const Crash& crash, const SYSTEMTIME& time)
{
	ReportFile file(path);
	if (!file.IsOpen())
		return;
	file.Print("Crash of Jurassic Park: Operation Genesis (jpog-decomp), %04d-%02d-%02d %02d:%02d:%02d\r\n\r\n",
	           time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
	PrintSystem(file);

	// Only looks where the build put the debug files: no downloads from symbol servers.
	SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS);
	SymInitialize(GetCurrentProcess(), ".", TRUE);
	PrintException(file, *crash.info->ExceptionRecord);
	PrintCalls(file, crash);
	SymCleanup(GetCurrentProcess());

	PrintModules(file);
	file.Print(
	    "\r\nThe .dmp file with the same name is for a debugger. It has parts of the game's memory, which can\r\n"
	    "include personal details such as your user name: don't publish it.\r\n");
}

void WriteDump(const wchar_t* path, const Crash& crash)
{
	const ReportFile file(path);
	if (!file.IsOpen())
		return;
	MINIDUMP_EXCEPTION_INFORMATION exception{};
	exception.ThreadId = crash.threadId;
	exception.ExceptionPointers = crash.info;
	constexpr auto CONTENT = static_cast<MINIDUMP_TYPE>(MiniDumpWithDataSegs | MiniDumpWithThreadInfo |
	                                                    MiniDumpWithIndirectlyReferencedMemory);
	MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file.Get(), CONTENT, &exception, nullptr, nullptr);
}

void StartMessage(const wchar_t* report)
{
	std::array<wchar_t, MAX_PATH> program{};
	GetModuleFileNameW(nullptr, program.data(), static_cast<DWORD>(program.size()));
	std::array<wchar_t, 3 * MAX_PATH> command{};
	_snwprintf_s(command.data(), command.size(), _TRUNCATE, L"\"%s\" %s %lu \"%s\"", program.data(), MESSAGE_ARGUMENT,
	             GetCurrentProcessId(), report);
	STARTUPINFOW startup{};
	startup.cb = sizeof(startup);
	PROCESS_INFORMATION process{};
	if (!CreateProcessW(program.data(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup,
	                    &process))
		return;
	AllowSetForegroundWindow(process.dwProcessId);
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
}

DWORD WINAPI WriteReport(void* parameter)
{
	const Crash& crash = *static_cast<const Crash*>(parameter);
	SYSTEMTIME time{};
	GetLocalTime(&time);
	std::array<wchar_t, MAX_PATH> text{};
	std::array<wchar_t, MAX_PATH> dump{};
	const auto makePath = [&time](std::array<wchar_t, MAX_PATH>& path, const wchar_t* extension)
	{
		return _snwprintf_s(path.data(), path.size(), _TRUNCATE, L"%s\\%04d-%02d-%02d_%02d-%02d-%02d%s",
		                    g_aFolder.data(), time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute,
		                    time.wSecond, extension) > 0;
	};
	if (!makePath(text, L".log") || !makePath(dump, L".dmp"))
		return 0;
	CreateDirectoryW(g_aFolder.data(), nullptr);
	WriteText(text.data(), crash, time);
	WriteDump(dump.data(), crash);
	StartMessage(text.data());
	return 0;
}

LONG WINAPI HandleCrash(EXCEPTION_POINTERS* info)
{
	Crash crash{info, GetCurrentThreadId()};
	if (const HANDLE thread = CreateThread(nullptr, 0, WriteReport, &crash, 0, nullptr))
	{
		WaitForSingleObject(thread, REPORT_TIMEOUT);
		CloseHandle(thread);
	}
	// Ends the program here: nothing else may run, such as destructors that need what is broken.
	TerminateProcess(GetCurrentProcess(), info->ExceptionRecord->ExceptionCode);
	return EXCEPTION_EXECUTE_HANDLER;
}

bool IsReport(const std::filesystem::path& file)
{
	constexpr std::wstring_view PATTERN = L"0000-00-00_00-00-00.log";
	const std::wstring name = file.filename().wstring();
	return std::equal(name.begin(), name.end(), PATTERN.begin(), PATTERN.end(), [](wchar_t letter, wchar_t expected)
	                  { return expected == L'0' ? letter >= L'0' && letter <= L'9' : letter == expected; });
}

// Leaves room for one more. The names are in the order of time.
void DeleteOldReports(const std::filesystem::path& folder)
{
	std::error_code error;
	std::vector<std::filesystem::path> reports;
	for (std::filesystem::directory_iterator file(folder, error), end; !error && file != end; file.increment(error))
		if (IsReport(file->path()))
			reports.push_back(file->path());
	std::sort(reports.begin(), reports.end());
	const std::size_t count = reports.size() < MAX_REPORTS ? 0 : reports.size() - MAX_REPORTS + 1;
	for (std::size_t i = 0; i < count; ++i)
	{
		std::filesystem::remove(reports[i], error);
		std::filesystem::remove(reports[i].replace_extension(L".dmp"), error);
	}
}

} // namespace

void jpog::InstallCrashHandler()
{
	std::error_code error;
	const std::filesystem::path folder = std::filesystem::current_path(error) / L"crashes";
	const std::wstring& name = folder.native();
	if (error || name.size() >= g_aFolder.size())
		return;
	std::copy(name.begin(), name.end(), g_aFolder.begin());
	DeleteOldReports(folder);
	ULONG stackSize = STACK_FOR_HANDLER;
	SetThreadStackGuarantee(&stackSize);
	SetUnhandledExceptionFilter(HandleCrash);
}

std::optional<std::filesystem::path> jpog::GetCrashToReport()
{
	std::optional<std::filesystem::path> report;
	int count = 0;
	wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &count);
	if (arguments == nullptr)
		return report;
	if (count == 4 && std::wstring_view(arguments[1]) == MESSAGE_ARGUMENT)
	{
		const DWORD processId = std::wcstoul(arguments[2], nullptr, 10);
		if (const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, processId))
		{
			WaitForSingleObject(process, EXIT_TIMEOUT);
			CloseHandle(process);
		}
		report = arguments[3];
	}
	LocalFree(arguments);
	return report;
}

void jpog::ShowCrashMessage(const std::filesystem::path& report)
{
	const std::wstring text = L"The game has crashed. This report says what happened:\n\n" + report.wstring() +
	                          L"\n\nIt helps to fix the problem, together with what you were doing at the time.";
	MessageBoxW(nullptr, text.c_str(), L"Jurassic Park: Operation Genesis", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
}
