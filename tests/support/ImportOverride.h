#pragma once

#include <windows.h>
#include <cstring>
#include <doctest/doctest.h>

namespace jpog::test
{

// Makes a loaded module call `replacement` instead of a function it imports, until the end of the scope. For what
// changes between runs, like the time.
class ImportOverride
{
public:
	ImportOverride(HMODULE module, const char* name, void* replacement) : m_pEntry(Find(module, name))
	{
		REQUIRE_MESSAGE(m_pEntry != nullptr, "not imported: " << doctest::String(name));
		m_pOriginal = Set(replacement);
	}
	~ImportOverride() { Set(m_pOriginal); }
	ImportOverride(const ImportOverride&) = delete;
	ImportOverride& operator=(const ImportOverride&) = delete;

private:
	static void** Find(HMODULE module, const char* name)
	{
		auto* base = reinterpret_cast<char*>(module);
		const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
		const auto* headers = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
		const DWORD imports = headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
		const auto* descriptor = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + imports);
		for (; descriptor->Name != 0; ++descriptor)
		{
			if (descriptor->OriginalFirstThunk == 0)
				continue;
			const auto* names = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + descriptor->OriginalFirstThunk);
			auto* entries = reinterpret_cast<void**>(base + descriptor->FirstThunk);
			for (; names->u1.AddressOfData != 0; ++names, ++entries)
			{
				if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
					continue;
				const auto* entry = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
				if (std::strcmp(reinterpret_cast<const char*>(entry->Name), name) == 0)
					return entries;
			}
		}
		return nullptr;
	}

	void* Set(void* function)
	{
		DWORD protection;
		VirtualProtect(m_pEntry, sizeof(void*), PAGE_READWRITE, &protection);
		void* old = *m_pEntry;
		*m_pEntry = function;
		VirtualProtect(m_pEntry, sizeof(void*), protection, &protection);
		return old;
	}

	void** m_pEntry;
	void* m_pOriginal;
};

} // namespace jpog::test
