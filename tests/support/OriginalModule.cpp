#include "support/OriginalModule.h"

#if JPOG_HAS_ORIGINAL_MODULES

#include <windows.h>
#include <filesystem>

namespace jpog::test
{

std::filesystem::path OriginalModuleDirectory()
{
	return JPOG_ORIGINAL_DIR;
}

OriginalModule::OriginalModule(const char* fileName)
{
	const std::filesystem::path path = OriginalModuleDirectory() / fileName;
	if (!std::filesystem::exists(path))
		return;

	// Resolve the module's own dependencies (e.g. libmmd.dll) from the game directory.
	m_handle = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
}

OriginalModule::~OriginalModule()
{
	if (m_handle)
		FreeLibrary(static_cast<HMODULE>(m_handle));
}

void* OriginalModule::Find(const char* mangledName) const
{
	if (!m_handle)
		return nullptr;
	return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(m_handle), mangledName));
}

OriginalModule& OriginalModule::Kernel()
{
	static OriginalModule s_module("TKernelInterface.dll");
	return s_module;
}

OriginalModule& OriginalModule::PPropertyParser()
{
	Kernel(); // its dependency, loaded from the same directory first
	static OriginalModule s_module("PPropertyParser.dll");
	return s_module;
}

OriginalModule& OriginalModule::TApplication()
{
	Kernel(); // its dependency, loaded from the same directory first
	static OriginalModule s_module("TApplication.dll");
	return s_module;
}

OriginalModule& OriginalModule::PGUIRenderer()
{
	TRenderInterface(); // its dependencies, loaded from the same directory first
	TGuiInterface();
	static OriginalModule s_module("PGUIRenderer.dll");
	return s_module;
}

OriginalModule& OriginalModule::TGuiInterface()
{
	PPropertyParser(); // its dependencies, loaded from the same directory first
	TInputInterface();
	static OriginalModule s_module("TGuiInterface.dll");
	return s_module;
}

OriginalModule& OriginalModule::TInputDXInterface()
{
	TInputInterface(); // its dependency, loaded from the same directory first
	static OriginalModule s_module("TInputDXInterface.dll");
	return s_module;
}

OriginalModule& OriginalModule::TInputInterface()
{
	Kernel(); // its dependency, loaded from the same directory first
	static OriginalModule s_module("TInputInterface.dll");
	return s_module;
}

OriginalModule& OriginalModule::TRenderInterface()
{
	Kernel(); // its dependency, loaded from the same directory first
	static OriginalModule s_module("TRenderInterface.dll");
	return s_module;
}

OriginalModule& OriginalModule::TLineShaderD3D()
{
	TRenderInterface(); // its dependency, which is in another directory
	static OriginalModule s_module("Shaders/D3D/TLineShaderD3D.dll");
	return s_module;
}

OriginalModule& OriginalModule::TSysShaderD3D()
{
	TRenderD3DInterface(); // its dependency, which is in another directory
	static OriginalModule s_module("Shaders/D3D/TSysShaderD3D.dll");
	return s_module;
}

OriginalModule& OriginalModule::TSkinShaderD3D()
{
	TRenderD3DInterface(); // its dependency, which is in another directory
	// It makes a TSun when it is loaded, for which the renderer works out an angle that it keeps.
	const GamePrecisionScope precision;
	static OriginalModule s_module("Shaders/D3D/TSkinShaderD3D.dll");
	return s_module;
}

OriginalModule& OriginalModule::TSpriteShaderD3D()
{
	TRenderD3DInterface(); // its dependency, which is in another directory
	static OriginalModule s_module("Shaders/D3D/TSpriteShaderD3D.dll");
	return s_module;
}

OriginalModule& OriginalModule::TTerrainInterface()
{
	TRenderInterface(); // its dependency, loaded from the same directory first
	static OriginalModule s_module("TTerrainInterface.dll");
	return s_module;
}

OriginalModule& OriginalModule::TTerrainShaderD3D()
{
	TRenderD3DInterface(); // its dependencies, which are in another directory
	TTerrainInterface();
	const GamePrecisionScope precision; // like the skin shader's
	static OriginalModule s_module("Shaders/D3D/TTerrainShaderD3D.dll");
	return s_module;
}

OriginalModule& OriginalModule::TRenderD3DInterface()
{
	TRenderInterface(); // its dependencies, loaded from the same directory first
	TInputDXInterface();
	static OriginalModule s_module("TRenderD3DInterface.dll");
	return s_module;
}

} // namespace jpog::test

#endif
