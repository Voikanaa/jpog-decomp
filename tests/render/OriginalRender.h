#pragma once

// Access to the original TRenderInterface.dll for the differential tests.

#include "support/Differential.h"
#include "support/OriginalModule.h"

#if JPOG_HAS_ORIGINAL_MODULES

namespace jpog::test
{

inline bool RenderInterfaceMissing()
{
	return !OriginalModule::TRenderInterface().IsLoaded();
}

template <typename Fn> Fn OriginalRender(const char* mangledName)
{
	const Fn fn = OriginalModule::TRenderInterface().Get<Fn>(mangledName);
	REQUIRE_MESSAGE(fn != nullptr, "export not found: " << doctest::String(mangledName));
	return fn;
}

} // namespace jpog::test

#endif
