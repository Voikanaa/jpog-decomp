#pragma once

// Helpers shared by the differential tests against the original TKernelInterface.dll.

#include "support/OriginalModule.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <doctest/doctest.h>

namespace jpog::test
{

// Bitwise equality (also distinguishes +0/-0); any two NaNs compare equal.
inline bool Same(float a, float b)
{
	return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b) || (std::isnan(a) && std::isnan(b));
}

#if JPOG_HAS_ORIGINAL_MODULES

// Used as `doctest::skip(KernelMissing())` on differential suites.
inline bool KernelMissing()
{
	return !OriginalModule::Kernel().IsLoaded();
}

// Looks up an export of the original kernel; fails the test when it is missing.
template <typename Fn> Fn Original(const char* mangledName)
{
	const Fn fn = OriginalModule::Kernel().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

// An object built by an original constructor (and on the original's heap), whose virtual calls go to
// `Fake`, a class derived from our version that overrides what the test wants to see.
template <class Fake> class OriginalObject
{
public:
	OriginalObject(const OriginalModule& module, const char* constructor, const char* destructor)
	    : m_fnDestructor(module.Get<Method<void>>(destructor))
	{
		const auto construct = module.Get<Method<void*>>(constructor);
		REQUIRE(construct != nullptr);
		REQUIRE(m_fnDestructor != nullptr);
		construct(m_aMemory);
		std::memcpy(&m_pVTable, m_aMemory, sizeof(m_pVTable));
		const Fake fake;
		std::memcpy(m_aMemory, static_cast<const void*>(&fake), sizeof(m_pVTable));
	}
	~OriginalObject()
	{
		std::memcpy(m_aMemory, &m_pVTable, sizeof(m_pVTable));
		m_fnDestructor(m_aMemory);
	}

	OriginalObject(const OriginalObject&) = delete;
	OriginalObject& operator=(const OriginalObject&) = delete;

	void* Get() { return m_aMemory; }
	Fake* AsFake() { return reinterpret_cast<Fake*>(m_aMemory); }

private:
	Method<void> m_fnDestructor;
	void* m_pVTable;
	alignas(Fake) unsigned char m_aMemory[sizeof(Fake)] = {};
};

// The same for PPropertyParser.dll.
inline bool PPropertyParserMissing()
{
	return !OriginalModule::PPropertyParser().IsLoaded();
}

template <typename Fn> Fn OriginalPP(const char* mangledName)
{
	const Fn fn = OriginalModule::PPropertyParser().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

// The same for TTerrainInterface.dll.
inline bool TerrainInterfaceMissing()
{
	return !OriginalModule::TTerrainInterface().IsLoaded();
}

template <typename Fn> Fn OriginalTerrain(const char* mangledName)
{
	const Fn fn = OriginalModule::TTerrainInterface().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

#endif // JPOG_HAS_ORIGINAL_MODULES

} // namespace jpog::test
