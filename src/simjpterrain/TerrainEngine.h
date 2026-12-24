#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TQList.h"

// Declarations of the terrain engine's classes that the game's terrain builds on. They are defined in the original
// TTerrainInterface.dll, so only the 32-bit build uses them. src/toshi/terrain/ gets the real ones when the engine is
// reimplemented.
namespace Toshi
{

class TFile;
class TPlane;
class TRenderInterface;
class TTerrainInterface;
class TTerrainMesh;
class TTerrainSection;
class TTerrainSectionSetElem;
class TTerrainShader;
class TVector2;
class TVector3;

inline constexpr unsigned int TERRAIN_SECTION_SIZE = 16; // heights along each side
// With the first ones of the next section.
inline constexpr unsigned int TERRAIN_SECTION_VERTICES = TERRAIN_SECTION_SIZE + 1;

// The heights of a section while they are changed.
class THeightFieldBuffer
{
public:
	float& GetHeight(unsigned int x, unsigned int z) { return m_afHeights[z * TERRAIN_SECTION_SIZE + x]; }

private:
	std::byte m_aUnused[0x14]; // not known here
	float m_afHeights[TERRAIN_SECTION_SIZE * TERRAIN_SECTION_SIZE];
};

JPOG_ASSERT_SIZE(THeightFieldBuffer, 0x414);

// Which ground a section has: one value for each vertex, row by row.
class TStrataFieldBuffer
{
public:
	unsigned char* GetTypes() { return m_aucTypes; }

private:
	std::byte m_aUnused[0x10]; // not known here
	unsigned char m_aucTypes[TERRAIN_SECTION_VERTICES * TERRAIN_SECTION_VERTICES];
};

// How the light falls on a section.
class TShadowFieldBuffer
{
public:
	unsigned char* GetSunlight() { return m_aucSunlight; }
	// How strong the detail texture is, less on slopes.
	unsigned char* GetStrengths() { return m_aucStrengths; }

private:
	std::byte m_aUnused[0x10]; // not known here
	unsigned char m_aucSunlight[TERRAIN_SECTION_VERTICES * TERRAIN_SECTION_VERTICES];
	unsigned char m_aucStrengths[TERRAIN_SECTION_VERTICES * TERRAIN_SECTION_VERTICES];
};

class THeightFieldSection
{
public:
	float m_fHeight; // the average
};

// Heights in steps of about 7 cm around the average height of their section.
class THeightField : public TObject
{
public:
	THeightField();
	~THeightField() override;

	TClass& GetClass() const override;

	bool Create(unsigned int sectionsX, unsigned int sectionsZ);
	bool Serialise(TFile* file) const;
	bool Deserialise(TFile* file);

	// The nearest height in the field.
	float GetHeight(unsigned int x, unsigned int z) const;
	float GetHeight(float x, float z) const;
	THeightFieldSection* GetSection(unsigned int x, unsigned int z) const;
	// 17 x 17 steps, and the average height of the section.
	void GetSectionDataRaw(unsigned int sectionX, unsigned int sectionZ, float& average, signed char* offsets) const;

	unsigned int GetFieldSectionsX() const;
	unsigned int GetFieldSectionsZ() const;
	unsigned int GetFieldSizeX() const;
	unsigned int GetFieldSizeZ() const;

	TIMPORT_DATA static TClass m_sClass;
	TIMPORT_DATA static const float s_fSectionHRangeOn128; // the height of a step

private:
	std::byte m_aUnused[0x3C]; // not known here
};

JPOG_ASSERT_SIZE(THeightField, 0x40);

class TTerrainMeshEx
{
public:
	std::byte m_aUnused[0x08]; // not known here
	TTerrainSection* m_pSection;
	TTerrainMesh* m_pMesh;
	TTerrainMeshEx* m_pNext;
};

JPOG_ASSERT_OFFSET(TTerrainMeshEx, m_pSection, 0x08);
JPOG_ASSERT_OFFSET(TTerrainMeshEx, m_pNext, 0x10);

class TTerrainSection
{
public:
	unsigned int GetFlags() const;
	void SetFlags(unsigned int flags);
	// The ground has changed, so what is made from it must be made again.
	void SetDirty(bool dirty);
	void SetGrass(bool grass);
	void InvalidateDecals();
	// The lowest and highest step in the section, -1 if they must be looked for again.
	void SetBounds(signed char lowest, signed char highest);
	TTerrainMeshEx* GetMeshList() const;
	void SetMeshList(TTerrainMeshEx* meshes);

	float GetHighestPoint() const { return m_fCenterY - m_fExtentY; } // up is negative

private:
	std::byte m_aUnused0[0x08]; // not known here
	float m_fCenterY;
	float m_fExtentY;
	std::byte m_aUnused1[0x40]; // not known here
};

JPOG_ASSERT_SIZE(TTerrainSection, 0x50);

class TTerrainInterface : public TObject
{
public:
	TTerrainInterface();
	~TTerrainInterface() override;

	TClass& GetClass() const override;
	// The virtual order matches the original vtable (symbols/vtables.csv).
	virtual void Destroy();
	virtual void DiscardSectionList(TQList<TTerrainSectionSetElem>& sections);
	virtual void GetSectionSetSphere(TVector3& center, float radius, TVector3& eye, TVector2& size,
	                                 TQList<TTerrainSectionSetElem>& sections);
	// (MSVC puts functions with the same name into the vtable in reverse order.)
	virtual TTerrainSection* ActivateTerrainSection(unsigned int x, unsigned int z, TTerrainSection* section,
	                                                TVector3* eye);
	virtual TTerrainSection* ActivateTerrainSection(TTerrainSection* section, TVector3* eye);
	virtual TTerrainSection* ActivateTempSection(TVector3* eye);
	virtual float GetShadow(unsigned int x, unsigned int z) const;
	virtual float GetShadow(float x, float z) const;
	virtual void ComputeStrataBuffer(TStrataFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
	                                 unsigned int lod, unsigned int);
	virtual void ComputeShadowBuffer(TShadowFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
	                                 unsigned int lod, unsigned int);
	virtual void ComputeAuxBuffer(unsigned int sectionX, unsigned int sectionZ);
	// A bit for each quarter of the section without grass.
	virtual unsigned int ComputeGrassMask(TTerrainSection* section);
	virtual void CullTerrain(TPlane* planes, unsigned int numPlanes, TTerrainSection** sections, unsigned int, TPlane*,
	                         int);

	void Create(TClass& heightField, unsigned int sectionsX, unsigned int sectionsZ, TRenderInterface* renderer,
	            const char* name);
	void ResetSections();
	void UpdateQuadTree(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void UpdateWaterDepth();

	THeightField* GetHeightField() const;
	TRenderInterface* GetRenderer();
	TTerrainShader* GetTerrainShader();
	TTerrainSection* GetSection(unsigned int x, unsigned int z) const;
	unsigned int GetSectionFlags(unsigned int x, unsigned int z) const;
	void SetSectionFlags(unsigned int x, unsigned int z, unsigned int flags);
	void AddSectionFlags(unsigned int x, unsigned int z, unsigned int flags);
	// Of the surface as it is drawn at the section's level of detail.
	float GetLODHeight(float x, float z) const;

	// Heights are changed in a buffer; unlocking puts them back.
	THeightFieldBuffer* LockBuffer(unsigned int sectionX, unsigned int sectionZ);
	void UnlockBuffer(THeightFieldBuffer* buffer);
	// The cache gets the heights of a section and those around it: the first of the section is in the second row and
	// column.
	void CacheSectionHeights(unsigned int sectionX, unsigned int sectionZ);
	float* GetHeightCache();
	unsigned int GetHeightCacheWidth();

	TTerrainMeshEx* GetFreeMesh();
	TStrataFieldBuffer* CacheStrataBuffer(unsigned int sectionX, unsigned int sectionZ, TTerrainSection* section);
	TShadowFieldBuffer* CacheShadowBuffer(unsigned int sectionX, unsigned int sectionZ, TTerrainSection* section);
	void DeactivateTerrainSection(TTerrainSection* section);
	void DeactivateTerrainSectionMesh(TTerrainSection* section);
	void DeactivateTerrainSectionShadow(TTerrainSection* section);
	void DeactivateTerrainSectionStrata(TTerrainSection* section);

	TIMPORT_DATA static TClass m_sClass;

protected:
	// Where the mesh wants each of the section's vertices.
	unsigned short* GetVRemapTable();

private:
	std::byte m_aUnused[0x504]; // not known here
};

JPOG_ASSERT_SIZE(TTerrainInterface, 0x508);

} // namespace Toshi
