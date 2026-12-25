#pragma once

// Calling conventions of the original 32-bit code. On x86 our replacements must use the same
// convention as the functions they replace so they can be hooked in directly; on x64 there is a
// single calling convention and the macros expand to nothing.
#if defined(_M_IX86)
#define TSTDCALL __stdcall
#else
#define TSTDCALL
#endif

// Some functions of the original return a "const" value. That means nothing, but it is part of their mangled names.
#if defined(_M_IX86)
#define JPOG_CONST_RESULT const
#else
#define JPOG_CONST_RESULT
#endif

// Pointers to member functions of a class that is only declared have the size that classes with several bases need.
#if defined(_MSC_VER)
#define JPOG_MULTIPLE_INHERITANCE __multiple_inheritance
#else
#define JPOG_MULTIPLE_INHERITANCE
#endif

// Data (not functions) that our x86 jpog.exe or PPropertyParser.dll imports from an engine DLL
// must be declared dllimport; functions go through import thunks. Only those modules define
// JPOG_IMPORT_ENGINE_DATA: in our own kernel the same declarations define the data.
#if defined(JPOG_IMPORT_ENGINE_DATA)
#define TIMPORT_DATA __declspec(dllimport)
#else
#define TIMPORT_DATA
#endif

// Likewise for data jpog.exe or another DLL imports from PPropertyParser.dll (JPOG_IMPORT_PPROPERTYPARSER_DATA);
// in the parser itself (library or DLL) the same declarations define the data.
#if defined(JPOG_IMPORT_PPROPERTYPARSER_DATA)
#define PIMPORT_DATA __declspec(dllimport)
#else
#define PIMPORT_DATA
#endif

// The same for the engine DLLs we have reimplemented besides the kernel: they import the kernel's
// data but define their own, so each one defines JPOG_BUILD_<MODULE> while it is built.
#if defined(JPOG_BUILD_TINPUTINTERFACE)
#define TINPUT_DATA
#else
#define TINPUT_DATA TIMPORT_DATA
#endif
#if defined(JPOG_BUILD_TRENDERINTERFACE)
#define TRENDER_DATA
#else
#define TRENDER_DATA TIMPORT_DATA
#endif
#if defined(JPOG_BUILD_TGUIINTERFACE)
#define TGUI_DATA
#else
#define TGUI_DATA TIMPORT_DATA
#endif
#if defined(JPOG_BUILD_PGUIRENDERER)
#define PGUIRENDERER_DATA
#else
#define PGUIRENDERER_DATA TIMPORT_DATA
#endif
#if defined(JPOG_BUILD_PGUICORE)
#define PGUICORE_DATA
#else
#define PGUICORE_DATA TIMPORT_DATA
#endif
#if defined(JPOG_BUILD_SIMJPTERRAIN)
#define SIMJPTERRAIN_DATA
#else
#define SIMJPTERRAIN_DATA TIMPORT_DATA
#endif
#if defined(JPOG_BUILD_TTERRAININTERFACE)
#define TTERRAIN_DATA
#else
#define TTERRAIN_DATA TIMPORT_DATA
#endif
#if defined(JPOG_BUILD_TRENDERD3DINTERFACE)
#define TRENDERD3D_DATA
#else
#define TRENDERD3D_DATA TIMPORT_DATA
#endif

// A static object that others still use while the program ends: nobody runs its destructor, or (GCC) it runs last.
// Visual C++ has "#pragma init_seg(lib)" instead, for a whole file.
#if defined(__clang__)
#define JPOG_DESTROYED_LAST [[clang::no_destroy]]
#elif defined(__GNUC__)
#define JPOG_DESTROYED_LAST __attribute__((init_priority(101)))
#else
#define JPOG_DESTROYED_LAST
#endif
