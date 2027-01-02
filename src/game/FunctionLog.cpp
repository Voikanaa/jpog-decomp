// Remembers which functions of the program ran (CMake option JPOG_LOG_FUNCTIONS, preset x86-functions), for
// tools/play_game.py --functions. The compiler option /Gh calls _penter at the start of every function.
#include <windows.h>
#include <cstddef>
#include <intrin.h>

namespace
{

// One bit for each byte of the program. A file in memory also keeps what ran before a crash.
constexpr std::size_t LOG_SIZE = 8 * 1024 * 1024;

// Zero until the first function runs, which is before any constructor.
volatile long* g_pBits = nullptr;
bool g_bIsOpen = false;

void Open()
{
	g_bIsOpen = true;
	char path[MAX_PATH];
	if (GetEnvironmentVariableA("JPOG_FUNCTION_LOG", path, sizeof(path)) == 0)
		return;
	const HANDLE file =
	    CreateFileA(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return;
	const HANDLE mapping = CreateFileMappingA(file, nullptr, PAGE_READWRITE, 0, LOG_SIZE, nullptr);
	if (mapping != nullptr)
		g_pBits = static_cast<volatile long*>(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, LOG_SIZE));
}

} // namespace

extern "C" IMAGE_DOS_HEADER __ImageBase;

extern "C" void __cdecl LogFunction(std::size_t address)
{
	if (!g_bIsOpen)
		Open();
	constexpr std::size_t CALL_SIZE = 5; // of the call to _penter
	constexpr std::size_t BITS = 32;
	const std::size_t offset = address - CALL_SIZE - reinterpret_cast<std::size_t>(&__ImageBase);
	if (g_pBits == nullptr || offset >= LOG_SIZE * 8)
		return;
	const long bit = 1L << (offset % BITS);
	if ((g_pBits[offset / BITS] & bit) == 0)
		_InterlockedOr(&g_pBits[offset / BITS], bit);
}

// It must not change any register: the function hasn't read its arguments yet.
extern "C" __declspec(naked) void __cdecl _penter()
{
	__asm {
		pushfd
		pushad
		mov eax, [esp + 36]
		push eax
		call LogFunction
		add esp, 4
		popad
		popfd
		ret
	}
}
