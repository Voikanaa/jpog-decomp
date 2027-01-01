// Uses everything in SimJPTerrain.dll, and TTerrainInterface.dll to draw terrains, and logs what happens.
// TerrainComparison.cmake runs it with the original DLLs and with ours: the logs must be the same.
//
//   terrain_comparison <game folder> <name of the log file in the current folder> [line whose numbers are logged as
//   well]

#define DOCTEST_CONFIG_DISABLE
#include "support/ImportOverride.h"
#include "terrain/DrawingScenarios.h"
#include "terrain/IslandScenarios.h"
#include "terrain/TerrainLog.h"
#include "terrain/TerrainScenarios.h"
#include "toshi/kernel/TKernelInterface.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <float.h>
#include <fstream>
#include <iterator>
#include <string>

using namespace Toshi;

namespace jpog::test
{

namespace
{

std::FILE* g_pLog = nullptr;
int g_iLine = 0;
int g_iDumpLine = -1;

std::uint32_t GetHash(const char* data, std::size_t size)
{
	std::uint32_t hash = 2166136261u;
	for (std::size_t i = 0; i < size; ++i)
		hash = (hash ^ static_cast<unsigned char>(data[i])) * 16777619u;
	return hash;
}

} // namespace

void Log(const char* format, ...)
{
	++g_iLine;
	std::va_list arguments;
	va_start(arguments, format);
	std::vfprintf(g_pLog, format, arguments);
	va_end(arguments);
	std::fflush(g_pLog);
}

void LogValue(const char* name, float value)
{
	Log("%d %s: %a\n", g_iLine, name, static_cast<double>(value));
}

void LogValues(const char* name, const std::vector<float>& values)
{
	const int line = g_iLine;
	Log("%d %s: %u values, %08x\n", line, name, static_cast<unsigned int>(values.size()),
	    GetHash(reinterpret_cast<const char*>(values.data()), values.size() * sizeof(float)));
	if (line != g_iDumpLine)
		return;
	for (std::size_t i = 0; i < values.size(); ++i)
		std::fprintf(g_pLog, " %u %.9g\n", static_cast<unsigned int>(i), static_cast<double>(values[i]));
}

void LogBytes(const char* name, const void* data, std::size_t size)
{
	Log("%d %s: %u bytes, %08x\n", g_iLine, name, static_cast<unsigned int>(size),
	    GetHash(static_cast<const char*>(data), size));
}

void LogFile(const char* name, const std::string& path, std::size_t undefinedAt)
{
	std::ifstream file(path, std::ios::binary);
	std::string data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	if (undefinedAt < data.size())
		data.replace(undefinedAt, 4, 4, '\0');
	LogBytes(name, data.data(), data.size());
}

} // namespace jpog::test

namespace
{

// Random seeds come from the time, so that stands still.
BOOL __stdcall GetConstantTime(LARGE_INTEGER* counter)
{
	counter->QuadPart = 1000;
	return TRUE;
}

// Without a report to Windows, which would keep the program open.
long __stdcall OnCrash(_EXCEPTION_POINTERS* info)
{
	HMODULE module = nullptr;
	char name[MAX_PATH] = {};
	auto* address = static_cast<char*>(info->ExceptionRecord->ExceptionAddress);
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, address, &module);
	GetModuleFileNameA(module, name, MAX_PATH);
	jpog::test::Log("crash at %x in %s\n", static_cast<unsigned int>(address - reinterpret_cast<char*>(module)), name);
	TerminateProcess(GetCurrentProcess(), 3);
	return EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

int main(int argc, char** argv)
{
	if (argc < 3)
		return 1;
	if (argc > 3)
		jpog::test::g_iDumpLine = std::atoi(argv[3]);
	SetUnhandledExceptionFilter(OnCrash);
	// The precision the game calculates with.
	unsigned int control = 0;
	_controlfp_s(&control, _PC_24, _MCW_PC);

	char folder[MAX_PATH] = {};
	GetCurrentDirectoryA(MAX_PATH, folder);
	const std::string files = std::string(folder) + "/" + argv[2] + ".files";
	CreateDirectoryA(files.c_str(), nullptr);
	CreateDirectoryA((files + "/Data").c_str(), nullptr);
	CreateDirectoryA((files + "/Data/Terrain").c_str(), nullptr);
	if (fopen_s(&jpog::test::g_pLog, argv[2], "wb") != 0)
		return 2;
	SetCurrentDirectoryA(files.c_str());
	const jpog::test::ImportOverride counter(GetModuleHandleA("TKernelInterface.dll"), "QueryPerformanceCounter",
	                                         reinterpret_cast<void*>(GetConstantTime));
	TKernelInterface kernel(argc, argv, false);
	jpog::test::LogIslandGeneration(files);
	jpog::test::LogTerrain(kernel, files);
	jpog::test::LogDrawing();
	std::fclose(jpog::test::g_pLog);
	return 0;
}
