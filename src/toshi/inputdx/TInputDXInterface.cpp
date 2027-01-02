#include "toshi/inputdx/TInputDXInterface.h"

#include "toshi/inputdx/TInputDXDevice.h"

#include <new>

namespace Toshi
{

namespace
{

// The number of events DirectInput keeps between two updates.
JPOG_NO_SANITIZE_POINTER_VALUE HRESULT SetBufferSize(IDirectInputDevice8A* device, int size)
{
	DIPROPDWORD property = {};
	property.diph.dwSize = sizeof(property);
	property.diph.dwHeaderSize = sizeof(property.diph);
	property.diph.dwHow = DIPH_DEVICE;
	property.dwData = static_cast<DWORD>(size);
	return device->SetProperty(DIPROP_BUFFERSIZE, &property.diph);
}

TInputDXDeviceMouse* FindMouse(TNodeList<TInputDevice>& devices)
{
	for (TInputDevice* device = devices.Begin(); device != devices.End(); device = device->Next())
	{
		if (device->IsA(TInputDXDeviceMouse::m_sClass))
			return static_cast<TInputDXDeviceMouse*>(device);
	}
	return nullptr;
}

} // namespace

TClass TInputDXInterface::m_sClass("TInputDXInterface", &TInputInterface::m_sClass, CreateObject, CreateObjectInPlace,
                                   InitialiseStatic, DeinitialiseStatic, 0x10000);
TInputDXInterface* TInputDXInterface::ms_pTheInterface = nullptr;

TInputDXInterface::TInputDXInterface() : m_pDirectInput(nullptr), m_hMainWindow(nullptr)
{
	ms_pTheInterface = nullptr;
}

TInputDXInterface::~TInputDXInterface()
{
	TInputDXInterface::Deinitialise();
}

TClass& TInputDXInterface::GetClass() const
{
	return m_sClass;
}

bool TInputDXInterface::Initialise()
{
	if (FAILED(DirectInput8Create(GetModuleHandleA(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8A,
	                              reinterpret_cast<void**>(&m_pDirectInput), nullptr)))
		return false;
	m_hMainWindow = FindWindowA("TRenderD3DInterface", nullptr);
	if (m_pDirectInput->EnumDevices(DI8DEVCLASS_ALL, EnumerateDeviceCallback, this, DIEDFL_ATTACHEDONLY) != DI_OK)
	{
		Deinitialise();
		return false;
	}
	ms_pTheInterface = this;
	return true;
}

bool TInputDXInterface::Deinitialise()
{
	TInputInterface::Deinitialise();
	if (m_pDirectInput != nullptr)
	{
		m_pDirectInput->Release();
		m_pDirectInput = nullptr;
	}
	ms_pTheInterface = nullptr;
	return true;
}

void TInputDXInterface::RefreshDirect()
{
}

// Adds the device if it is a mouse or a keyboard.
int TInputDXInterface::EnumerateDeviceCallback(const DIDEVICEINSTANCEA* instance, void* input)
{
	auto* self = static_cast<TInputDXInterface*>(input);
	HWND__* window = self->m_hMainWindow;
	IDirectInputDevice8A* directDevice = nullptr;
	const BYTE type = GET_DIDEVICE_TYPE(instance->dwDevType);

	// The system mouse stands for all mice. If one that is not a HID comes first, the next one's
	// description replaces it.
	if (type == DI8DEVTYPE_MOUSE)
	{
		TInputDXDeviceMouse* mouse = FindMouse(self->GetDevices());
		if (self->m_pDirectInput->CreateDevice(GUID_SysMouse, &directDevice, nullptr) != DI_OK)
			return DIENUM_CONTINUE;
		const bool isNew = mouse == nullptr;
		if (isNew)
		{
			mouse = new TInputDXDeviceMouse();
		}
		else if ((mouse->m_oInstance.dwDevType & DIDEVTYPE_HID) != 0)
		{
			directDevice->Release();
			return DIENUM_CONTINUE;
		}
		if (!mouse->BindToDIDevice(window, instance, directDevice))
		{
			if (!isNew)
				self->RemoveDevice(mouse);
			delete mouse;
			return DIENUM_CONTINUE;
		}
		if (FAILED(SetBufferSize(directDevice, TInputDXDeviceMouse::sm_ciMouseBufferSize)))
			return DIENUM_STOP;
		if (isNew)
		{
			mouse->Initialise();
			mouse->Acquire();
			self->AddDevice(mouse);
		}
	}
	else if (type == DI8DEVTYPE_KEYBOARD)
	{
		if (self->m_pDirectInput->CreateDevice(instance->guidInstance, &directDevice, nullptr) != DI_OK)
			return DIENUM_CONTINUE;
		auto* keyboard = new TInputDXDeviceKeyboard();
		if (!keyboard->BindToDIDevice(window, instance, directDevice))
		{
			delete keyboard;
			return DIENUM_CONTINUE;
		}
		if (FAILED(SetBufferSize(directDevice, TInputDXDeviceKeyboard::sm_ciKeyboardBufferSize)))
			return DIENUM_STOP;
		const DWORD level = self->GetExclusiveMode() ? DISCL_EXCLUSIVE | DISCL_FOREGROUND | DISCL_NOWINKEY
		                                             : DISCL_NONEXCLUSIVE | DISCL_BACKGROUND;
		if (directDevice->SetCooperativeLevel(window, level) != DI_OK)
		{
			delete keyboard;
			return DIENUM_CONTINUE;
		}
		keyboard->Initialise();
		keyboard->Acquire();
		self->AddDevice(keyboard);
	}
	return DIENUM_CONTINUE;
}

IDirectInput8A* TInputDXInterface::GetDirectInput() const
{
	return m_pDirectInput;
}

HWND__* TInputDXInterface::GetMainWindow() const
{
	return m_hMainWindow;
}

void TInputDXInterface::SetMainWindow(HWND__* window)
{
	m_hMainWindow = window;
}

TInputDXInterface* TInputDXInterface::GetInterface()
{
	return ms_pTheInterface;
}

TObject* TInputDXInterface::CreateObject()
{
	return new TInputDXInterface();
}

TObject* TInputDXInterface::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) TInputDXInterface();
}

void TInputDXInterface::InitialiseStatic()
{
}

void TInputDXInterface::DeinitialiseStatic()
{
}

} // namespace Toshi
