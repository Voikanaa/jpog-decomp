#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TTerrainMesh.h"
#include "toshi/renderd3d/TOrderTable.h"

struct IDirect3DBaseTexture8;
struct IDirect3DDevice8;
struct IDirect3DIndexBuffer8;
struct IDirect3DSurface8;
struct IDirect3DTexture8;
struct IDirect3DVertexBuffer8;
struct IDirect3DVolumeTexture8;

// The terrain on Direct3D 8 (TTerrainShaderD3D.dll), with the sky and the water. Only for the x86 build.
//
// High end (graphics cards with pixel shaders and volume textures): the terrain blends three volume textures, whose
// slices are the kinds of ground, the sky is computed from the sun and the air, and the water is a simulation on small
// textures (after Nvidia's water sample), which reflects the environment map. Low end: the terrain has one texture for
// all of it, the sky a texture of four colours, and the water 32 pictures.
namespace Toshi
{

class TRenderD3DInterface;
class TTerrainShaderHAL;

class TTerrainMaterialHAL : public TTerrainMaterial
{
public:
	TTerrainMaterialHAL();
	TTerrainMaterialHAL(const TTerrainMaterialHAL& other);
	~TTerrainMaterialHAL() override;

	TClass& GetClass() const override;
	void PreRender() override;
	void PostRender() override;
	void SetUVMatrix(TMatrix44* matrix, int stage) override;

	TRenderD3DInterface* GetRenderer() const;
	TTerrainShaderHAL* GetShader();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

class TTerrainMeshHAL : public TTerrainMesh
{
	friend class TTerrainShaderHAL;

public:
	TTerrainMeshHAL();
	TTerrainMeshHAL(const TTerrainMeshHAL& other);
	~TTerrainMeshHAL() override;

	TClass& GetClass() const override;
	bool Render() override;
	bool RenderDecal(TTerrainDecal* decal) override; // does nothing
	bool Allocate() override;
	void Deallocate() override;

	TTerrainMaterialHAL* GetMaterial();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TTerrainMeshHAL, 0x60);

class TTerrainShaderHAL : public TTerrainShader
{
	friend class TTerrainMaterialHAL;

public:
	TTerrainShaderHAL();
	TTerrainShaderHAL(const TTerrainShaderHAL&) = delete;
	~TTerrainShaderHAL() override;

	TClass& GetClass() const override;
	bool Create() override;
	bool Validate() override;
	void Invalidate() override;
	bool OnLostDevice() override;
	bool OnResetDevice() override;
	void OnDestroy() override;
	void Flush() override;
	void Render(TRenderPacket* packet) override;

	void SetLightColours(TVector3& ambient, TVector3& sun) override;
	void SetGrassModulateScale(float scale) override;
	void SetWaterHeight(float height) override; // does nothing
	// Draws a part of the terrain onto the texture of the whole. The bits of `mask` say which quarters of the mesh to
	// leave out. The arrays have 17 x 17 values; high end doesn't use them.
	void RenderToTexture(TTerrainMesh* mesh, unsigned int mask, unsigned char* types, unsigned char* strengths,
	                     unsigned char* lights) override;

	// How often drops fall into the water, 0 to 1, and how big they are.
	void SetDropletFreq(float frequency) override;
	void SetDropletMinMaxSize(float min, float max) override;
	void SetWindX(float x) override; // moves the waves
	void SetWindY(float y) override;
	float GetDropletFreq() override;
	float GetWindX() override;
	float GetWindY() override;
	float GetDropletMinSize() override;
	float GetDropletMaxSize() override;

	// These and their getters have no effect: the shader takes the sun and the atmosphere of the render context.
	void SetSunTheta(float theta) override;
	void SetSunIntensity(float intensity) override;
	void SetBetaRayMult(float mult) override;
	void SetBetaMieMult(float mult) override;
	void SetInscatteringMult(float mult) override;
	void SetHG(float hg) override;
	void SetReflectance(float reflectance) override;
	void SetScatteringNear(float distance) override;
	void SetScatteringFar(float distance) override;
	float GetSunTheta() override;
	float GetSunIntensity() override;
	float GetBetaRayMult() override;
	float GetBetaMieMult() override;
	float GetInscatteringMult() override;
	float GetHG() override;
	float GetReflectance() override;
	float GetScatteringNear() override;
	float GetScatteringFar() override;
	TSun* GetSun() override;
	TAtmosphere* GetAtmosphere() override;

	bool IsHighEndTerrain() override;
	bool IsTerrainDetailPass() override; // low end with a second texture for close by
	bool IsHighEndWater() override;
	void EnableHighEndTerrain(bool enable) override; // only if the graphics card can, like the next two
	void EnableTerrainDetailPass(bool enable) override;
	void EnableHighEndWater(bool enable) override;
	bool IsCapableHighEndTerrain() override;
	bool IsCapableTerrainDetailPass() override;
	bool IsCapableHighEndWater() override;
	bool IsCapableGrass() override;

	void ClearEnvMap(unsigned int colour) override;
	void EnableRenderEnvMap(bool enable) override;
	void SetSkySize(unsigned int segments, unsigned int rows, float height, float radius) override;
	void SetWaterSize(unsigned int segments, unsigned int rings, float radius, float growth) override;

	TTerrainMaterial* CreateMaterial(const char* name) override;
	TTerrainMaterial* CreateDecalMaterial(const char* name) override; // always null
	TTerrainMesh* CreateMesh(const char* name) override;
	unsigned int GetNumRendPackets() override;

	virtual TRenderD3DInterface* GetRenderer() const;
	virtual TOrderTable* GetOrderTable();
	// Pictures of clouds for the high-end sky, and which two of them to mix.
	virtual void SetSkyTex(int index, IDirect3DTexture8* texture);
	virtual void SetSkyBlend(int first, int second, float blend);
	virtual void SetLowEndSkyCols(const TVector3& colour0, const TVector3& colour1, const TVector3& colour2,
	                              const TVector3& colour3);
	virtual void RenderInscattering(char* fileName); // writes a picture of the sky's colours, for debugging

	void RenderSky();
	void RenderWater();
	void RenderEnvMap();
	void SetTerrainScatteringConstants(IDirect3DDevice8* device, bool unused);
	unsigned int CalcFogColour();
	// The colours of the terrain as a whole.
	IDirect3DTexture8* GetTerrainTexture();
	unsigned long GetVertexShaderHandle();
	unsigned long GetPixelShaderHandle();
	bool IsVolumeTextureMipping() const;

	bool LoadVolumeTextures();
	bool CreateLowEndTextures_TerrainSky();
	bool CreateLowEndTextures_Water();
	bool GetTexAddrCaps();
	bool GetLowEndTerrainCaps(); // always false
	void GetBlendMinMax();

	static TClass m_sClass;
	static const unsigned long* const SHADERDECL;
	static const unsigned long* const WATERSHADERDECL;
	static const unsigned long* const BUMPVSHADERDECL;
	static const unsigned long* const SKYSHADERDECL;

private:
	static constexpr unsigned int SKY_COLOUR = 0xFF7287A0;
	static constexpr unsigned int NUM_LODS = 4;
	static constexpr unsigned int NUM_SIDES = 4;
	static constexpr unsigned int NUM_WATER_TEXTURES = 32; // low end
	static constexpr unsigned int NUM_WATER_TARGETS = 5;   // high end

	// The texture coordinates of the four samples that a step of the water simulation takes.
	enum OFFSETS : int
	{
		OFFSETS_NEAREST,
		OFFSETS_STEP1,
		OFFSETS_STEP2,
		OFFSETS_BLUR,
		OFFSETS_NEIGHBOURS,
		NUM_OFFSETS,
	};

	// How the pixels of the low-end textures are stored.
	enum LOWENDFORMAT : int
	{
		LOWENDFORMAT_565,
		LOWENDFORMAT_1555,
		LOWENDFORMAT_4444,
	};

	struct DropList // the engine's growing array, which it defines inline
	{
		int iGrow;
		int iCount;
		int iCapacity;
		TVector3* pDrops; // x and y from 0 to 1, z is the size
	};

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void CreateShaders();
	void DestroyShaders();
	void DelVertexShader(unsigned long* shader);
	void DelPixelShader(unsigned long* shader);
	bool CreateTextureRenderTargets(int width, int height);
	void DestroyTextureRenderTargets();
	bool CreateTerrainTextureRenderTargets();
	void DestroyTerrainTextureRenderTargets();
	bool InitSkyMesh(unsigned int segments, unsigned int rows, float height, float radius, bool highEnd,
	                 unsigned int& numVertices, unsigned int& numIndices);
	bool CreateWaterMesh(bool highEnd);
	unsigned short ConvertToR5G6B5(const TVector3& colour);
	unsigned short ConvertToA1R5G5B5(const TVector3& colour);
	unsigned short ConvertToA4R4G4B4(const TVector3& colour);

	bool GenerateNormalInit(int width, int height);
	void GenerateNormalMap();
	void DoSingleTimeStep_Optimized();
	void AddDroplet(float x, float y, float size);
	void AddNoise(float x, float y, float size);
	void DrawDroplets();
	void DrawNoise();
	void CreateUVOffsets(int width, int height);
	void CreateUVBlurOffsets();
	void SetOffsets(int offsets);
	void SetOffsets_NearestNeighbors();
	void SetOffsets_Step1();
	void SetOffsets_Step2();
	void SetOffsets_Blur();
	void SetOffsets_ZeroOffsets();

	unsigned long m_uiTextureVertexShader; // for RenderToTexture
	unsigned long m_uiNoisePixelShader;
	unsigned long m_uiTexturePixelShader;
	unsigned long m_uiVertexShader;
	unsigned long m_uiWaterVertexShader;
	unsigned long m_uiSkyVertexShader;
	unsigned long m_uiPixelShader;
	unsigned long m_uiEnvMapPixelShader;
	unsigned long m_uiWaterPixelShader;
	unsigned long m_uiSkyPixelShader;
	TOrderTable m_oOrderTable;
	IDirect3DVertexBuffer8* m_pGridVertexBuffer = nullptr; // x and z of a mesh's vertices
	IDirect3DVertexBuffer8* m_pWaterVertexBuffer = nullptr;
	IDirect3DVertexBuffer8* m_pSkyVertexBuffer = nullptr;
	IDirect3DIndexBuffer8* m_apIndexBuffers[NUM_LODS] = {};
	IDirect3DIndexBuffer8* m_apSideIndexBuffers[NUM_LODS][NUM_LODS][NUM_SIDES] = {}; // [lod][neighbour's lod][side]
	IDirect3DIndexBuffer8* m_pUnknown1E8 = nullptr;                                  // nothing uses it
	IDirect3DIndexBuffer8* m_pWaterIndexBuffer = nullptr;
	IDirect3DIndexBuffer8* m_pSkyIndexBuffer = nullptr;
	IDirect3DVolumeTexture8* m_apVolumeTextures[4] = {};
	IDirect3DTexture8* m_pLowEndTerrainTexture = nullptr;
	IDirect3DTexture8* m_pDetailTexture = nullptr;
	IDirect3DTexture8* m_pSkyColoursTexture = nullptr;
	IDirect3DTexture8* m_apWaterTextures[NUM_WATER_TEXTURES] = {};
	unsigned int m_uiMaxTextureWidth;
	unsigned int m_uiMaxTextureHeight;
	unsigned int m_uiTerrainTextureSize; // low end; a power of two
	int m_iTerrainTextureSizeLog2;
	unsigned int m_uiEnvMapColour = SKY_COLOUR; // the original doesn't set it
	float m_fTexelsPerUnit;
	int m_iLowEndFormat = LOWENDFORMAT_1555;
	bool m_bLowEndAlpha = true; // whether that format has alpha, which the grass needs
	unsigned int m_uiNumWaterVertices;
	unsigned int m_uiNumWaterIndices;
	bool m_bHighEndTerrain = false;
	bool m_bHighEndWater = false;
	bool m_bTerrainDetailPass = false;
	TVector3 m_oAmbientColour;
	TVector3 m_oSunColour;
	float m_fGrassModulateScale = 1.0f; // nothing uses it

	// The water simulation. The render targets change roles (the indices below).
	DropList m_oDroplets = {10, 0, 0, nullptr};
	DropList m_oNoise = {10, 0, 0, nullptr};
	IDirect3DTexture8* m_pDropletTexture = nullptr;
	IDirect3DTexture8* m_pNoiseTexture = nullptr;
	IDirect3DVertexBuffer8* m_pQuadVertexBuffer = nullptr;
	IDirect3DSurface8* m_pScreen = nullptr;
	IDirect3DSurface8* m_pScreenDepth = nullptr;
	IDirect3DTexture8* m_apWaterTargets[NUM_WATER_TARGETS] = {};
	IDirect3DSurface8* m_apWaterTargetSurfaces[NUM_WATER_TARGETS] = {};
	IDirect3DSurface8* m_pWaterTargetDepth = nullptr;
	IDirect3DTexture8* m_pTerrainTexture = nullptr; // high end
	IDirect3DSurface8* m_pTerrainTextureSurface = nullptr;
	IDirect3DTexture8* m_pWaterSource = nullptr; // the target with the waves
	int m_iWaterState = 0;                       // 1 once the targets have waves
	int m_iWaterTargetNew = 2;
	int m_iWaterTargetOld = 0;
	int m_iWaterTargetNormals = 3;
	int m_iWaterTargetEnvMap = 4;
	int m_iWaterTargetForces = 1;
	unsigned long m_uiWaterStepVertexShader;
	unsigned long m_uiBlurPixelShader;
	unsigned long m_uiNormalMapPixelShader;
	unsigned long m_uiStep1PixelShader;
	unsigned long m_uiStep2PixelShader;
	unsigned int m_uiEnvMapAddressMode = 1; // mirror, border or wrap, the first that the graphics card can
	unsigned int m_uiClampAddressMode = 1;  // border or wrap
	float m_fForceScale = 0.5f;
	float m_fVelocityScale = 0.5f;
	float m_fBlurDistance = 0.11f;
	float m_fNormalScale = 0.53f;
	float m_fDamping = 0.98f;
	float m_fBlurWeight = 0.17f;
	float m_fWindY = 0.0f;
	float m_fWindX = 0.0f;
	float m_fDropletFrequency = 0.0f;
	float m_fDropletMinSize = 0.07f;
	float m_fDropletMaxSize = 0.15f;
	float m_fNoiseFrequency = 0.175f;
	float m_fNoiseMinSize = 0.3f;
	float m_fNoiseMaxSize = 0.46f;
	bool m_bVolumeTextureMipping;
	bool m_bUnknown3B1 = true;
	TVector4 m_oWaterConstants;
	TMatrix44 m_oQuadMatrix;
	TVector4 m_aOffsets[NUM_OFFSETS][4];
	TVector2 m_oTexelSize;
	TVector2 m_oBlurBias{0.0f, 0.0f};
	int m_iWaterTargetWidth;
	int m_iWaterTargetHeight;

	unsigned int m_uiNumSkyVertices;
	unsigned int m_uiNumSkyIndices;
	unsigned int m_uiSkySegments = 20;
	unsigned int m_uiSkyRows = 20;
	float m_fSkyHeight = 80.0f;
	float m_fSkyRadius = 145.0f;
	IDirect3DTexture8* m_apSkyTextures[5] = {};
	int m_iSkyTexture0 = 0;
	int m_iSkyTexture1 = 0;
	float m_fSkyBlend = 0.0f;
	unsigned short m_auiSkyColours[4]; // low end, in the format of its texture
	unsigned int m_uiWaterSegments = 24;
	unsigned int m_uiWaterRings = 40;
	float m_fWaterRadius = 0.5f;
	float m_fWaterGrowth = 0.5f;
	float m_fWaterTime = 0.0f;
	float m_fWaterFrameTime = 1.0f / 30.0f; // low end
	float m_fWaterFramesPerSecond;
	unsigned int m_uiFogColour = 0xFF60C0FF;
	float m_fMinBlend = 0.0f;
	float m_fMaxBlend = 1.0f;
};

JPOG_ASSERT_SIZE(TTerrainShaderHAL, 0x5C4);

} // namespace Toshi
