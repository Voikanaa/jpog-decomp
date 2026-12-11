#pragma once

// Our own private static data and private member functions, reached by their mangled names, so
// differential tests can compare them with the original's exports without widening the access
// of our classes. x86 MSVC only: the linker resolves the alias to the symbol (/alternatename).
//
//   JPOG_OUR_SYMBOL(ourBuffer, "?s_avGeomBuffer@TTerrainDecalSection@Toshi@@0PAVTVector2@2@A")
//   ... OurSymbol<TVector2>(ourBuffer) ...
//
// The object file that defines the symbol must be linked in for another reason (any use of the
// class does that).

#if defined(_M_IX86) && defined(_MSC_VER)

#define JPOG_OUR_SYMBOL(alias, mangledName) \
	extern "C" char alias; \
	__pragma(comment(linker, "/alternatename:_" #alias "=" mangledName))

namespace jpog::test
{

template <typename T> T* OurSymbol(char& alias)
{
	return reinterpret_cast<T*>(&alias);
}

} // namespace jpog::test

#endif
