#pragma once

#include "common/abi.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/render/TTextureResource.h"

namespace Toshi
{

class TFile;
class TMaterial;
class TMaterialLibraryManager;

// The textures and materials of one `.tml` file (TRenderInterface.dll, docs/formats/README.md).
class TMaterialLibrary : public TNodeList<TMaterialLibrary>::TNode
{
	friend class TMaterialLibraryManager;
	friend class TNodeList<TMaterialLibrary>;

protected:
	struct TMLDISKMATERIALHEADER
	{
		unsigned int uiUnknown0;
		unsigned short uiFlags; // the highest four bits are the kind of material
		unsigned short uiNumTextures;
	};

	TMaterialLibrary(TMaterialLibraryManager* manager);
	~TMaterialLibrary(); // doesn't free anything, Destroy does

	bool Create(const char* path);
	void Destroy();
	// Null if there is none.
	TMaterial* GetMaterial(const char* name);
	TTextureResource* GetTexture(int index);

	bool ReadHeader(TFile* file);
	bool LoadTextures(TFile* file);
	bool LoadTexture(int, TFile* file);
	bool LoadMaterials(TFile* file);
	bool LoadMaterial(int index, TFile* file);
	bool LoadSkinMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header);
	bool LoadTerrainMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header);
	bool LoadTerrainDecalMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header);
	bool LoadSystemMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header);
	bool LoadSpriteMaterial(int index, TFile* file, TMLDISKMATERIALHEADER& header);
	// Binary search in sorted names, ignoring case; -1 if there is none.
	int GetIndexForName(const char* name, char** names, int count);

private:
	// By the file's format code; 0 is not supported.
	TRENDER_DATA static const TTEXTURERESOURCEFORMAT gs_aRemapFormat[11];

	TMaterialLibraryManager* m_pManager;
	unsigned int m_uiNumTextures;
	TTextureResource** m_ppTextures;
	unsigned int m_uiNumMaterials;
	char** m_ppMaterialNames; // into m_pNameData
	TMaterial** m_ppMaterials;
	char* m_pNameData;
	unsigned int m_uiHandle; // ours: the original uses the library's address as its handle
};

} // namespace Toshi
