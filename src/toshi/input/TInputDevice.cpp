#include "toshi/input/TInputDevice.h"

#include <utility>

namespace Toshi
{

TClass TInputDevice::m_sClass("TInputDevice", &TObject::m_sClass, CreateObject, CreateObjectInPlace, InitialiseStatic,
                              DeinitialiseStatic, 0x10000);
TClass TInputDeviceController::m_sClass("TInputDeviceController", &TInputDevice::m_sClass, CreateObject,
                                        CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);
TClass TInputDeviceKeyboard::m_sClass("TInputDeviceKeyboard", &TInputDevice::m_sClass, CreateObject,
                                      CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);
TClass TInputDeviceMouse::m_sClass("TInputDeviceMouse", &TInputDevice::m_sClass, CreateObject, CreateObjectInPlace,
                                   InitialiseStatic, DeinitialiseStatic, 0x10000);

TInputDevice::TInputDevice()
    : m_iUnknown10(0), m_oRepeats(4, 0), m_oLatches(4, 0), m_bUnknown34(false), m_bIsAcquired(false),
      m_pInputInterface(nullptr)
{
}

TInputDevice::~TInputDevice() = default;

TClass& TInputDevice::GetClass() const
{
	return m_sClass;
}

bool TInputDevice::Flush()
{
	return true;
}

bool TInputDevice::StartRepeat(int doodad, float delay, float interval)
{
	for (int i = 0; i < m_oRepeats.GetNumElements(); ++i)
	{
		if (m_oRepeats[i].m_iDoodad == doodad)
		{
			m_oRepeats[i].m_fInterval = interval;
			return true;
		}
	}
	m_oRepeats.Push({doodad, delay, interval});
	return true;
}

void TInputDevice::StopRepeat(int doodad)
{
	for (int i = 0; i < m_oRepeats.GetNumElements(); ++i)
	{
		if (m_oRepeats[i].m_iDoodad == doodad)
		{
			m_oRepeats.RemoveUnordered(i);
			return;
		}
	}
}

void TInputDevice::StopAllRepeats()
{
	m_oRepeats.Resize(0);
}

int TInputDevice::ProcessRepeats(InputEmitter& emitter, float deltaTime)
{
	int thrown = 0;
	for (int i = 0; i < m_oRepeats.GetNumElements();)
	{
		RepeatInfo& repeat = m_oRepeats[i];
		if (!IsDown(repeat.m_iDoodad))
		{
			m_oRepeats.RemoveUnordered(i);
			continue;
		}
		const float timeLeft = repeat.m_fTimeLeft - deltaTime;
		if (timeLeft <= 0.0f)
		{
			repeat.m_fTimeLeft = repeat.m_fInterval;
			ThrowRepeatEvent(emitter, &repeat, deltaTime);
			++thrown;
		}
		else
			repeat.m_fTimeLeft = timeLeft;
		++i;
	}
	return thrown;
}

void TInputDevice::ThrowRepeatEvent(InputEmitter& emitter, RepeatInfo* repeat, float)
{
	TInputInterface::InputEvent event(this, repeat->m_iDoodad, TInputInterface::EVENT_BUTTON_REPEAT);
	emitter.Throw(&event);
}

bool TInputDevice::IsForceFeedbackDevice()
{
	return false;
}

bool TInputDevice::IsAcquired() const
{
	return m_bIsAcquired;
}

TInputInterface* TInputDevice::GetInputInterface()
{
	return m_pInputInterface;
}

void TInputDevice::SetInputInterface(TInputInterface* input)
{
	m_pInputInterface = input;
}

bool TInputDevice::Latch(int doodad)
{
	if (!IsLatched(doodad))
		m_oLatches.Push(doodad);
	return true;
}

void TInputDevice::Unlatch(int doodad)
{
	for (int i = 0; i < m_oLatches.GetNumElements(); ++i)
	{
		if (m_oLatches[i] == doodad)
		{
			m_oLatches.RemoveUnordered(i);
			return;
		}
	}
}

void TInputDevice::UnlatchAll(int)
{
	m_oLatches.Resize(0);
}

bool TInputDevice::IsLatched(int doodad)
{
	for (int i = 0; i < m_oLatches.GetNumElements(); ++i)
	{
		if (m_oLatches[i] == doodad)
			return true;
	}
	return false;
}

// The class is abstract.
TObject* TSTDCALL TInputDevice::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL TInputDevice::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TSTDCALL TInputDevice::InitialiseStatic()
{
}

void TSTDCALL TInputDevice::DeinitialiseStatic()
{
}
// ---------------------------------------------------------------------------------------------
// TInputDeviceController
// ---------------------------------------------------------------------------------------------

namespace
{

// A stick must go further to press its button than to release it.
bool IsStickButtonDown(bool wasDown, float magnitude)
{
	return wasDown ? magnitude >= 0.5f : magnitude > 0.75f;
}

} // namespace

TInputDeviceController::TInputDeviceController()
    : m_pStickButtons(new bool[STICK_BUTTON_COUNT]()), m_pPreviousStickButtons(new bool[STICK_BUTTON_COUNT]())
{
}

TInputDeviceController::~TInputDeviceController()
{
	delete[] m_pStickButtons;
	delete[] m_pPreviousStickButtons;
}

TClass& TInputDeviceController::GetClass() const
{
	return m_sClass;
}

bool TInputDeviceController::GetDoodadProperties(int doodad, DoodadProperties& properties) const
{
	if (doodad < 0x10000 || doodad > STICK_DPAD)
		return false;
	const bool stick = doodad >= STICK_LEFT;
	properties.m_iAxisCount = stick ? 2 : 0;
	properties.m_bAbsoluteAxis = stick;
	return true;
}

bool TInputDeviceController::IsDown(int doodad) const
{
	const int button = doodad - STICK_BUTTON_FIRST;
	return button >= 0 && button < STICK_BUTTON_COUNT && m_pStickButtons[button];
}

bool TInputDeviceController::WasDown(int doodad) const
{
	const int button = doodad - STICK_BUTTON_FIRST;
	return button >= 0 && button < STICK_BUTTON_COUNT && m_pPreviousStickButtons[button];
}

void TInputDeviceController::SetVibration(VIBRATION_ACTUATOR, float)
{
}

void TInputDeviceController::UpdateVirtualButtons()
{
	std::swap(m_pStickButtons, m_pPreviousStickButtons);
	const float leftX = GetAxisFloat(STICK_LEFT, 0);
	const float leftY = GetAxisFloat(STICK_LEFT, 1);
	const float rightX = GetAxisFloat(STICK_RIGHT, 0);
	const float rightY = GetAxisFloat(STICK_RIGHT, 1);
	const float magnitudes[STICK_BUTTON_COUNT] = {-leftY, leftX, leftY, -leftX, -rightY, rightX, rightY, -rightX};
	for (int i = 0; i < STICK_BUTTON_COUNT; ++i)
		m_pStickButtons[i] = IsStickButtonDown(m_pPreviousStickButtons[i], magnitudes[i]);

	m_fPreviousPadX = m_fPadX;
	m_fPreviousPadY = m_fPadY;
	m_fPadX = IsDown(DPAD_LEFT) ? -1.0f : IsDown(DPAD_RIGHT) ? 1.0f : 0.0f;
	m_fPadY = IsDown(DPAD_UP) ? -1.0f : IsDown(DPAD_DOWN) ? 1.0f : 0.0f;
}

int TInputDeviceController::ProcessVirtualButtons(InputEmitter& emitter, float)
{
	int thrown = 0;
	for (int i = 0; i < STICK_BUTTON_COUNT; ++i)
	{
		if (m_pStickButtons[i] == m_pPreviousStickButtons[i])
			continue;
		TInputInterface::InputEvent event(this, STICK_BUTTON_FIRST + i,
		                                  m_pStickButtons[i] ? TInputInterface::EVENT_BUTTON_DOWN
		                                                     : TInputInterface::EVENT_BUTTON_UP);
		emitter.Throw(&event);
		++thrown;
	}
	TInputInterface::InputEvent event(this, STICK_DPAD, TInputInterface::EVENT_AXIS_ABSOLUTE, m_fPadX, m_fPadY);
	emitter.Throw(&event);
	return thrown + 1;
}

// The class is abstract.
TObject* TSTDCALL TInputDeviceController::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL TInputDeviceController::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TSTDCALL TInputDeviceController::InitialiseStatic()
{
}

void TSTDCALL TInputDeviceController::DeinitialiseStatic()
{
}
// ---------------------------------------------------------------------------------------------
// TInputDeviceKeyboard
// ---------------------------------------------------------------------------------------------

TInputDeviceKeyboard::TInputDeviceKeyboard() = default;

TInputDeviceKeyboard::~TInputDeviceKeyboard() = default;

TClass& TInputDeviceKeyboard::GetClass() const
{
	return m_sClass;
}

int TInputDeviceKeyboard::GetAxisCount()
{
	return 0;
}

bool TInputDeviceKeyboard::GetDoodadProperties(int doodad, DoodadProperties& properties) const
{
	if (doodad < 0x20000 || doodad >= 0x20080)
		return false;
	properties.m_iAxisCount = 0;
	properties.m_bAbsoluteAxis = false;
	return true;
}

int TInputDeviceKeyboard::GetAxisInt(int, int) const
{
	return 0;
}

float TInputDeviceKeyboard::GetAxisFloat(int, int) const
{
	return 0.0f;
}

void TInputDeviceKeyboard::SetVirtStickDoodads(int set, int up, int down, int left, int right)
{
	m_aStickKeys[set] = {up, down, left, right};
}

void TInputDeviceKeyboard::GetVirtStickDoodads(int set, int& up, int& down, int& left, int& right)
{
	const StickKeys& keys = m_aStickKeys[set];
	up = keys.m_iUp;
	down = keys.m_iDown;
	left = keys.m_iLeft;
	right = keys.m_iRight;
}

void TInputDeviceKeyboard::UpdateVirtualButtons()
{
	m_fPreviousStickX = m_fStickX;
	m_fPreviousStickY = m_fStickY;
	m_fStickX = 0.0f;
	m_fStickY = 0.0f;
	// Down wins over up and right over left; the second set wins over the first.
	for (const StickKeys& keys : m_aStickKeys)
	{
		if (keys.m_iUp > 0 && IsDown(keys.m_iUp))
			m_fStickY = -1.0f;
		if (keys.m_iDown > 0 && IsDown(keys.m_iDown))
			m_fStickY = 1.0f;
		if (keys.m_iLeft > 0 && IsDown(keys.m_iLeft))
			m_fStickX = -1.0f;
		if (keys.m_iRight > 0 && IsDown(keys.m_iRight))
			m_fStickX = 1.0f;
	}
}

// Throws the stick, and Shift, Control and Alt for either of their two keys.
int TInputDeviceKeyboard::ProcessVirtualButtons(InputEmitter& emitter, float)
{
	constexpr struct
	{
		int iEither;
		int iLeft;
		int iRight;
	} kModifiers[] = {
	    {KEY_SHIFT, KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT},
	    {KEY_CONTROL, KEY_LEFT_CONTROL, KEY_RIGHT_CONTROL},
	    {KEY_ALT, KEY_LEFT_ALT, KEY_RIGHT_ALT},
	};

	TInputInterface::InputEvent stick(this, VIRTUAL_STICK, TInputInterface::EVENT_AXIS_ABSOLUTE, m_fStickX, m_fStickY);
	emitter.Throw(&stick);
	int thrown = 1;
	for (const auto& modifier : kModifiers)
	{
		const bool wasDown = WasDown(modifier.iLeft) || WasDown(modifier.iRight);
		const bool isDown = IsDown(modifier.iLeft) || IsDown(modifier.iRight);
		if (wasDown == isDown)
			continue;
		TInputInterface::InputEvent event(
		    this, modifier.iEither, isDown ? TInputInterface::EVENT_BUTTON_DOWN : TInputInterface::EVENT_BUTTON_UP);
		emitter.Throw(&event);
		++thrown;
	}
	return thrown;
}

// The class is abstract.
TObject* TSTDCALL TInputDeviceKeyboard::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL TInputDeviceKeyboard::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TSTDCALL TInputDeviceKeyboard::InitialiseStatic()
{
}

void TSTDCALL TInputDeviceKeyboard::DeinitialiseStatic()
{
}
// ---------------------------------------------------------------------------------------------
// TInputDeviceMouse
// ---------------------------------------------------------------------------------------------

TInputDeviceMouse::TInputDeviceMouse() = default;

TInputDeviceMouse::~TInputDeviceMouse() = default;

TClass& TInputDeviceMouse::GetClass() const
{
	return m_sClass;
}

bool TInputDeviceMouse::GetDoodadProperties(int doodad, DoodadProperties& properties) const
{
	if (doodad < 0x30000 || doodad > WHEEL)
		return false;
	properties.m_iAxisCount = doodad == CURSOR ? 2 : doodad == WHEEL ? 1 : 0;
	properties.m_bAbsoluteAxis = false;
	return true;
}

// The class is abstract.
TObject* TSTDCALL TInputDeviceMouse::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL TInputDeviceMouse::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TSTDCALL TInputDeviceMouse::InitialiseStatic()
{
}

void TSTDCALL TInputDeviceMouse::DeinitialiseStatic()
{
}
// ---------------------------------------------------------------------------------------------
// TInputDeviceChangeEvent
// ---------------------------------------------------------------------------------------------

TInputDeviceChangeEvent::TInputDeviceChangeEvent(TInputDevice* device, Type type) : m_pDevice(device), m_eType(type)
{
}

TInputDeviceChangeEvent& TInputDeviceChangeEvent::operator=(const TInputDeviceChangeEvent& other) = default;

TInputDevice* TInputDeviceChangeEvent::GetDevice() const
{
	return m_pDevice;
}

TInputDeviceChangeEvent::Type TInputDeviceChangeEvent::GetType() const
{
	return m_eType;
}

} // namespace Toshi
