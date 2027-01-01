#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TGenericDList.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/TRenderInterface.h"

namespace jpog
{
class TerrainQuadTree;
namespace test
{
struct TerrainAccess;
}
} // namespace jpog

namespace Toshi
{

class TGrassShader;
class THeightField;
class THeightFieldBuffer;
class TLightingNode;
class TMaterial;
class TPlane;
class TRenderInterface;
class TShadowFieldBuffer;
class TStrataFieldBuffer;
class TTerrainDecal;
class TTerrainGrassMesh;
class TTerrainMeshEx;
class TTerrainSection;
class TTerrainSectionSetElem;
class TTerrainShader;
class TTerrainVertexCache;
class TTPatchStrip;
class TResource;
class TWaterShader;
class TVector2;
template <class T> class TQList;

// The terrain engine (TTerrainInterface.dll): the height field, its sections and their level of
// detail, the caches that feed the terrain shader, and the decals. One instance at a time
// (ms_pTerrainInterface); the game subclasses it (ASimJPTerrain), which adds Create and Precache
// to the vtable.
class TTerrainInterface : public TObject
{
public:
	// Our names; the original only has the type.
	enum TERRAINLOD
	{
		TERRAINLOD_LOW,
		TERRAINLOD_MEDIUM,
		TERRAINLOD_HIGH,
	};

	TTerrainInterface();
	~TTerrainInterface() override;

	TClass& GetClass() const override;

	// The virtual order matches the original vtable. MSVC puts overloads in reverse order of
	// declaration, so each pair is declared in the reverse of its vtable order.
	virtual void Destroy();
	virtual void DiscardSectionList(TQList<TTerrainSectionSetElem>& list);
	virtual void GetSectionSetSphere(TVector3& centre, float radius, TVector3& eye, TVector2& direction,
	                                 TQList<TTerrainSectionSetElem>& list);
	virtual TTerrainSection* ActivateTerrainSection(unsigned int x, unsigned int z, TTerrainSection* section,
	                                                TVector3* eye);
	virtual TTerrainSection* ActivateTerrainSection(TTerrainSection* section, TVector3* eye);
	virtual TTerrainSection* ActivateTempSection(TVector3* eye);
	virtual float GetShadow(unsigned int x, unsigned int z) const;
	virtual float GetShadow(float x, float z) const;
	virtual void ComputeStrataBuffer(TStrataFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
	                                 unsigned int lod, unsigned int oldLOD);
	virtual void ComputeShadowBuffer(TShadowFieldBuffer& buffer, unsigned int sectionX, unsigned int sectionZ,
	                                 unsigned int lod, unsigned int oldLOD);
	virtual void ComputeAuxBuffer(unsigned int x, unsigned int z);
	// A bit for each quarter of the section without grass.
	virtual unsigned int ComputeGrassMask(TTerrainSection* section);
	// The sections inside the planes selected by `planeMask`, as a list through
	// TTerrainSection::NextSection; each gets the planes it crosses in its system flags. Sections
	// crossing a plane selected by `extraMask` are also checked against `extraPlanes`.
	virtual void CullTerrain(TPlane* planes, unsigned int planeCount, TTerrainSection** sections,
	                         unsigned int planeMask, TPlane* extraPlanes, int extraMask);

	void Create(TClass& heightField, unsigned int sectionsX, unsigned int sectionsZ, TRenderInterface* renderer,
	            const char* name);

	static TTerrainInterface* TSTDCALL GetTerrainInterface();
	static TERRAINLOD TSTDCALL GetLODDetail();
	static void TSTDCALL SetLODDetail(TERRAINLOD lod);

	THeightField* GetHeightField() const;
	// The section at (x, z), in sections; not range checked.
	TTerrainSection* GetSection(unsigned int x, unsigned int z) const;
	// The size of the height field, in elements.
	unsigned int GetSizeX() const;
	unsigned int GetSizeZ() const;
	float* GetHeightCache();
	unsigned int GetHeightCacheWidth();
	int GetActiveMeshCount();
	TRenderInterface* GetRenderer();
	TTerrainShader* GetTerrainShader();
	TGrassShader* GetGrassShader();
	const TVector3& GetSunColour() const;
	const TVector3& GetAmbientColour() const;
	unsigned int GetVertexCacheTStamp() const;
	void SetMaterial(int index, TMaterial* material);
	void EnableRenderEnvMap(bool enable);

	// The colours also go to the terrain shader and, if there is one, the grass shader.
	void SetLightColours(const TVector3& ambient, const TVector3& sun);
	void SetAmbientColour(const TVector3& colour);
	void SetSunColour(const TVector3& colour);
	void SetWaterHeight(float height);
	void SetGrassModulateScale(float scale);
	// Gives the terrain shader the depth of the sea: minus the highest height on the field's edges,
	// clamped to 1.5-4.5.
	void UpdateWaterDepth();

	// Heights in -y up, like THeightField. The TVector3 forms set y to minus the height at (x, z).
	float GetHeight(int x, int z) const;
	float GetHeight(unsigned int x, unsigned int z) const;
	float GetHeight(float x, float z) const;
	void GetHeight(TVector3& position) const;
	// The height of the surface drawn at the section's level of detail: the grid cell of 2^LOD
	// elements under the point, split along the diagonal that alternates with the cell's parity.
	float GetLODHeight(float x, float z) const;
	void GetLODHeight(TVector3& position) const;
	// The same from the height cache, which must hold the point's section (CacheSectionHeights).
	float GetLODHeightFromCache(float x, float z);
	// Caches the 19x19 heights of a section and the ring around it, unless it is already cached.
	void CacheSectionHeights(unsigned int sectionX, unsigned int sectionZ);
	// Sets y and returns true if (x, z) is on the field; false leaves the position untouched.
	bool SafeGetHeight(TVector3& position) const;
	// Clamps (x, z) to the field, then sets y.
	void SafeGetHeightPositionSet(TVector3& position) const;
	unsigned int StataFromTexture(float value) const;

	// The flags of the section at (x, z), in sections.
	unsigned int GetSectionFlags(unsigned int x, unsigned int z) const;
	void SetSectionFlags(unsigned int x, unsigned int z, unsigned int flags);
	void AddSectionFlags(unsigned int x, unsigned int z, unsigned int flags);

	void SetUVMatrix(TMatrix44* matrix, int index);
	void GetUVMatrix(TMatrix44* matrix, int index);
	void CompileUVMatrices();

	THeightFieldBuffer* LockBuffer(unsigned int sectionX, unsigned int sectionZ);
	// Gives the buffer back to the height field: the section is deactivated, its decals and bounds
	// are recomputed.
	void UnlockBuffer(THeightFieldBuffer* buffer);
	// Recomputes the bounds of the sections in [x0, x1) x [z0, z1), and the culling boxes above them.
	void UpdateQuadTree(unsigned int x0, unsigned int z0, unsigned int x1, unsigned int z1);

	// Decals laid over the terrain (see TTerrainDecal); the first form uses the sun colour.
	TTerrainDecal* CreateDecal(int flags, TVector2* positions, TVector2* uvs, unsigned int count, TMaterial* material,
	                           int zBias, float alpha, TLightingNode* lightingNode);
	TTerrainDecal* CreateDecal(int flags, TVector2* positions, TVector2* uvs, unsigned int count, TMaterial* material,
	                           const TVector3& colour, int zBias, float alpha, TLightingNode* lightingNode);
	TTerrainDecal* CreateDecal(int flags, const TVector2& centre, const TVector2& size, TMaterial* material,
	                           const TVector3& colour, int zBias, float alpha, TLightingNode* lightingNode);
	void DestroyDecal(TTerrainDecal* decal);
	void AddRoadDecal(unsigned char x, unsigned char z, TMaterial* material);

	// Returns the section's meshes, strata and shadow buffers to the free lists and unlinks it
	// from the active sections.
	void DeactivateTerrainSection(TTerrainSection* section);
	void DeactivateTerrainSectionMesh(TTerrainSection* section);
	void DeactivateTerrainSectionStrata(TTerrainSection* section);
	void DeactivateTerrainSectionShadow(TTerrainSection* section);
	// Deactivates every section and marks it dirty with empty bounds.
	void ResetSections();
	// The section's strata (shadow) buffer, computed for its level of detail if it has none; it
	// becomes the most recently used. A full cache takes the least recently used buffer.
	TStrataFieldBuffer* CacheStrataBuffer(unsigned int x, unsigned int z, TTerrainSection* section);
	TShadowFieldBuffer* CacheShadowBuffer(unsigned int x, unsigned int z, TTerrainSection* section);
	// A free mesh, taking one from an active section if there is none.
	TTerrainMeshEx* GetFreeMesh();

	unsigned int IncreaseVertexCacheTStamp();

	// Device loss: every section of the terrain is deactivated and the grass meshes are destroyed;
	// a reset creates them again.
	bool OnLostDevice();
	bool OnResetDevice();
	// How many times a buffer was taken from another section because the cache was full.
	int GetNumThrashedShadow();
	int GetNumThrashedStrata();

	TTERRAIN_DATA static TClass m_sClass;

	// Level of detail distances (squared before use) and limits, see TTerrainSection::ComputeLOD.
	TTERRAIN_DATA static TERRAINLOD sm_eLOD;
	TTERRAIN_DATA static float sm_fLowLODDist;
	TTERRAIN_DATA static float sm_fLev2LODDist;
	TTERRAIN_DATA static float sm_fLev1LODDist;
	TTERRAIN_DATA static float sm_fLowMountLODDist;
	TTERRAIN_DATA static float sm_fLev2MountLODDist;
	TTERRAIN_DATA static float sm_fLev1MountLODDist;
	// Sections whose height extent reaches this use the mountain distances.
	TTERRAIN_DATA static float sm_fMountainBounds;
	TTERRAIN_DATA static float sm_fWaterHeight;
	// Flatter sections than this always get the lowest detail.
	TTERRAIN_DATA static float sm_fLowLODHeightChange;

	TTERRAIN_DATA static unsigned int s_ui32DefaultMeshBufferCacheSize;
	TTERRAIN_DATA static unsigned int s_ui32DefaultStrataBufferCacheSize;
	TTERRAIN_DATA static unsigned int s_ui32DefaultShadowBufferCacheSize;
	TTERRAIN_DATA static unsigned int s_ui32DefaultGrassMeshCacheSize;

protected:
	// For each element of a section's 17x17 grid, its index in the order the vertices are sent.
	unsigned short* GetVRemapTable();

	// The texture coordinates of a section's 17x17 elements, row by row (set by the constructor).
	TTERRAIN_DATA static TVector2 s_avSectionUV[17 * 17];

private:
	friend class TTerrainSection;
	friend struct jpog::test::TerrainAccess;

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// At the start of each scene the active sections age by one list, and the activation stamp
	// moves on.
	static bool TSTDCALL BeginSceneCallback(TTerrainInterface* terrain, TRenderInterface* renderer,
	                                        TRenderInterface::BeginSceneEvent* event);
	// Writes one 7-byte strip entry and counts it.
	void OutputIndex(TTPatchStrip* strips, unsigned int& count, TTerrainSection* section, unsigned char a,
	                 unsigned char b, unsigned char c, unsigned char d, unsigned char e, unsigned char f,
	                 unsigned char g);

	// Ours; parts of Create and ActivateTerrainSection.
	void CreateResources(TRenderInterface& renderer);
	void OrderShaders(TRenderInterface& renderer);
	// Takes a mesh for the section and fills it. False if there are no more.
	bool ActivateMesh(unsigned int x, unsigned int z, TTerrainSection* section);
	void UpdateSectionTexture(unsigned int x, unsigned int z, TTerrainSection* section);
	void ActivateGrass(unsigned int x, unsigned int z, TTerrainSection* section, const TVector3& eye);
	void UseGrassMesh(TTerrainGrassMesh* grass);

	TTERRAIN_DATA static TTerrainInterface* ms_pTerrainInterface;
	TTERRAIN_DATA static unsigned int s_ui32TStamp;
	TTERRAIN_DATA static TTerrainVertexCache s_oTTerrainVertexCache[2023];

	unsigned int m_uiActivationStamp = 1; // a section is active when its time stamp equals this
	int m_iActiveMeshCount = 0;
	bool m_bOutOfMeshes = false; // until the next scene
	TVector3 m_oSunColour = TVector3(0.7f, 0.7f, 0.7f);
	TVector3 m_oAmbientColour = TVector3(0.3f, 0.3f, 0.3f);
	THeightField* m_pHeightField = nullptr;
	jpog::TerrainQuadTree* m_pQuadTree = nullptr;
	TTerrainSection* m_pSections = nullptr; // row by row, GetFieldSectionsX() per row
	unsigned int m_uiStrataBufferCacheSize;
	unsigned int m_uiShadowBufferCacheSize;
	TManagedPtr<TRenderInterface> m_pRenderer;
	// Strata and shadow buffers: free, and in use with the most recently used first.
	TDList<TStrataFieldBuffer> m_oFreeStrataBuffers;
	TDList<TStrataFieldBuffer> m_oUsedStrataBuffers;
	TDList<TShadowFieldBuffer> m_oFreeShadowBuffers;
	TDList<TShadowFieldBuffer> m_oUsedShadowBuffers;
	unsigned int m_uiNumStrataBuffers = 0; // in use
	unsigned int m_uiNumShadowBuffers = 0;
	unsigned int m_uiCachedSectionX = ~0u; // the section in the height cache (-1: none)
	unsigned int m_uiCachedSectionZ = ~0u;
	float* m_pHeightCache;
	unsigned int m_uiHeightCacheWidth;
	int m_iHeightCacheStamp; // decremented each time the cache is refilled
	TListener<TTerrainInterface, TRenderInterface, TRenderInterface::BeginSceneEvent> m_oBeginSceneListener;
	TDList<TTerrainMeshEx> m_oFreeMeshes;
	TDList<TGenericDList::TNode> m_oFreeSectionSetElems; // their memory, for the next TTerrainSectionSetElem
	// The active sections; GetFreeMesh takes from the end of the first or the start of the second.
	TDList<TTerrainSection> m_aActiveSections[3];
	TDList<TTerrainGrassMesh> m_oActiveGrassMeshes; // probably
	TTerrainMeshEx* m_pMeshCache = nullptr;         // s_ui32DefaultMeshBufferCacheSize of them
	TTerrainGrassMesh* m_pGrassMeshCache = nullptr; // s_ui32DefaultGrassMeshCacheSize of them
	unsigned char m_aUnknownC8[0x10] = {};          // the original never sets it
	TTerrainShader* m_pTerrainShader = nullptr;
	TMaterial* m_apMaterials[7] = {};
	TResource* m_pSystemShader = nullptr; // nobody uses it
	TMatrix44 m_aUVMatrices[16];
	bool m_bRenderEnvMap = false;
	TGrassShader* m_pGrassShader = nullptr;
	TWaterShader* m_pWaterShader = nullptr;
};

JPOG_ASSERT_SIZE(TTerrainInterface, 0x508);

} // namespace Toshi
