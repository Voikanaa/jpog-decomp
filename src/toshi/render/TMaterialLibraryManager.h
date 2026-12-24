#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/render/TMaterialLibrary.h"

namespace Toshi
{

class TMaterial;
class TShader;

// The renderer's material libraries (TRenderInterface.dll), a member of TRenderInterface (+0x128).
class TMaterialLibraryManager
{
	friend class TMaterialLibrary;

public:
	TMaterialLibraryManager();
	~TMaterialLibraryManager();

	// Makes the invalid material, with the skin shader.
	void Create();
	void Destroy();
	// Loads a material library (`.tml`) and returns its handle, or 0xFFFFFFFF.
	unsigned int LoadMaterialLibrary(const char* name);
	void UnloadMaterialLibrary(unsigned int handle);
	// From the first library that has it, otherwise the invalid material.
	TMaterial* GetMaterial(const char* name);
	TMaterial* GetInvalidMaterial();
	// The shader that makes a kind of material; the GUI sets 4, its sprite shader.
	void SetShader(int index, TShader* shader);

protected:
	TShader* GetShader(int index);

private:
	enum : int // our names
	{
		SHADER_SKIN,
		SHADER_TERRAIN,
		SHADER_TERRAIN_DECAL,
		SHADER_SYSTEM,
		SHADER_SPRITE,
		NUM_SHADERS,
	};

	TNodeList<TMaterialLibrary> m_oLibraries;
	TMaterial* m_pInvalidMaterial;
	TShader* m_apShaders[NUM_SHADERS];
};

JPOG_ASSERT_SIZE(TMaterialLibraryManager, 0x28);

} // namespace Toshi
