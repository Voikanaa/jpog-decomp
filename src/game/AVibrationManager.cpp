#include "game/AVibrationManager.h"

#include "game/AOptions.h"
#include "game/StateLink.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TInputDeviceController;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TTask;
using Toshi::TVector4;

JPOG_DEFINE_CLASS(AVibrationManager, TTask)

AVibrationManager* AVibrationManager::ms_pVibrationManager = nullptr;

namespace
{

constexpr const char* OPTION_ACTIVE = "Vibration_Active";
constexpr auto ACTUATOR_FIRST = static_cast<TInputDeviceController::VIBRATION_ACTUATOR>(0);
constexpr auto ACTUATOR_SECOND = static_cast<TInputDeviceController::VIBRATION_ACTUATOR>(1);

} // namespace

void jpog::Vibration::Start(const TVector4& position, float strength, float duration, float innerRadius,
                            float outerRadius, int type)
{
	TMath::Clip(strength, 0.0f, 1.0f);
	m_oPosition = position;
	m_fStartStrength = strength;
	m_fStrength = strength;
	m_fDuration = duration;
	m_fTime = 0.0f;
	m_fInnerRadius = innerRadius;
	m_fOuterRadius = outerRadius;
	m_iType = type;
}

bool jpog::Vibration::Update(float deltaTime)
{
	if (m_fDuration < m_fTime)
		return false;
	if (m_iType == 1 || m_iType == 2)
	{
		const float rest = 1.0f - m_fTime / m_fDuration;
		m_fStrength = m_iType == 1 ? rest * m_fStartStrength : rest * rest * m_fStartStrength;
	}
	m_fTime += deltaTime;
	return true;
}

AVibrationManager::AVibrationManager() : m_oFeelerPosition(TVector4::VEC_ZERO)
{
	ms_pVibrationManager = this;
}

AVibrationManager::~AVibrationManager()
{
	ms_pVibrationManager = nullptr;
	m_oOptionListener.Disconnect();
	m_oControllerListener.Disconnect();
}

bool AVibrationManager::OnCreate()
{
	m_aVibrations = std::make_unique<jpog::Vibration[]>(MAX_VIBRATIONS);
	for (int i = 0; i < MAX_VIBRATIONS; ++i)
		m_oFree.InsertTail(&m_aVibrations[i]);
	m_oControllerListener.Connect(jpog::GetControllerChangeEmitter(), this, OnControllerChange, 0);
	m_oOptionListener.Connect(AOptions::GetOptions()->GetOptionLoadEmitter(), this, OnOptionLoad, 0);
	return TTask::OnCreate();
}

bool AVibrationManager::OnUpdate(float deltaTime)
{
	float strongest = 0.0f;
	for (jpog::Vibration* vibration = m_oActive.Begin(); vibration != m_oActive.End();)
	{
		jpog::Vibration& current = *vibration;
		vibration = vibration->Next();
		if (!current.Update(deltaTime))
		{
			m_oActive.Remove(&current);
			m_oFree.InsertTail(&current);
			continue;
		}
		const float distanceSq = (current.m_oPosition - m_oFeelerPosition).MagnitudeSq();
		if (distanceSq >= current.m_fOuterRadius * current.m_fOuterRadius)
			continue;
		float strength = current.m_fStrength;
		const float distance = TMath::Sqrt(distanceSq);
		if (current.m_fInnerRadius < distance)
		{
			const float rest =
			    1.0f - (distance - current.m_fInnerRadius) / (current.m_fOuterRadius - current.m_fInnerRadius);
			strength *= rest * rest;
		}
		if (strongest < strength)
			strongest = strength;
	}
	if (strongest != m_fStrength)
	{
		m_fStrength = strongest;
		if (m_pController)
			m_pController->SetVibration(ACTUATOR_FIRST, strongest);
	}
	return TTask::OnUpdate(deltaTime);
}

void AVibrationManager::OnDestroy()
{
	while (!m_oFree.IsEmpty())
		m_oFree.Remove(m_oFree.Begin());
	while (!m_oActive.IsEmpty())
		m_oActive.Remove(m_oActive.Begin());
	m_aVibrations.reset();
	m_oOptionListener.Disconnect();
	TTask::OnDestroy();
}

void AVibrationManager::OnActivate()
{
	if (m_pController)
		m_pController->SetVibration(ACTUATOR_FIRST, m_fStrength);
	TTask::OnActivate();
}

void AVibrationManager::OnDeactivate()
{
	if (m_pController)
		m_pController->SetVibration(ACTUATOR_FIRST, 0.0f);
	TTask::OnDeactivate();
}

AVibrationManager* TSTDCALL AVibrationManager::GetVibrationManager()
{
	return ms_pVibrationManager;
}

void AVibrationManager::AddVibration(const TVector4& position, float strength, float duration, float innerRadius,
                                     float outerRadius, int type)
{
	if (m_oFree.IsEmpty())
		return;
	jpog::Vibration* vibration = m_oFree.Begin();
	m_oFree.Remove(vibration);
	vibration->Start(position, strength, duration, innerRadius, outerRadius, type);
	m_oActive.InsertTail(vibration);
}

void AVibrationManager::RemoveAllVibrations()
{
	while (!m_oActive.IsEmpty())
	{
		jpog::Vibration* vibration = m_oActive.Begin();
		m_oActive.Remove(vibration);
		m_oFree.InsertTail(vibration);
	}
	m_fStrength = 0.0f;
	if (m_pController)
	{
		m_pController->SetVibration(ACTUATOR_FIRST, 0.0f);
		m_pController->SetVibration(ACTUATOR_SECOND, 0.0f);
	}
}

void AVibrationManager::SetFeelerPosition(const TVector4& position)
{
	m_oFeelerPosition = position;
}

bool AVibrationManager::DeserialiseOptions(AOptions& options)
{
	bool isActive = IsActive();
	options.GetOption(OPTION_ACTIVE, isActive);
	Activate(isActive);
	return true;
}

bool AVibrationManager::SerialiseOptions(AOptions& options)
{
	options.PutOption(OPTION_ACTIVE, IsActive());
	return true;
}

bool TSTDCALL AVibrationManager::OnControllerChange(AVibrationManager* manager, AInputHandler*,
                                                    AInputHandler::ControllerChangeEvent* event)
{
	manager->m_pController = event->m_pController;
	manager->Activate(event->m_pController && manager->IsActive());
	return true;
}

bool TSTDCALL AVibrationManager::OnOptionLoad(AVibrationManager* manager, AOptions* options, AOptionLoadEvent*)
{
	manager->DeserialiseOptions(*options);
	manager->SerialiseOptions(*options); // the options have it from now on
	return true;
}
