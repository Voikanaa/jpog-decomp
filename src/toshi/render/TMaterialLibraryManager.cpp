#include "toshi/render/TMaterialLibraryManager.h"

#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderInterface.h"

namespace Toshi
{

namespace
{

constexpr unsigned int kInvalidHandle = 0xFFFFFFFF;

} // namespace

TMaterialLibraryManager::TMaterialLibraryManager() : m_pInvalidMaterial(nullptr), m_apShaders()
{
}

TMaterialLibraryManager::~TMaterialLibraryManager() = default;

void TMaterialLibraryManager::Create()
{
	constexpr auto kSkinShader = static_cast<TRenderInterface::SYSRESOURCES>(9);
	auto* shader = static_cast<TSkinShader*>(TRenderInterface::s_Interface->GetSystemResource(kSkinShader));
	TSkinMaterial* material = shader->CreateMaterial(nullptr);
	m_pInvalidMaterial = material;
	material->SetBlendMode(0);
	material->SetNumTextures(4);
}

void TMaterialLibraryManager::Destroy()
{
	if (m_pInvalidMaterial != nullptr)
	{
		m_pInvalidMaterial->DestroyResource();
		m_pInvalidMaterial = nullptr;
	}
}

unsigned int TMaterialLibraryManager::LoadMaterialLibrary(const char* name)
{
	static unsigned int s_uiNextHandle = 1;
	auto* library = new TMaterialLibrary(this);
	if (!library->Create(name))
	{
		delete library;
		return kInvalidHandle;
	}
	m_oLibraries.InsertTail(library);
	library->m_uiHandle = s_uiNextHandle++;
	return library->m_uiHandle;
}

void TMaterialLibraryManager::UnloadMaterialLibrary(unsigned int handle)
{
	for (TMaterialLibrary* library = m_oLibraries.Begin(); library != m_oLibraries.End(); library = library->Next())
	{
		if (library->m_uiHandle == handle)
		{
			m_oLibraries.Remove(library);
			library->Destroy();
			delete library;
			return;
		}
	}
}

TMaterial* TMaterialLibraryManager::GetMaterial(const char* name)
{
	for (TMaterialLibrary* library = m_oLibraries.Begin(); library != m_oLibraries.End(); library = library->Next())
	{
		if (TMaterial* material = library->GetMaterial(name); material != nullptr)
			return material;
	}
	return m_pInvalidMaterial;
}

TMaterial* TMaterialLibraryManager::GetInvalidMaterial()
{
	return m_pInvalidMaterial;
}

TShader* TMaterialLibraryManager::GetShader(int index)
{
	return m_apShaders[index];
}

void TMaterialLibraryManager::SetShader(int index, TShader* shader)
{
	m_apShaders[index] = shader;
}

} // namespace Toshi
