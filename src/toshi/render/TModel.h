#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/math/TSphere.h"
#include "toshi/render/TResource.h"

// Models (TRenderInterface.dll), loaded from `.tmd` files: a skeleton and up to five levels of detail
// (LODs) with their meshes. TRenderD3DInterface's TModelD3D reads the meshes.
namespace Toshi
{

class TFile;
class TMesh;
class TModelInstance;
class TSkeleton;
class TSkeletonInstance;

class TModelLOD
{
public:
	TModelLOD();
	TModelLOD(const TModelLOD& other);
	TModelLOD& operator=(const TModelLOD& other);

	TSphere& GetVisSphere();
	int GetMeshCount();
	TMesh* GetMesh(int index);

	// Filled by TModel::LoadTMDHAL.
	TSphere m_oVisSphere;
	int m_iMeshCount;
	TMesh** m_apMeshes;
};

JPOG_ASSERT_SIZE(TModelLOD, 0x18);

class TModel
{
	friend class TModelInstance;

public:
	static constexpr int MAX_LODS = 5; // our name

	virtual bool Create(const char* path, bool load) = 0;
	virtual void Delete() = 0;
	virtual bool Load(const char* path) = 0;
	virtual void Unload() = 0;

	// Null if there is no memory.
	TModelInstance* CreateInstance();

	unsigned int GetFlags();
	bool IsCreated();
	bool IsLoaded();
	int GetInstanceCount();
	TSkeleton* GetSkeleton();
	int GetLODCount();
	TModelLOD& GetLOD(int index);
	TSphere& GetVisSphere(); // of the first LOD
	float GetCoarseBoundingRadius();
	const char* GetDebugName(); // always empty

protected:
	TModel();
	virtual ~TModel();

	// Loads a `.tmd` file; its meshes with LoadTMDHAL.
	bool LoadTMD(const char* path);
	virtual bool LoadTMDHAL(TFile* file) = 0;
	void SetDebugName(const char* name); // does nothing

	enum : unsigned int // our names
	{
		FLAG_CREATED = 1,
		FLAG_LOADED = 2,
	};

	unsigned int m_uiFlags;
	int m_iInstanceCount;
	int m_iLODCount;
	float m_fCoarseBoundingRadius;
	TSkeleton* m_pSkeleton;
	TModelLOD m_aLODs[MAX_LODS];
};

JPOG_ASSERT_SIZE(TModel, 0x90);

// A model with a pose of its own.
class TModelInstance
{
	friend class TModel;

public:
	void Delete();

	void Update(float deltaTime);
	void Render(); // with the current render context

	TModel* GetModel();
	TSkeletonInstance* GetSkeletonInstance();
	int SetLOD(int lod); // returns the old one

protected:
	TModelInstance(TModel* model);
	~TModelInstance();

private:
	TModel* m_pModel;
	TSkeletonInstance* m_pSkeletonInstance;
	int m_iLOD;
};

JPOG_ASSERT_SIZE(TModelInstance, 0xC);

} // namespace Toshi
