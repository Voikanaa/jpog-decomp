#include "game/AInputHandler.h"

#include "game/AApplication.h"
#include "game/AGUISystem.h"
#include "game/AOptions.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/Keyboard.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "toshi/inputdx/TInputDXDevice.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/strings/TCString.h"

#include <new>

using namespace Toshi;

TClass AInputHandler::m_sClass("AInputHandler", &TTask::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                               DeinitialiseStatic, 0x10000);

namespace
{

TInputDXDeviceKeyboard* s_pKeyboard = nullptr;
TInputInterface* s_pInput = nullptr;
AInputHandler* s_pHandler = nullptr;

} // namespace

TLString jpog::GetLocalisedKeyName(int doodad)
{
	return s_pKeyboard ? s_pKeyboard->GetLocalisedKeyName(doodad) : TLString();
}

void jpog::SetCursorKeys(int set, int up, int down, int left, int right)
{
	if (s_pKeyboard)
		s_pKeyboard->SetVirtStickDoodads(set, up, down, left, right);
}

void jpog::StopKeyRepeats()
{
	if (s_pInput)
		s_pInput->StopAllRepeats();
}

void jpog::UseController(TInputDevice* controller)
{
	s_pHandler->SetController(static_cast<TInputDeviceController*>(controller));
}

TEmitter<AInputHandler, AInputHandler::ControllerChangeEvent>* jpog::GetControllerChangeEmitter()
{
	return s_pHandler->GetControllerChangeEmitter();
}

bool jpog::IsCommandDown(AGUICommands::eSimJPCommandEnum command)
{
	if (!s_pInput)
		return false;
	AInputMap& map = *AInputMap::GetInputMap();
	auto position = map.FindInputMapping(command);
	while (const int doodad = map.GetNextInputMapping(command, position))
	{
		TNodeList<TInputDevice>& devices = s_pInput->GetDevices();
		for (TInputDevice* device = devices.Begin(); device != devices.End(); device = device->Next())
			if (device->IsDown(doodad))
				return true;
	}
	return false;
}

AInputHandler::AInputHandler() : m_oControllerEmitter(this)
{
	s_pHandler = this;
	g_oTheApp.GetKernel()->LoadInterface(TCString("TInputDXInterface"));
	m_pInputInterface = static_cast<TInputInterface*>(TClass::Find("TInputDXInterface", nullptr)->CreateObject());
	m_pInputInterface->SetExclusiveMode(true);
}

AInputHandler::~AInputHandler()
{
	m_oInputListener.Disconnect();
	m_oDeviceListener.Disconnect();
	s_pHandler = nullptr;
	s_pKeyboard = nullptr;
	s_pInput = nullptr;
	delete m_pInputInterface;
}

TClass& AInputHandler::GetClass() const
{
	return m_sClass;
}

bool AInputHandler::OnCreate()
{
	m_pInputInterface->Initialise();
	s_pInput = m_pInputInterface;
	TNodeList<TInputDevice>& devices = m_pInputInterface->GetDevices();
	for (TInputDevice* device = devices.Begin(); device != devices.End(); device = device->Next())
		if (device->IsA(TInputDeviceKeyboard::m_sClass))
			s_pKeyboard = static_cast<TInputDXDeviceKeyboard*>(device);
		else if (!m_pController && device->IsA(TInputDeviceController::m_sClass))
			SetController(static_cast<TInputDeviceController*>(device));
	m_pCommands = std::make_unique<AGUICommands>();
	m_pInputMap = std::make_unique<AInputMap>();
	m_pInputMap->DeserialiseOptions(*AOptions::GetOptions());
	m_pInputMap->SerialiseOptions(*AOptions::GetOptions());
	m_oInputListener.Connect(m_pInputInterface->GetInputEventEmitter(), this, OnInputEvent, 0);
	m_oDeviceListener.Connect(m_pInputInterface->GetDeviceChangeEmitter(), this, OnDeviceChange, 0);
	return true;
}

bool AInputHandler::OnUpdate(float deltaTime)
{
	m_pInputInterface->AcquireAll();
	m_pInputInterface->ProcessEvents(deltaTime);
	return TTask::OnUpdate(deltaTime);
}

void AInputHandler::SetController(TInputDeviceController* controller)
{
	ControllerChangeEvent event{m_pController, controller};
	m_pController = controller;
	m_oControllerEmitter.Throw(&event);
}

bool TSTDCALL AInputHandler::OnInputEvent(AInputHandler* handler, TInputInterface*, TInputInterface::InputEvent* event)
{
	TInputDevice* source = event->GetSource();
	if (!handler->m_pController && source->IsA(TInputDeviceController::m_sClass) &&
	    jpog::GetRootStateController().GetCurrentGameState().ProcessLostInput(event, handler->m_pInputMap.get()))
		return true;
	if (source == handler->m_pController || source->IsA(TInputDeviceMouse::m_sClass) ||
	    source->IsA(TInputDeviceKeyboard::m_sClass))
		AGUISystem::GetGUISystem()->NotifyInputEvent(event, handler->m_pInputMap.get());
	return true;
}

bool TSTDCALL AInputHandler::OnDeviceChange(AInputHandler* handler, TInputInterface*, TInputDeviceChangeEvent* event)
{
	TInputDevice* device = event->GetDevice();
	if (event->GetType() == TInputDeviceChangeEvent::DEVICE_LOST && device == handler->m_pController)
	{
		handler->SetController(nullptr);
		jpog::GetRootStateController().GetCurrentGameState().ProcessControllerLoss(device);
	}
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
