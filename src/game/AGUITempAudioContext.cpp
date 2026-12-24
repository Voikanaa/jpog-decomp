#include "game/AGUITempAudioContext.h"

#include "game/ASoundManager.h"

#include <new>

using namespace Toshi;

// The version is assumed, as for the placeholder tasks (ASystemTasks.h).
TClass AGUITempAudioContext::m_sClass("AGUITempAudioContext", &TGUIAudioContext::m_sClass, CreateObject,
                                      CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);

AGUITempAudioContext::AGUITempAudioContext()
{
}

AGUITempAudioContext::~AGUITempAudioContext()
{
}

TClass& AGUITempAudioContext::GetClass() const
{
	return m_sClass;
}

void AGUITempAudioContext::PlaySound(short sound)
{
	if (ASoundManager* manager = ASoundManager::GetInstance())
		manager->PlaySound(sound);
}

TObject* TSTDCALL AGUITempAudioContext::CreateObject()
{
	return new AGUITempAudioContext();
}

TObject* TSTDCALL AGUITempAudioContext::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AGUITempAudioContext();
}

void TSTDCALL AGUITempAudioContext::InitialiseStatic()
{
}

void TSTDCALL AGUITempAudioContext::DeinitialiseStatic()
{
}
