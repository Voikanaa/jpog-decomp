#include "toshi/render/TModel.h"

#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/memory/TMemory.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TMesh.h"
#include "toshi/render/TRenderContext.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <cstdint>
#include <new>
#include <vector>

namespace Toshi
{

namespace
{

constexpr std::uint32_t kMagic = 0x4C444D54; // "TMDL"

struct FileHeader
{
	std::uint32_t uiMagic;
	std::uint32_t uiUnknown4; // 0
	std::uint32_t uiSize;     // of the rest
};
static_assert(sizeof(FileHeader) == 0xC);

struct FileModel
{
	char szLibrary[16]; // the keyframe library
	std::int32_t iSkeletonSize;
	std::uint32_t uiSkeletonBase; // see SkeletonLoader
	std::int32_t iTCount;         // the model's range of the library
	std::int32_t iQCount;
	std::int32_t iSCount;
	std::int32_t iTBase;
	std::int32_t iQBase;
	std::int32_t iSBase;
};
static_assert(sizeof(FileModel) == 0x30);

constexpr int kMaxSkeletonSize = 0x1000000; // the largest one is under 1 MB

// Null if the file isn't valid.
TSkeleton* ReadSkeleton(TFile* file)
{
	FileHeader header;
	FileModel model;
	if (file->Read(&header, sizeof(header)) != static_cast<int>(sizeof(header)) || header.uiMagic != kMagic ||
	    file->Read(&model, sizeof(model)) != static_cast<int>(sizeof(model)) || model.iSkeletonSize <= 0 ||
	    model.iSkeletonSize > kMaxSkeletonSize)
		return nullptr;
	std::vector<unsigned char> data(static_cast<std::size_t>(model.iSkeletonSize));
	if (file->Read(data.data(), model.iSkeletonSize) != model.iSkeletonSize)
		return nullptr;
	TSkeleton* skeleton = jpog::SkeletonLoader::Load(data.data(), model.iSkeletonSize, model.uiSkeletonBase,
	                                                 model.iTCount, model.iQCount);
	if (skeleton == nullptr)
		return nullptr;
	model.szLibrary[sizeof(model.szLibrary) - 1] = '\0';
	TKeyframeLibrary* library =
	    TRenderInterface::GetRenderer()->GetKeyframeLibraryManager().GetLibrary(model.szLibrary);
	skeleton->GetKeyLibraryInstance().CreateEx(library, model.iTCount, model.iQCount, model.iSCount, model.iTBase,
	                                           model.iQBase, model.iSBase);
	return skeleton;
}

} // namespace

// --- TModelLOD ---

TModelLOD::TModelLOD() : m_oVisSphere(0.0f, 0.0f, 0.0f, 0.0f), m_iMeshCount(0), m_apMeshes(nullptr)
{
}

TModelLOD::TModelLOD(const TModelLOD& other) = default;
TModelLOD& TModelLOD::operator=(const TModelLOD& other) = default;

TSphere& TModelLOD::GetVisSphere()
{
	return m_oVisSphere;
}

int TModelLOD::GetMeshCount()
{
	return m_iMeshCount;
}

TMesh* TModelLOD::GetMesh(int index)
{
	return m_apMeshes[index];
}

// --- TModel ---

TModel::TModel()
    : m_uiFlags(0), m_iInstanceCount(0), m_iLODCount(0), m_fCoarseBoundingRadius(0.0f), m_pSkeleton(nullptr)
{
}

TModel::~TModel() = default;

// The original doesn't check the file.
bool TModel::LoadTMD(const char* path)
{
	TFile* file = TFile::Create(TCString(path), 1);
	if (file == nullptr)
		return false;
	m_pSkeleton = ReadSkeleton(file);
	const bool loaded = m_pSkeleton != nullptr && LoadTMDHAL(file);
	TFile::Destroy(file);
	return loaded;
}

TModelInstance* TModel::CreateInstance()
{
	void* memory = tmalloc(sizeof(TModelInstance), nullptr, -1);
	if (memory == nullptr)
		return nullptr;
	auto* instance = new (memory) TModelInstance(this);
	instance->m_pSkeletonInstance = m_pSkeleton->CreateInstance(true);
	if (instance->m_pSkeletonInstance == nullptr)
	{
		instance->~TModelInstance();
		tfree(memory);
		return nullptr;
	}
	++m_iInstanceCount;
	return instance;
}

unsigned int TModel::GetFlags()
{
	return m_uiFlags;
}

bool TModel::IsCreated()
{
	return (m_uiFlags & FLAG_CREATED) != 0;
}

bool TModel::IsLoaded()
{
	return (m_uiFlags & FLAG_LOADED) != 0;
}

int TModel::GetInstanceCount()
{
	return m_iInstanceCount;
}

TSkeleton* TModel::GetSkeleton()
{
	return m_pSkeleton;
}

int TModel::GetLODCount()
{
	return m_iLODCount;
}

TModelLOD& TModel::GetLOD(int index)
{
	return m_aLODs[index];
}

TSphere& TModel::GetVisSphere()
{
	return m_aLODs[0].GetVisSphere();
}

float TModel::GetCoarseBoundingRadius()
{
	return m_fCoarseBoundingRadius;
}

const char* TModel::GetDebugName()
{
	return "";
}

void TModel::SetDebugName(const char*)
{
}

// --- TModelInstance ---

TModelInstance::TModelInstance(TModel* model) : m_pModel(model), m_pSkeletonInstance(nullptr), m_iLOD(0)
{
}

TModelInstance::~TModelInstance()
{
}

void TModelInstance::Delete()
{
	if (m_pSkeletonInstance != nullptr)
		m_pSkeletonInstance->Delete();
	--m_pModel->m_iInstanceCount;
	this->~TModelInstance();
	tfree(this);
}

void TModelInstance::Update(float deltaTime)
{
	m_pSkeletonInstance->UpdateTime(deltaTime);
}

void TModelInstance::Render()
{
	m_pSkeletonInstance->UpdateState();
	TRenderInterface::GetRenderer()->GetCurrentRenderContext()->SetSkeletonInstance(m_pSkeletonInstance);
	TModelLOD& lod = m_pModel->GetLOD(m_iLOD);
	for (int i = 0; i < lod.m_iMeshCount; ++i)
		lod.m_apMeshes[i]->Render();
}

TModel* TModelInstance::GetModel()
{
	return m_pModel;
}

TSkeletonInstance* TModelInstance::GetSkeletonInstance()
{
	return m_pSkeletonInstance;
}

int TModelInstance::SetLOD(int lod)
{
	const int old = m_iLOD;
	m_iLOD = lod;
	return old;
}

} // namespace Toshi
