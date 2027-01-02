// Logs undefined behaviour for tools/play_game.py --ubsan (CMake option JPOG_LOG_UNDEFINED, preset x86-ubsan).
// UBSan's own library doesn't exist for 32-bit Windows, so these are the functions that Clang's
// -fsanitize-minimal-runtime calls. Each program and DLL has its own copy. The program goes on, so one run finds
// everything.
#include <windows.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <intrin.h>

namespace
{

constexpr int MAX_PLACES = 4096;
std::array<std::atomic<void*>, MAX_PLACES> g_aPlaces; // zero before any constructor runs

bool IsNewPlace(void* address)
{
	for (std::atomic<void*>& place : g_aPlaces)
	{
		void* known = nullptr;
		if (place.compare_exchange_strong(known, address))
			return true;
		if (known == address)
			return false;
	}
	return false;
}

// One line for each place: "add_overflow TKernelInterface.dll+0x1234 jpog.exe+0x...", it and its callers.
void Report(const char* kind, void* address)
{
	char path[MAX_PATH];
	if (!IsNewPlace(address) || GetEnvironmentVariableA("JPOG_UNDEFINED_LOG", path, sizeof(path)) == 0)
		return;
	constexpr int MAX_CALLS = 12;
	constexpr int OWN_CALLS = 2; // this function and the handler
	std::array<void*, MAX_CALLS> calls{};
	const int count = CaptureStackBackTrace(OWN_CALLS, MAX_CALLS, calls.data(), nullptr);
	std::array<char, 4096> text{};
	int length = std::snprintf(text.data(), text.size(), "%s", kind);
	for (int i = -1; i < count; ++i)
	{
		void* call = i < 0 ? address : calls[static_cast<std::size_t>(i)];
		if (i == 0 && call == address)
			continue;
		HMODULE module = nullptr;
		char name[MAX_PATH] = "?";
		GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		                   static_cast<LPCSTR>(call), &module);
		GetModuleFileNameA(module, name, sizeof(name));
		const char* file = std::strrchr(name, '\\');
		const auto offset = static_cast<unsigned int>(static_cast<char*>(call) - reinterpret_cast<char*>(module));
		length += std::snprintf(text.data() + length, text.size() - static_cast<std::size_t>(length), " %s+0x%x",
		                        file ? file + 1 : name, offset);
		if (length >= static_cast<int>(text.size()) - MAX_PATH)
			break;
	}
	text[static_cast<std::size_t>(length++)] = '\n';
	const HANDLE log =
	    CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
	if (log == INVALID_HANDLE_VALUE)
		return;
	DWORD written = 0;
	WriteFile(log, text.data(), static_cast<DWORD>(length), &written, nullptr);
	CloseHandle(log);
}

} // namespace

#define HANDLER(kind) \
	extern "C" __declspec(noinline) void __cdecl __ubsan_handle_##kind##_minimal() \
	{ \
		Report(#kind, _ReturnAddress()); \
	}

HANDLER(type_mismatch)
HANDLER(alignment_assumption)
HANDLER(add_overflow)
HANDLER(sub_overflow)
HANDLER(mul_overflow)
HANDLER(negate_overflow)
HANDLER(divrem_overflow)
HANDLER(shift_out_of_bounds)
HANDLER(out_of_bounds)
HANDLER(local_out_of_bounds)
HANDLER(builtin_unreachable)
HANDLER(missing_return)
HANDLER(vla_bound_not_positive)
HANDLER(float_cast_overflow)
HANDLER(load_invalid_value)
HANDLER(invalid_builtin)
HANDLER(nonnull_arg)
HANDLER(nonnull_return)
HANDLER(nullability_arg)
HANDLER(nullability_return)
HANDLER(pointer_overflow)
