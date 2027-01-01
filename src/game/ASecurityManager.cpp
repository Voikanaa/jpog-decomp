#include "game/ASecurityManager.h"

#include "game/ASecurityCameraComponent.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ASecurityManager, TObject)

ASecurityManager::ASecurityManager() = default;
ASecurityManager::~ASecurityManager() = default;

bool ASecurityManager::Create()
{
	return true;
}

void ASecurityManager::AddCamera(ASecurityCameraComponent* camera)
{
	m_oCameras.InsertTail(new Toshi::TNodeWrapper<ASecurityCameraComponent>(camera));
}

void ASecurityManager::RemoveCamera(ASecurityCameraComponent* camera)
{
	for (auto* node = m_oCameras.Begin(); node != m_oCameras.End(); node = node->Next())
	{
		if (node->m_pObject == camera)
		{
			m_oCameras.Remove(node);
			delete node;
			return;
		}
	}
}

int ASecurityManager::GetSecurityCameraCount()
{
	return 0;
}

void ASecurityManager::AlertBreakout(const Toshi::TVector2& position, const Toshi::TManagedPtr<AUnitProxy>& unit)
{
	for (auto* node = m_oCameras.Begin(); node != m_oCameras.End(); node = node->Next())
	{
		if (node->m_pObject->AlertBreakout(position, unit))
			return;
	}
}

void ASecurityManager::CalculateSecurityRating()
{
}

void ASecurityManager::AlertUserOfBreakout(const Toshi::TVector3&)
{
}
