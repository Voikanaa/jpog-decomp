#include "game/AAutosaveManager.h"

#include "game/AOptions.h"
#include "game/ASaveData.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TTask;
using Toshi::TWString;

JPOG_DEFINE_CLASS(AAutosaveManager, TTask)

AAutosaveManager* AAutosaveManager::s_pInstance = nullptr;

AAutosaveManager::AAutosaveManager()
    : m_bIsRunning(false), m_fLastSave(0.0f), m_fFrequency(0.0f), m_fTime(0.0f), m_iFileCount(2), m_iFile(0)
{
	s_pInstance = this;
}

AAutosaveManager::~AAutosaveManager()
{
	s_pInstance = nullptr;
}

bool AAutosaveManager::OnCreate()
{
	s_pInstance->DeserialiseOptions(*AOptions::GetOptions());
	return TTask::OnCreate();
}

bool AAutosaveManager::OnUpdate(float deltaTime)
{
	if (m_bIsRunning && m_fFrequency > 0.0f)
	{
		m_fTime += deltaTime;
		if (m_fTime - m_fLastSave > m_fFrequency)
		{
			TCString name;
			name.Format("Autosave%d", m_iFile + 1);
			ASaveData data(false);
			if (data.CreateNew(TCString("Data\\SaveGame"), name, TWString(""), ASaveData::SAVEFILE_BINARY))
				data.Serialise();
			m_iFile = m_iFile + 1 < m_iFileCount ? m_iFile + 1 : 0;
			m_fLastSave = m_fTime;
		}
	}
	return TTask::OnUpdate(deltaTime);
}

void AAutosaveManager::OnActivate()
{
	TTask::OnActivate();
	m_bIsRunning = true;
	m_fLastSave = 0.0f;
	m_fTime = 0.0f;
}

void AAutosaveManager::OnDeactivate()
{
	TTask::OnDeactivate();
	m_bIsRunning = false;
}

bool AAutosaveManager::SerialiseOptions(AOptions& options)
{
	options.PutOption("AutosaveFrequency", m_fFrequency);
	options.PutOption("AutosaveFiles", m_iFileCount);
	return true;
}

bool AAutosaveManager::DeserialiseOptions(AOptions& options)
{
	options.GetOption("AutosaveFrequency", m_fFrequency);
	options.GetOption("AutosaveFiles", m_iFileCount);
	return true;
}

AAutosaveManager* TSTDCALL AAutosaveManager::GetInstance()
{
	return s_pInstance;
}
