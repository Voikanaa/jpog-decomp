#include "toshi/inputdx/TInputDXDevice.h"

#include "common/layout.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <new>

namespace Toshi
{

namespace
{

constexpr BYTE kDown = 0x80; // in the state of a button or key

// --- Controller ---

// The doodads of DirectInput's buttons 0 to 15.
constexpr int kControllerButtons[] = {0x10009, 0x1000A, 0x1000B, 0x1000C, 0x1000E, 0x10010, 0x1000D, 0x1000F,
                                      0x10005, 0x10007, 0x10008, 0x10006, 0x10001, 0x10002, 0x10003, 0x10004};

// --- Keyboard ---

constexpr int kFirstKey = 0x20005; // DIK_ESCAPE; the keys up to DIK_DECIMAL follow in DirectInput's order
constexpr int kFirstOtherKey = kFirstKey + DIK_DECIMAL;

// The keys after that.
constexpr int kOtherKeys[] = {
    DIK_F11,       DIK_F12,   DIK_F13,          DIK_F14,       DIK_F15,         DIK_KANA,     DIK_CONVERT,
    DIK_NOCONVERT, DIK_YEN,   DIK_NUMPADEQUALS, DIK_PREVTRACK, DIK_AT,          DIK_COLON,    DIK_UNDERLINE,
    DIK_KANJI,     DIK_STOP,  DIK_AX,           DIK_UNLABELED, DIK_NUMPADENTER, DIK_RCONTROL, DIK_NUMPADCOMMA,
    DIK_DIVIDE,    DIK_SYSRQ, DIK_RMENU,        DIK_HOME,      DIK_PAUSE,       DIK_UP,       DIK_PRIOR,
    DIK_LEFT,      DIK_RIGHT, DIK_END,          DIK_DOWN,      DIK_NEXT,        DIK_INSERT,   DIK_DELETE,
    DIK_LWIN,      DIK_RWIN,  DIK_APPS,         DIK_POWER,     DIK_SLEEP};

constexpr int KEY_TAB = 0x20013;

bool IsKeyDown(const unsigned char* keys, int key)
{
	return (keys[key] & kDown) != 0;
}

// Drops all events waiting in the buffer.
HRESULT FlushBuffer(IDirectInputDevice8A* directDevice, DWORD count)
{
	return directDevice->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), nullptr, &count, 0);
}

} // namespace

TClass TInputDXDeviceController::m_sClass("TInputDXDeviceController", &TInputDeviceController::m_sClass, CreateObject,
                                          CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);
TClass TInputDXDeviceKeyboard::m_sClass("TInputDXDeviceKeyboard", &TInputDeviceKeyboard::m_sClass, CreateObject,
                                        CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);
TClass TInputDXDeviceMouse::m_sClass("TInputDXDeviceMouse", &TInputDeviceMouse::m_sClass, CreateObject,
                                     CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);

// Defined here and not in the class, as the original exports them.
const int TInputDXDeviceController::STICK_CENTRE = 0x8000;
const int TInputDXDeviceController::STICK_DEADZONE = 7500;
const int TInputDXDeviceController::STICK_SATURATE = 32000;
const int TInputDXDeviceController::STICK_RANGE = STICK_SATURATE - STICK_DEADZONE;
const int TInputDXDeviceKeyboard::sm_ciKeyboardBufferSize = 32;
const int TInputDXDeviceMouse::sm_ciMouseBufferSize = 32;

// --- TInputDXDeviceController ------------------------------------------------------------------

TInputDXDeviceController::TInputDXDeviceController()
    : m_oInstance(), m_oCaps(), m_pDirectDevice(nullptr), m_oState(), m_oPreviousState(), m_fLeftX(0.0f),
      m_fLeftY(0.0f), m_fRightX(0.0f), m_fRightY(0.0f), m_bHasState(false)
{
}

TInputDXDeviceController::~TInputDXDeviceController() = default;

TClass& TInputDXDeviceController::GetClass() const
{
	return m_sClass;
}

bool TInputDXDeviceController::Initialise()
{
	return true;
}

bool TInputDXDeviceController::Deinitialise()
{
	return true;
}

bool TInputDXDeviceController::Acquire()
{
	m_bHasState = false;
	const bool acquired = SUCCEEDED(m_pDirectDevice->Acquire());
	if (acquired != m_bIsAcquired)
	{
		TInputDeviceChangeEvent event(this, acquired ? TInputDeviceChangeEvent::DEVICE_FOUND
		                                             : TInputDeviceChangeEvent::DEVICE_LOST);
		GetInputInterface()->GetDeviceChangeEmitter()->Throw(&event);
	}
	m_bIsAcquired = acquired;
	return acquired;
}

bool TInputDXDeviceController::Unacquire()
{
	m_bIsAcquired = false;
	m_bHasState = false;
	return SUCCEEDED(m_pDirectDevice->Unacquire());
}

void TInputDXDeviceController::Release()
{
	if (m_pDirectDevice != nullptr)
	{
		m_pDirectDevice->Release();
		m_pDirectDevice = nullptr;
	}
}

void TInputDXDeviceController::Update(float)
{
	if (FAILED(m_pDirectDevice->Poll()))
		return;
	m_oPreviousState = m_oState;
	if (FAILED(m_pDirectDevice->GetDeviceState(sizeof(m_oState), &m_oState)))
		return;
	m_fLeftX = NormaliseStick(m_oState.lX);
	m_fLeftY = NormaliseStick(m_oState.lY);
	m_fRightX = NormaliseStick(m_oState.lZ);
	m_fRightY = NormaliseStick(m_oState.lRz);
	UpdateVirtualButtons();
	m_bHasState = true;
}

int TInputDXDeviceController::ProcessEvents(InputEmitter& emitter, float deltaTime)
{
	if (!m_bHasState)
		return 0;
	int thrown = ProcessRepeats(emitter, deltaTime);
	thrown += ProcessVirtualButtons(emitter, deltaTime);
	for (int button = 0; button < static_cast<int>(std::size(kControllerButtons)); ++button)
	{
		const bool isDown = (m_oState.rgbButtons[button] & kDown) != 0;
		const bool wasDown = (m_oPreviousState.rgbButtons[button] & kDown) != 0;
		if (isDown == wasDown)
			continue;
		TInputInterface::InputEvent event(this, TranslateDXButtonToDoodad(button),
		                                  isDown ? TInputInterface::EVENT_BUTTON_DOWN
		                                         : TInputInterface::EVENT_BUTTON_UP);
		emitter.Throw(&event);
		++thrown;
	}
	TInputInterface::InputEvent left(this, STICK_LEFT, TInputInterface::EVENT_AXIS_ABSOLUTE, m_fLeftX, m_fLeftY);
	emitter.Throw(&left);
	TInputInterface::InputEvent right(this, STICK_RIGHT, TInputInterface::EVENT_AXIS_ABSOLUTE, m_fRightX, m_fRightY);
	emitter.Throw(&right);
	return thrown + 2;
}

int TInputDXDeviceController::GetButtonCount()
{
	return 12;
}

int TInputDXDeviceController::GetAxisCount()
{
	return 2;
}

bool TInputDXDeviceController::IsDown(int doodad) const
{
	const int button = TranslateDoodadToDXButton(doodad);
	if (button < 0)
		return TInputDeviceController::IsDown(doodad);
	return (m_oState.rgbButtons[button] & kDown) != 0;
}

bool TInputDXDeviceController::WasDown(int doodad) const
{
	const int button = TranslateDoodadToDXButton(doodad);
	if (button < 0)
		return TInputDeviceController::WasDown(doodad);
	return (m_oPreviousState.rgbButtons[button] & kDown) != 0;
}

// Quirk `stick-saturate`: unlike NormaliseStick, the original subtracts STICK_SATURATE here, not STICK_CENTRE.
int TInputDXDeviceController::GetAxisInt(int doodad, int axis) const
{
	int position;
	if (doodad == STICK_LEFT && axis == 0)
		position = m_oState.lX;
	else if (doodad == STICK_LEFT && axis == 1)
		position = m_oState.lY;
	else if (doodad == STICK_RIGHT && axis == 0)
		position = m_oState.lZ;
	else if (doodad == STICK_RIGHT && axis == 1)
		position = m_oState.lRz;
	else
		return 0;
	position -= STICK_SATURATE;
	return position >= -STICK_DEADZONE && position <= STICK_DEADZONE ? 0 : position;
}

float TInputDXDeviceController::GetAxisFloat(int doodad, int axis) const
{
	return static_cast<float>(GetAxisInt(doodad, axis)) * (1.0f / STICK_SATURATE);
}

float TInputDXDeviceController::NormaliseStick(int position)
{
	position -= STICK_CENTRE;
	if (position < 0)
		position = std::clamp<int>(position, -STICK_SATURATE, -STICK_DEADZONE) + STICK_DEADZONE;
	else
		position = std::clamp<int>(position, STICK_DEADZONE, STICK_SATURATE) - STICK_DEADZONE;
	return static_cast<float>(position) * (1.0f / STICK_RANGE);
}

int TInputDXDeviceController::TranslateDXButtonToDoodad(int button) const
{
	return button >= 0 && button < static_cast<int>(std::size(kControllerButtons)) ? kControllerButtons[button] : 0;
}

int TInputDXDeviceController::TranslateDoodadToDXButton(int doodad) const
{
	const auto* found = std::find(std::begin(kControllerButtons), std::end(kControllerButtons), doodad);
	return found == std::end(kControllerButtons) ? -1 : static_cast<int>(found - std::begin(kControllerButtons));
}

const bool TInputDXDeviceController::BindToDIDevice(HWND__*, const DIDEVICEINSTANCEA* instance,
                                                    IDirectInputDevice8A* directDevice)
{
	Initialise();
	m_oInstance = *instance;
	m_pDirectDevice = directDevice;
	m_oCaps.dwSize = sizeof(m_oCaps);
	directDevice->GetCapabilities(&m_oCaps);
	if (m_pDirectDevice->SetDataFormat(&c_dfDIJoystick) != DI_OK)
		return false;
	m_pDirectDevice->EnumObjects(EnumerateObjectCallback, this, DIDFT_AXIS | DIDFT_BUTTON);
	m_bHasState = false;
	return true;
}

int TInputDXDeviceController::EnumerateObjectCallback(const DIDEVICEOBJECTINSTANCEA*, void*)
{
	return DIENUM_CONTINUE;
}

TObject* TInputDXDeviceController::CreateObject()
{
	return new TInputDXDeviceController();
}

TObject* TInputDXDeviceController::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) TInputDXDeviceController();
}

void TInputDXDeviceController::InitialiseStatic()
{
}

void TInputDXDeviceController::DeinitialiseStatic()
{
}

// --- TInputDXDeviceKeyboard --------------------------------------------------------------------

TInputDXDeviceKeyboard::TInputDXDeviceKeyboard()
    : m_iCurrentState(0), m_pState(nullptr), m_pPreviousState(nullptr), m_aStates(), m_bHasState(false), m_oInstance(),
      m_oCaps(), m_pDirectDevice(nullptr), m_bRefreshed(false)
{
}

TInputDXDeviceKeyboard::~TInputDXDeviceKeyboard()
{
	TInputDXDeviceKeyboard::Deinitialise();
}

TClass& TInputDXDeviceKeyboard::GetClass() const
{
	return m_sClass;
}

bool TInputDXDeviceKeyboard::Initialise()
{
	m_iCurrentState = 0;
	std::memset(m_aStates, 0, sizeof(m_aStates));
	m_pState = m_aStates[m_iCurrentState];
	m_pPreviousState = m_aStates[1 - m_iCurrentState];
	return true;
}

bool TInputDXDeviceKeyboard::Deinitialise()
{
	Release();
	return true;
}

bool TInputDXDeviceKeyboard::Acquire()
{
	m_bHasState = false;
	const HRESULT result = m_pDirectDevice->Acquire();
	m_bIsAcquired = SUCCEEDED(result);
	if (m_bIsAcquired && result != S_FALSE) // S_FALSE: it already was
		RefreshDirect();
	return m_bIsAcquired;
}

bool TInputDXDeviceKeyboard::Unacquire()
{
	m_bHasState = false;
	m_bIsAcquired = false;
	return SUCCEEDED(m_pDirectDevice->Unacquire());
}

void TInputDXDeviceKeyboard::Release()
{
	if (m_pDirectDevice != nullptr)
	{
		m_pDirectDevice->Release();
		m_pDirectDevice = nullptr;
	}
}

void TInputDXDeviceKeyboard::Update(float)
{
	if (m_bIsAcquired)
		m_bHasState = true;
}

bool TInputDXDeviceKeyboard::Flush()
{
	if (!m_bIsAcquired)
		return false;
	if (SUCCEEDED(FlushBuffer(m_pDirectDevice, INFINITE)))
		return true;
	m_bHasState = false;
	return false;
}

void TInputDXDeviceKeyboard::RefreshDirect()
{
	if (!m_bIsAcquired)
		return;
	std::memcpy(m_pPreviousState, m_pState, KEY_COUNT);
	if (FAILED(m_pDirectDevice->Poll()) || m_pDirectDevice->GetDeviceState(KEY_COUNT, m_pState) != DI_OK)
	{
		m_bHasState = false;
		return;
	}
	FlushBuffer(m_pDirectDevice, sm_ciKeyboardBufferSize);
	m_bRefreshed = true;
	m_bHasState = true;
}

int TInputDXDeviceKeyboard::ProcessEvents(InputEmitter& emitter, float deltaTime)
{
	if (!m_bHasState)
		return 0;
	if (m_bRefreshed)
	{
		for (int key = 0; key < KEY_COUNT; ++key)
		{
			if (m_pState[key] != m_pPreviousState[key])
				HandleKeyChange(emitter, key, m_pState[key]);
		}
		m_bRefreshed = false;
	}

	DIDEVICEOBJECTDATA changes[sm_ciKeyboardBufferSize] = {};
	DWORD count = sm_ciKeyboardBufferSize;
	if (FAILED(m_pDirectDevice->GetDeviceData(sizeof(changes[0]), changes, &count, 0)))
	{
		m_bHasState = false;
		Unacquire();
		Acquire();
		return 0;
	}
	int thrown = ProcessRepeats(emitter, deltaTime);
	thrown += ProcessVirtualButtons(emitter, deltaTime);
	for (DWORD i = 0; i < count; ++i)
	{
		if (HandleKeyChange(emitter, static_cast<int>(changes[i].dwOfs), static_cast<unsigned char>(changes[i].dwData)))
			++thrown;
	}
	UpdateVirtualButtons();
	return thrown;
}

bool TInputDXDeviceKeyboard::HandleKeyChange(InputEmitter& emitter, int key, unsigned char state)
{
	const int doodad = TranslateDXToDoodad(key);
	if (doodad == KEY_TAB && IsAltDown())
		return false;
	const bool isDown = (state & kDown) != 0;
	if (isDown)
		SetDown(key);
	else
		SetUp(key);
	TInputInterface::InputEvent event(this, doodad,
	                                  isDown ? TInputInterface::EVENT_BUTTON_DOWN : TInputInterface::EVENT_BUTTON_UP);
	emitter.Throw(&event);
	return true;
}

void TInputDXDeviceKeyboard::SetUp(int key)
{
	m_pState[key] = 0;
	m_pPreviousState[key] = kDown;
}

void TInputDXDeviceKeyboard::SetDown(int key)
{
	m_pState[key] = kDown;
	m_pPreviousState[key] = 0;
}

void TInputDXDeviceKeyboard::Clear(int key)
{
	m_pState[key] = 0;
}

void TInputDXDeviceKeyboard::ClearAll()
{
	std::memset(m_pState, 0, KEY_COUNT);
}

int TInputDXDeviceKeyboard::GetButtonCount()
{
	return 0;
}

bool TInputDXDeviceKeyboard::IsDown(int doodad) const
{
	if (!m_bHasState)
		return false;
	switch (doodad)
	{
	case KEY_SHIFT:
		return IsShiftDown();
	case KEY_CONTROL:
		return IsControlDown();
	case KEY_ALT:
		return IsAltDown();
	default:
		return IsKeyDown(m_pState, TranslateDoodadToDX(doodad));
	}
}

bool TInputDXDeviceKeyboard::WasDown(int doodad) const
{
	if (!m_bHasState)
		return false;
	switch (doodad)
	{
	case KEY_SHIFT:
		return IsKeyDown(m_pPreviousState, DIK_LSHIFT) && IsKeyDown(m_pPreviousState, DIK_RSHIFT);
	case KEY_CONTROL:
		return IsKeyDown(m_pPreviousState, DIK_LCONTROL) && IsKeyDown(m_pPreviousState, DIK_RCONTROL);
	case KEY_ALT:
		return IsKeyDown(m_pPreviousState, DIK_LMENU) && IsKeyDown(m_pPreviousState, DIK_RMENU);
	default:
		return IsKeyDown(m_pPreviousState, TranslateDoodadToDX(doodad));
	}
}

bool TInputDXDeviceKeyboard::IsShiftDown() const
{
	return IsKeyDown(m_pState, DIK_LSHIFT) || IsKeyDown(m_pState, DIK_RSHIFT);
}

bool TInputDXDeviceKeyboard::IsControlDown() const
{
	return IsKeyDown(m_pState, DIK_LCONTROL) || IsKeyDown(m_pState, DIK_RCONTROL);
}

bool TInputDXDeviceKeyboard::IsAltDown() const
{
	return IsKeyDown(m_pState, DIK_LMENU) || IsKeyDown(m_pState, DIK_RMENU);
}

unsigned short TInputDXDeviceKeyboard::TranslateDoodadToCharacter(int) const
{
	return 0;
}

int TInputDXDeviceKeyboard::TranslateDXToDoodad(int key)
{
	if (key >= DIK_ESCAPE && key <= DIK_DECIMAL)
		return kFirstKey + key - DIK_ESCAPE;
	const auto* found = std::find(std::begin(kOtherKeys), std::end(kOtherKeys), key);
	return found == std::end(kOtherKeys) ? 0 : kFirstOtherKey + static_cast<int>(found - std::begin(kOtherKeys));
}

int TInputDXDeviceKeyboard::TranslateDoodadToDX(int doodad)
{
	if (doodad < kFirstKey || doodad >= kFirstOtherKey + static_cast<int>(std::size(kOtherKeys)))
		return 0;
	return doodad < kFirstOtherKey ? DIK_ESCAPE + doodad - kFirstKey : kOtherKeys[doodad - kFirstOtherKey];
}

TLString TInputDXDeviceKeyboard::GetLocalisedKeyName(int doodad) const
{
	if (doodad < DOODAD_FIRST || doodad >= DOODAD_FIRST + DOODAD_COUNT)
		return TLString();
	return m_aKeyNames[doodad - DOODAD_FIRST];
}

const bool TInputDXDeviceKeyboard::BindToDIDevice(HWND__* window, const DIDEVICEINSTANCEA* instance,
                                                  IDirectInputDevice8A* directDevice)
{
	Initialise();
	Release();
	m_oInstance = *instance;
	m_pDirectDevice = directDevice;
	m_oCaps.dwSize = sizeof(m_oCaps);
	directDevice->GetCapabilities(&m_oCaps);
	if (m_pDirectDevice->SetDataFormat(&c_dfDIKeyboard) != DI_OK)
		return false;
	if (window != nullptr &&
	    m_pDirectDevice->SetCooperativeLevel(window, DISCL_NONEXCLUSIVE | DISCL_FOREGROUND) != DI_OK)
		return false;
	m_bHasState = false;
	m_pDirectDevice->EnumObjects(EnumObjectCallback, this, DIDFT_BUTTON);
	return true;
}

int TInputDXDeviceKeyboard::EnumObjectCallback(const DIDEVICEOBJECTINSTANCEA* object, void* keyboard)
{
	const int doodad = TranslateDXToDoodad(static_cast<int>(object->dwOfs));
	if (doodad >= DOODAD_FIRST && doodad < DOODAD_FIRST + DOODAD_COUNT)
	{
		static_cast<TInputDXDeviceKeyboard*>(keyboard)->m_aKeyNames[doodad - DOODAD_FIRST] =
		    TSystem::GetLocale()->GetTemporary(TWString(object->tszName));
	}
	return DIENUM_CONTINUE;
}

TObject* TInputDXDeviceKeyboard::CreateObject()
{
	return new TInputDXDeviceKeyboard();
}

TObject* TInputDXDeviceKeyboard::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) TInputDXDeviceKeyboard();
}

void TInputDXDeviceKeyboard::InitialiseStatic()
{
}

void TInputDXDeviceKeyboard::DeinitialiseStatic()
{
}

// --- TInputDXDeviceMouse -----------------------------------------------------------------------

TInputDXDeviceMouse::TInputDXDeviceMouse()
    : m_bSwapButtons(false), m_uiButtons(0), m_uiPreviousButtons(0), m_iX(0), m_iY(0), m_iWheel(0), m_iDeltaX(0),
      m_iDeltaY(0), m_iDeltaWheel(0), m_aiUnknown60(), m_iWheelStep(0), m_oInstance(), m_oCaps(),
      m_pDirectDevice(nullptr)
{
}

TInputDXDeviceMouse::~TInputDXDeviceMouse()
{
	TInputDXDeviceMouse::Deinitialise();
}

TClass& TInputDXDeviceMouse::GetClass() const
{
	return m_sClass;
}

JPOG_NO_SANITIZE_POINTER_VALUE bool TInputDXDeviceMouse::Initialise()
{
	m_bSwapButtons = false;
	m_uiButtons = 0;
	m_uiPreviousButtons = 0;
	m_iX = 0;
	m_iY = 0;
	m_iWheel = 0;
	m_iDeltaX = 0;
	m_iDeltaY = 0;
	m_iDeltaWheel = 0;
	std::fill_n(m_aiUnknown60, 5, 0);
	m_aiUnknown60[5] = -1;
	m_aiUnknown60[6] = -1;

	DIPROPDWORD property = {};
	property.diph.dwSize = sizeof(property);
	property.diph.dwHeaderSize = sizeof(property.diph);
	property.diph.dwObj = DIMOFS_Z;
	property.diph.dwHow = DIPH_BYOFFSET;
	const bool hasWheel = m_pDirectDevice->GetProperty(DIPROP_GRANULARITY, &property.diph) == DI_OK;
	m_iWheelStep = hasWheel ? static_cast<int>(property.dwData) : 0;
	return true;
}

bool TInputDXDeviceMouse::Deinitialise()
{
	Release();
	return true;
}

bool TInputDXDeviceMouse::Acquire()
{
	const HRESULT result = m_pDirectDevice->Acquire();
	m_bIsAcquired = SUCCEEDED(result);
	if (m_bIsAcquired && result != S_FALSE) // S_FALSE: it already was
		RefreshDirect();
	return m_bIsAcquired;
}

bool TInputDXDeviceMouse::Unacquire()
{
	m_bIsAcquired = false;
	return SUCCEEDED(m_pDirectDevice->Unacquire());
}

void TInputDXDeviceMouse::Release()
{
	if (m_pDirectDevice != nullptr)
	{
		m_pDirectDevice->Release();
		m_pDirectDevice = nullptr;
	}
}

bool TInputDXDeviceMouse::Flush()
{
	return m_bIsAcquired && SUCCEEDED(FlushBuffer(m_pDirectDevice, INFINITE));
}

void TInputDXDeviceMouse::RefreshDirect()
{
	if (!m_bIsAcquired)
		return;
	m_uiButtons = 0;
	m_uiPreviousButtons = 0;
	DIMOUSESTATE state = {};
	if (FAILED(m_pDirectDevice->Poll()) || FAILED(m_pDirectDevice->GetDeviceState(sizeof(state), &state)))
		return;
	// A bug of the original: these are the bytes of the horizontal movement, not the buttons. All
	// three seem to be down if the mouse was moving left.
	BYTE buttons[3];
	std::memcpy(buttons, &state.lX, sizeof(buttons));
	if ((buttons[0] & kDown) != 0)
		m_uiButtons |= m_bSwapButtons ? 2 : 1;
	if ((buttons[1] & kDown) != 0)
		m_uiButtons |= m_bSwapButtons ? 1 : 2;
	if ((buttons[2] & kDown) != 0)
		m_uiButtons |= 4;
}

void TInputDXDeviceMouse::Update(float)
{
	if (!m_bIsAcquired)
		return;
	m_iDeltaX = 0;
	m_iDeltaY = 0;
	m_iDeltaWheel = 0;
	DIMOUSESTATE state;
	if (FAILED(m_pDirectDevice->Poll()) || FAILED(m_pDirectDevice->GetDeviceState(sizeof(state), &state)))
		return;
	m_iDeltaX = state.lX;
	m_iDeltaY = state.lY;
	m_iDeltaWheel = state.lZ;
	m_iX += state.lX;
	m_iY += state.lY;
	m_iWheel += state.lZ;
}

int TInputDXDeviceMouse::ProcessEvents(InputEmitter& emitter, float deltaTime)
{
	const auto throwButton = [&](int doodad, TInputInterface::EventType type)
	{
		TInputInterface::InputEvent event(this, doodad, type);
		emitter.Throw(&event);
	};

	m_uiPreviousButtons = m_uiButtons;
	int thrown = ProcessRepeats(emitter, deltaTime);

	DIDEVICEOBJECTDATA changes[sm_ciMouseBufferSize] = {};
	DWORD count = sm_ciMouseBufferSize;
	if (m_pDirectDevice->GetDeviceData(sizeof(changes[0]), changes, &count, 0) == DIERR_INPUTLOST)
	{
		Unacquire();
		Acquire();
		if (m_pDirectDevice->GetDeviceData(sizeof(changes[0]), changes, &count, 0) != DI_OK)
			return 0;
	}
	for (DWORD i = 0; i < count; ++i)
	{
		int button;
		if (changes[i].dwOfs == DIMOFS_BUTTON0)
			button = m_bSwapButtons ? 1 : 0;
		else if (changes[i].dwOfs == DIMOFS_BUTTON1)
			button = m_bSwapButtons ? 0 : 1;
		else if (changes[i].dwOfs == DIMOFS_BUTTON2)
			button = 2;
		else
			continue;
		const bool isDown = (changes[i].dwData & kDown) != 0;
		throwButton(BUTTON_1 + button, isDown ? TInputInterface::EVENT_BUTTON_DOWN : TInputInterface::EVENT_BUTTON_UP);
		++thrown;
		if (isDown)
			m_uiButtons |= 1u << button;
		else
			m_uiButtons &= ~(1u << button);
	}

	if (m_iDeltaX != 0 || m_iDeltaY != 0)
	{
		TInputInterface::InputEvent event(this, CURSOR, TInputInterface::EVENT_AXIS_RELATIVE, m_iDeltaX, m_iDeltaY);
		emitter.Throw(&event);
		++thrown;
	}
	if (m_iDeltaWheel != 0)
	{
		TInputInterface::InputEvent event(this, WHEEL, TInputInterface::EVENT_AXIS_RELATIVE, 0.0f,
		                                  static_cast<float>(m_iDeltaWheel) * (1.0f / WHEEL_DELTA));
		emitter.Throw(&event);
		++thrown;
		// The original divides by zero if the mouse doesn't tell its step.
		const int notches = m_iWheelStep != 0 ? m_iDeltaWheel / m_iWheelStep : 0;
		if (notches != 0)
		{
			const int doodad = notches > 0 ? WHEEL_UP : WHEEL_DOWN;
			const int turns = notches > 0 ? notches : -notches;
			throwButton(doodad, TInputInterface::EVENT_BUTTON_DOWN);
			for (int i = 1; i < turns; ++i)
				throwButton(doodad, TInputInterface::EVENT_BUTTON_REPEAT);
			throwButton(doodad, TInputInterface::EVENT_BUTTON_UP);
			thrown += turns + 1;
		}
	}
	return thrown;
}

int TInputDXDeviceMouse::GetButtonCount()
{
	return static_cast<int>(m_oCaps.dwButtons);
}

int TInputDXDeviceMouse::GetAxisCount()
{
	return static_cast<int>(m_oCaps.dwAxes);
}

bool TInputDXDeviceMouse::IsDown(int doodad) const
{
	return doodad >= BUTTON_1 && doodad < BUTTON_1 + BUTTON_COUNT && (m_uiButtons >> (doodad - BUTTON_1) & 1) != 0;
}

bool TInputDXDeviceMouse::WasDown(int doodad) const
{
	return doodad >= BUTTON_1 && doodad < BUTTON_1 + BUTTON_COUNT &&
	       (m_uiPreviousButtons >> (doodad - BUTTON_1) & 1) != 0;
}

int TInputDXDeviceMouse::GetAxisInt(int doodad, int axis) const
{
	if (doodad != CURSOR)
		return 0;
	return axis == 0 ? m_iDeltaX : axis == 1 ? m_iDeltaY : 0;
}

float TInputDXDeviceMouse::GetAxisFloat(int doodad, int axis) const
{
	return static_cast<float>(TInputDXDeviceMouse::GetAxisInt(doodad, axis));
}

JPOG_NO_SANITIZE_POINTER_VALUE const bool TInputDXDeviceMouse::BindToDIDevice(HWND__* window,
                                                                              const DIDEVICEINSTANCEA* instance,
                                                                              IDirectInputDevice8A* directDevice)
{
	Release();
	m_oInstance = *instance;
	m_pDirectDevice = directDevice;
	m_oCaps.dwSize = sizeof(m_oCaps);
	directDevice->GetCapabilities(&m_oCaps);
	if (m_pDirectDevice->SetDataFormat(&c_dfDIMouse) != DI_OK)
		return false;
	if (window != nullptr)
		m_pDirectDevice->SetCooperativeLevel(window, DISCL_EXCLUSIVE | DISCL_FOREGROUND);
	DIPROPDWORD property = {};
	property.diph.dwSize = sizeof(property);
	property.diph.dwHeaderSize = sizeof(property.diph);
	property.diph.dwHow = DIPH_DEVICE;
	property.dwData = DIPROPAXISMODE_REL;
	return m_pDirectDevice->SetProperty(DIPROP_AXISMODE, &property.diph) == DI_OK;
}

TObject* TInputDXDeviceMouse::CreateObject()
{
	return new TInputDXDeviceMouse();
}

TObject* TInputDXDeviceMouse::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) TInputDXDeviceMouse();
}

void TInputDXDeviceMouse::InitialiseStatic()
{
}

void TInputDXDeviceMouse::DeinitialiseStatic()
{
}

} // namespace Toshi
