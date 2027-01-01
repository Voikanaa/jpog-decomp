#include "game/AModelRepos.h"

#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSceneObject.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGFXFileInstanceObject;
using Toshi::TGFXFileObject;
using Toshi::TObject;
using Toshi::TRenderInterface;
using Toshi::TVector3;

namespace
{

constexpr float PURGE_INTERVAL = 10.0f;
float s_fTimeSincePurge = 0.0f;

void DestroyInstance(TGFXFileInstanceObject* instance)
{
	if (instance != nullptr && !instance->IsDying())
		instance->DestroyResource();
}

void DestroyInstances(Toshi::TNodeList<AInstanceObj>& instances)
{
	while (instances.Count() > 0)
	{
		AInstanceObj* object = instances.Begin();
		DestroyInstance(object->m_pInstance);
		instances.Remove(object);
		delete object;
	}
}

void DestroyMainInstance(AModel& model)
{
	if (model.m_pMainInstance == nullptr)
		return;
	DestroyInstance(model.m_pMainInstance->m_pInstance);
	delete model.m_pMainInstance;
	model.m_pMainInstance = nullptr;
}

void DestroyAllInstances(AModel& model)
{
	DestroyInstances(model.m_oFreeInstances);
	DestroyInstances(model.m_oVisibleInstances);
	DestroyMainInstance(model);
}

// Hides an instance that is in no list and keeps it for the next user.
void KeepForLater(AModel& model, AInstanceObj* object)
{
	object->m_pInstance->SetVisible(false);
	model.m_oFreeInstances.InsertTail(object);
	object->m_pInstanceList = &model.m_oFreeInstances;
}

// One that was kept, in no list any more; null if there is none.
AInstanceObj* TakeFreeInstance(AModel& model)
{
	if (model.m_oFreeInstances.Count() == 0)
		return nullptr;
	AInstanceObj* object = model.m_oFreeInstances.Begin();
	model.m_oFreeInstances.Remove(object);
	object->m_pInstanceList = nullptr;
	return object;
}

void FlushDyingResources()
{
	// Destroying a resource can leave others to destroy.
	for (int i = 0; i < 3; ++i)
		TRenderInterface::GetRenderer()->FlushDyingResources();
}

} // namespace

JPOG_DEFINE_CLASS(AModelRepos, TObject)

AModelRepos::AModelRepos()
    : m_uiNextID(2), m_iNextInstance(1),
      m_pFiles(TRenderInterface::GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_GFXFILES))
{
}

AModelRepos::~AModelRepos()
{
	UnloadAllModels();
}

bool AModelRepos::Create(const AModelReposInitData&)
{
	return true;
}

void AModelRepos::PreCacheModels()
{
}

AModel* AModelRepos::LoadModel(const TCString& name)
{
	if (const AModel* loaded = GetModel(name))
		return const_cast<AModel*>(loaded);

	TCString baseName;
	GetBaseName(name, baseName);
	auto* file = static_cast<TGFXFileObject*>(
	    TRenderInterface::GetRenderer()->CreateResource(&TGFXFileObject::m_sClass, baseName.GetString(0), m_pFiles));
	if (file == nullptr)
		return nullptr;
	if (!file->Create(const_cast<char*>(name.GetString(0))))
	{
		file->DestroyResource(); // the original leaves it there
		return nullptr;
	}
	auto* model = new AModel();
	model->m_pFile = file;
	model->m_uiID = m_uiNextID++;
	model->m_sName = name.GetString(0);
	m_oModels.InsertTail(model);
	return model;
}

bool AModelRepos::UnloadModel(unsigned int id)
{
	auto* model = const_cast<AModel*>(GetModel(id));
	if (model == nullptr)
		return false;
	DestroyAllInstances(*model);
	FlushDyingResources(); // before the file; the original lets the instances use its freed skeleton
	model->m_pFile->DestroyResource();
	m_oModels.Remove(model);
	delete model;
	return true;
}

bool AModelRepos::UnloadAllModels()
{
	// The original crashes here if there are visible instances.
	for (AModel* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
		DestroyAllInstances(*model);
	FlushDyingResources();
	while (m_oModels.Count() > 0)
	{
		AModel* model = m_oModels.Begin();
		model->m_pFile->DestroyResource();
		m_oModels.Remove(model);
		delete model;
	}
	FlushDyingResources();
	return true;
}

bool AModelRepos::UnloadAllUnusedModels()
{
	for (AModel* model = m_oModels.Begin(); model != m_oModels.End();)
	{
		AModel* next = model->Next();
		if (model->m_iUserCount == 0)
			UnloadModel(model->m_uiID);
		model = next;
	}
	return true;
}

const AModel* AModelRepos::GetModel(unsigned int id)
{
	for (const AModel* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
	{
		if (model->m_uiID == id)
			return model;
	}
	return nullptr;
}

const AModel* AModelRepos::GetModel(const TCString& name)
{
	for (const AModel* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
	{
		if (model->m_sName.CompareNoCase(name.GetString(0), -1) == 0)
			return model;
	}
	return nullptr;
}

AInstanceNode* AModelRepos::InstantiateModel(AModel* model, Toshi::TResource* parent)
{
	if (model == nullptr)
		return nullptr;
	++model->m_iUserCount;
	auto* node = new AInstanceNode{};
	node->m_pParent = parent != nullptr
	                      ? parent
	                      : TRenderInterface::GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE);
	node->m_pModel = model;
	if (model->m_pMainInstance == nullptr)
	{
		model->m_pMainInstance = TakeFreeInstance(*model);
		if (model->m_pMainInstance == nullptr)
		{
			model->m_pMainInstance = new AInstanceObj();
			model->m_pMainInstance->m_pInstance =
			    model->m_pFile->CreateInstance(GetUniqueName(model).GetString(0), node->m_pParent);
		}
	}
	node->m_pInstanceObj = model->m_pMainInstance;
	return node;
}

void AModelRepos::DeInstantiateModel(AInstanceNode* node, bool keep)
{
	AModel& model = *node->m_pModel;
	AInstanceObj* object = node->m_pInstanceObj;
	Toshi::TNodeList<AInstanceObj>* list = object->m_pInstanceList;
	--model.m_iUserCount;
	if (!keep && list != nullptr) // the original crashes without a list
	{
		list->Remove(object);
		DestroyInstance(object->m_pInstance);
		delete object;
	}
	else if (model.m_iUserCount == 0)
	{
		if (list != nullptr)
			DestroyAllInstances(model);
		else
			DestroyMainInstance(model); // those kept for later stay
	}
	else if (list != nullptr)
	{
		list->Remove(object);
		KeepForLater(model, object);
	}
	else if (model.m_iUserCount == model.m_oVisibleInstances.Count())
	{
		// Nobody shares the main instance any more.
		KeepForLater(model, object);
		model.m_pMainInstance = nullptr;
	}
	delete node;
}

AInstanceNode* AModelRepos::InstantiateVisibleModel(AInstanceNode* node)
{
	if (node->IsVisible())
		return node;
	AModel& model = *node->m_pModel;
	if (node->m_pInstanceObj->m_pInstanceList == nullptr && model.m_iUserCount - model.m_oVisibleInstances.Count() == 1)
	{
		model.m_pMainInstance = nullptr; // this was its only user, who keeps it
	}
	else
	{
		node->m_pInstanceObj = TakeFreeInstance(model);
		if (node->m_pInstanceObj == nullptr)
		{
			node->m_pInstanceObj = new AInstanceObj();
			node->m_pInstanceObj->m_pInstance =
			    model.m_pFile->CreateInstance(GetUniqueName(&model).GetString(0), node->m_pParent);
		}
	}
	node->m_pInstanceObj->m_pInstanceList = &model.m_oVisibleInstances;
	node->GetInstance()->GetTransformObject()->SetParent(node->m_pParent);
	model.m_oVisibleInstances.InsertTail(node->m_pInstanceObj);
	return node;
}

AInstanceNode* AModelRepos::RemoveInvisibleModel(AInstanceNode* node)
{
	if (!node->IsVisible())
		return node;
	AModel& model = *node->m_pModel;
	AInstanceObj* object = node->m_pInstanceObj;
	model.m_oVisibleInstances.Remove(object);
	if (model.m_pMainInstance == nullptr)
	{
		object->m_pInstance->SetVisible(false);
		model.m_pMainInstance = object;
		object->m_pInstanceList = nullptr;
	}
	else
	{
		KeepForLater(model, object);
		node->m_pInstanceObj = model.m_pMainInstance;
	}
	return node;
}

void AModelRepos::PurgeInvisibleModels()
{
	s_fTimeSincePurge += jpog::GetGameKernel()->GetSystemTimer()->GetDelta();
	if (!(s_fTimeSincePurge > PURGE_INTERVAL))
		return;
	for (AModel* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
		DestroyInstances(model->m_oFreeInstances);
	s_fTimeSincePurge = 0.0f;
}

void AModelRepos::SetMainInstanceVisibilty()
{
	for (AModel* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
	{
		if (model->m_pMainInstance != nullptr)
			model->m_pMainInstance->m_pInstance->SetVisible(false);
	}
}

TGFXFileInstanceObject* AModelRepos::CreateNewModelInstanceDirect(unsigned int id, Toshi::TResource* parent)
{
	auto* model = const_cast<AModel*>(GetModel(id));
	if (model == nullptr)
		return nullptr;
	if (parent == nullptr)
		parent = TRenderInterface::GetRenderer()->GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE);
	return model->m_pFile->CreateInstance(GetUniqueName(model).GetString(0), parent);
}

void AModelRepos::DestroyModelInstanceDirect(TGFXFileInstanceObject* instance)
{
	instance->DestroyResource();
}

int AModelRepos::GetNumVisibleInstances()
{
	int count = 0;
	for (const AModel* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
		count += model->m_oVisibleInstances.Count();
	return count;
}

int AModelRepos::GetNumFreeInstances()
{
	int count = 0;
	for (const AModel* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
		count += model->m_oFreeInstances.Count();
	return count;
}

int AModelRepos::GetNumMainInstances()
{
	int count = 0;
	for (const AModel* model = m_oModels.Begin(); model != m_oModels.End(); model = model->Next())
		count += model->m_pMainInstance != nullptr ? 1 : 0;
	return count;
}

bool AModelRepos::SetRootNodeOffset(AModel* model, const TVector3& offset)
{
	if (model == nullptr)
		return false;
	auto* copy = new TVector3(offset);
	delete model->m_pRootNodeOffset; // the original leaks it
	model->m_pRootNodeOffset = copy;
	return true;
}

bool AModelRepos::SetRootNodeRotOffset(AModel* model, const TVector3& offset)
{
	if (model == nullptr)
		return false;
	model->m_oRootNodeRotOffset = offset;
	return true;
}

bool AModelRepos::IsRootNodeSetup(AModel* model)
{
	return model != nullptr && model->m_pRootNodeOffset != nullptr;
}

const TVector3& AModelRepos::GetRootNodeOffset(AModel* model)
{
	return IsRootNodeSetup(model) ? *model->m_pRootNodeOffset : TVector3::VEC_ZERO;
}

const TVector3& AModelRepos::GetRootNodeRotOffset(AModel* model)
{
	return model != nullptr ? model->m_oRootNodeRotOffset : TVector3::VEC_ZERO;
}

bool AModelRepos::GetBaseName(const TCString& path, TCString& name)
{
	constexpr int MAX_LENGTH = 8;
	if (path.Length() <= MAX_LENGTH)
	{
		name = path.GetString(0);
		return true;
	}
	int separator = 0;
	for (const char character : {'\\', '/'})
	{
		for (int next = separator; next >= 0; next = path.Find(character, separator + 1))
			separator = next;
	}
	if (separator >= path.Length() - 1)
		separator = 0;
	// Quirk `model-base-name`: without a folder this leaves out the first character.
	int start = separator + 1;
	int end = path.Find('_', start);
	if (end < 0)
		end = path.Length() - 1;
	int length = std::min(end - start, MAX_LENGTH);
	if (length < 1)
	{
		start = 0;
		length = MAX_LENGTH;
	}
	name.Copy(path.GetString(start), length);
	return true;
}

TCString AModelRepos::GetUniqueName(AModel* model)
{
	TCString baseName;
	GetBaseName(model->m_sName, baseName);
	const int number = m_iNextInstance++ % 1000;
	TCString name;
	name.Format("%s%d", baseName.GetString(0), number);
	return name;
}
