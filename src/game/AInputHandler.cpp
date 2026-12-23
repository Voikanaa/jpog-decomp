#include "game/AInputHandler.h"

#include "game/AApplication.h"
#include "game/AGUISystem.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/strings/TCString.h"

#include <new>

using namespace Toshi;

TClass AInputHandler::m_sClass("AInputHandler", &TTask::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                               DeinitialiseStatic, 0x10000);

AInputHandler::AInputHandler()
{
	g_oTheApp.GetKernel()->LoadInterface(TCString("TInputDXInterface"));
	m_pInputInterface = static_cast<TInputInterface*>(TClass::Find("TInputDXInterface", nullptr)->CreateObject());
	m_pInputInterface->SetExclusiveMode(true);
}

AInputHandler::~AInputHandler()
{
	m_oInputListener.Disconnect();
	delete m_pInputInterface;
}

TClass& AInputHandler::GetClass() const
{
	return m_sClass;
}

bool AInputHandler::OnCreate()
{
	m_pInputInterface->Initialise();
	m_oInputListener.Connect(m_pInputInterface->GetInputEventEmitter(), this, OnInputEvent, 0);
	return true;
}

bool AInputHandler::OnUpdate(float deltaTime)
{
	m_pInputInterface->AcquireAll();
	m_pInputInterface->ProcessEvents(deltaTime);
	return TTask::OnUpdate(deltaTime);
}

bool TSTDCALL AInputHandler::OnInputEvent(AInputHandler*, TInputInterface*, TInputInterface::InputEvent* event)
{
	if (event->GetSource()->IsA(TInputDeviceMouse::m_sClass) || event->GetSource()->IsA(TInputDeviceKeyboard::m_sClass))
		AGUISystem::GetGUISystem()->NotifyInputEvent(event);
	return true;
}

TObject* TSTDCALL AInputHandler::CreateObject()
{
	return new AInputHandler();
}

TObject* TSTDCALL AInputHandler::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AInputHandler();
}

void TSTDCALL AInputHandler::InitialiseStatic()
{
}

void TSTDCALL AInputHandler::DeinitialiseStatic()
{
}
