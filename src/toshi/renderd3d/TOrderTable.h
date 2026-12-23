#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{

class TMaterial;
class TMesh;
class TOrderTable;
class TRegMaterial;
class TShader;
class TSkeletonInstance;

// One mesh to draw, with everything its shader needs (TRenderD3DInterface.dll).
class TRenderPacket
{
public:
	TRenderPacket();
	~TRenderPacket();

	TRenderPacket* GetNext();                    // the next packet with the same material
	TRenderPacket* SetNext(TRenderPacket* next); // returns the old one
	TRegMaterial* GetRegMat();
	void SetRegMat(TRegMaterial* material);
	TMesh* GetMesh();
	void SetMesh(TMesh* mesh);
	TMatrix44& GetModelViewMatrix();
	void SetModelViewMatrix(const TMatrix44& matrix);
	TSkeletonInstance* GetSkeletonInstance();
	void SetSkeletonInstance(TSkeletonInstance* skeleton);

	const TVector3& GetAmbient();
	void SetAmbient(const TVector3& colour);
	const TVector3& GetDiffuse();
	void SetDiffuse(const TVector3& colour);
	const TVector3& GetLightDir();
	void SetLightDir(const TVector3& direction);
	float GetAlphaFade();
	void SetAlphaFade(float fade);
	// Kept in steps of 1/255.
	float GetTextureFade();
	void SetTextureFade(float fade);

private:
	TRenderPacket* m_pNext;
	TRegMaterial* m_pRegMaterial;
	TMesh* m_pMesh;
	TMatrix44 m_oModelView;
	TSkeletonInstance* m_pSkeletonInstance;
	TVector3 m_oAmbient;
	TVector3 m_oDiffuse;
	TVector3 m_oLightDir;
	float m_fAlphaFade;
	unsigned char m_uiTextureFade;
};

JPOG_ASSERT_SIZE(TRenderPacket, 0x7C);

// A material in an order table, with the packets to draw with it (TRenderD3DInterface.dll).
class TRegMaterial : public TNodeList<TRegMaterial>::TNode
{
public:
	// The names of the values are not exported.
	enum : unsigned int
	{
		FLAG_REGISTERED = 0x1,
		FLAG_USED = 0x2, // since the last time it was drawn
	};

	TRegMaterial();
	~TRegMaterial();

	// Null if the order table is full; the original crashes then.
	TRenderPacket* AddRenderPacket(TMesh* mesh);
	void Render();

	unsigned int GetFlags();
	void SetFlags(unsigned int flags);
	TOrderTable* GetOrderTable();
	void SetOrderTable(TOrderTable* table);
	TMaterial* GetMaterial();
	void SetMaterial(TMaterial* material);
	TRenderPacket* GetRenderPackets(); // the last one added comes first
	TRegMaterial* GetNexUsedMaterial();
	void SetNexUsedMaterial(TRegMaterial* material);

private:
	unsigned int m_uiFlags;
	TOrderTable* m_pOrderTable;
	TMaterial* m_pMaterial;
	TRenderPacket* m_pRenderPackets;
	TRegMaterial* m_pNextUsedMaterial;
};

JPOG_ASSERT_SIZE(TRegMaterial, 0x20);

// Collects what a shader has to draw and draws it material by material (TRenderD3DInterface.dll).
class TOrderTable
{
public:
	TOrderTable(TShader* shader, unsigned int maxMaterials, unsigned int maxRendPackets);
	~TOrderTable();
	TOrderTable(const TOrderTable&) = delete;
	TOrderTable& operator=(const TOrderTable&) = delete;

	// Null if there are too many materials.
	TRegMaterial* RegisterMaterial(TMaterial* material);
	void DeregisterMaterial(TRegMaterial* material);
	void DeregisterAllMaterials();
	// Adds a material to those to be drawn, at the front.
	void UseMaterial(TRegMaterial* material);
	// Draws the opaque materials, or the blended ones and forgets all packets if
	// TRenderInterface_GetFlushShaderSorted() is set.
	void Render();
	// Null if there are too many packets; one less than the maximum can be used.
	TRenderPacket* AllocRenderPacket();

	TShader* GetShader();
	unsigned int GetMaxMaterials();
	unsigned int GetNumMaterials();
	unsigned int GetMaxRendPackets();
	unsigned int GetNumRendPackets();

private:
	TShader* m_pShader;
	unsigned int m_uiMaxMaterials;
	unsigned int m_uiMaxRendPackets;
	unsigned int m_uiNumRendPackets;
	TNodeList<TRegMaterial> m_oMaterials; // in m_pRegMaterials, like the free ones
	TNodeList<TRegMaterial> m_oFreeMaterials;
	TRegMaterial* m_pRegMaterials;
	TRenderPacket* m_pRenderPackets;
	TRegMaterial* m_pUsedMaterials;
	TRegMaterial* m_pUsedBlendedMaterials;
};

JPOG_ASSERT_SIZE(TOrderTable, 0x40);

} // namespace Toshi
