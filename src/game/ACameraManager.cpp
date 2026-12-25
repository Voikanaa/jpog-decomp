#include "game/ACameraManager.h"

#include "game/ACamera.h"
#include "game/ADebugCamera.h"
#include "game/ASaveData.h"
#include "game/ATarget.h"
#include "game/AWorldCamera.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TScheduler;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ACameraManager, ATargetController)

ACamera* ACameraManager::sm_poDefaultCamera = nullptr;

namespace
{

TScheduler& GetGameScheduler()
{
	return *jpog::GetGameKernel()->GetScheduler();
}

} // namespace

ACameraManager::ACameraManager() : m_pActiveCamera(nullptr)
{
}

ACameraManager::~ACameraManager() = default;

ACameraManager* ACameraManager::GetCameraManager()
{
	return jpog::GetCameraManager();
}

ACamera* ACameraManager::GetActiveCamera() const
{
	return m_pActiveCamera;
}

void ACameraManager::RequestTargetPosition(ATarget& target) const
{
	if (!m_pActiveCamera)
		return;
	switch (m_pActiveCamera->GetTargetSelectionType())
	{
	case ATarget::TARGET_POINT:
	{
		TVector3 position;
		m_pActiveCamera->GetTargetPosition(position);
		target.SetTargetPoint(position);
		break;
	}
	case ATarget::TARGET_RAY:
	{
		TVector3 origin;
		TVector3 direction;
		m_pActiveCamera->GetTargetRay(origin, direction);
		target.SetTargetRay(origin, direction);
		break;
	}
	default:
		break;
	}
}

// As a task

bool ACameraManager::OnCreate()
{
	sm_poDefaultCamera = CreateCamera(&ADebugCamera::m_sClass);
	SetActiveCamera(sm_poDefaultCamera);
	return TTask::OnCreate();
}

bool ACameraManager::OnUpdate(float deltaTime)
{
	return TTask::OnUpdate(deltaTime);
}

void ACameraManager::OnActivate()
{
	if (m_pActiveCamera)
		m_pActiveCamera->Activate(true);
	TTask::OnActivate();
}

void ACameraManager::OnDeactivate()
{
	if (m_pActiveCamera)
		m_pActiveCamera->Activate(false);
	TTask::OnDeactivate();
}

// Changing the camera

bool ACameraManager::SetCameraType(const TClass* type)
{
	if (m_pActiveCamera->GetClass() == *type)
		return true;
	ACamera* camera = CreateCamera(type);
	if (!camera)
		return false;
	if (m_pActiveCamera)
	{
		camera->CopyFromPrevious(*m_pActiveCamera);
		if (m_pActiveCamera != sm_poDefaultCamera)
			DeleteCamera(m_pActiveCamera);
		SetActiveCamera(nullptr);
	}
	SetActiveCamera(camera);
	return true;
}

bool ACameraManager::SetCameraType(const TCString& type)
{
	return SetCameraType(TClass::Find(type.GetString(0), &ACamera::m_sClass));
}

bool ACameraManager::SetDefaultCamera()
{
	if (m_pActiveCamera->GetClass() == sm_poDefaultCamera->GetClass())
		return true;
	if (m_pActiveCamera)
	{
		sm_poDefaultCamera->CopyFromPrevious(*m_pActiveCamera);
		DeleteCamera(m_pActiveCamera);
		SetActiveCamera(nullptr);
	}
	SetActiveCamera(sm_poDefaultCamera);
	return true;
}

ACamera* ACameraManager::CreateCamera(const TClass* type)
{
	auto* camera = static_cast<ACamera*>(GetGameScheduler().CreateTask(*type, this));
	if (!camera->Create())
		return nullptr;
	camera->Activate(false);
	return camera;
}

void ACameraManager::DeleteCamera(ACamera* camera)
{
	if (!camera)
		return;
	if (camera == m_pActiveCamera)
		m_pActiveCamera = nullptr;
	GetGameScheduler().GetTree()->Remove(camera, false);
	delete camera;
}

void ACameraManager::SetMRUCamera(ACamera* camera)
{
	if (camera)
		GetGameScheduler().GetTree()->InsertHead(this, camera);
}

void ACameraManager::SetActiveCamera(ACamera* camera)
{
	if (m_pActiveCamera && m_pActiveCamera->IsActive())
		m_pActiveCamera->Activate(false);
	m_pActiveCamera = camera;
	if (camera)
		camera->Activate(true);
	SetMRUCamera(m_pActiveCamera);
}

// Saving

bool ACameraManager::Serialise(ASaveData& data)
{
	TCString type;
	if (m_pActiveCamera)
		type = m_pActiveCamera->GetClass().GetName();
	data.PutValue("CameraType", Toshi::TSystem::GetCStringPool()->Get(type));
	if (m_pActiveCamera)
	{
		const char* name = m_pActiveCamera->GetClass().GetName();
		data.StartSubSection(name);
		m_pActiveCamera->Serialise(data);
		data.EndSubSection(name);
	}
	return true;
}

bool ACameraManager::Deserialise(ASaveData& data)
{
	TPCString type;
	data.GetValue("CameraType", type);
	if (type->IsEmpty())
		return true;
	const bool result = SetCameraType(*type);
	const char* name = m_pActiveCamera->GetClass().GetName();
	data.StartSubSection(name);
	m_pActiveCamera->Deserialise(data);
	data.EndSubSection(name);
	SetCameraType(&AWorldCamera::m_sClass);
	return result;
}
