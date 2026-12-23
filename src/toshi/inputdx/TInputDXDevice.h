#pragma once

#include "toshi/input/TInputDevice.h"
#include "toshi/inputdx/TInputDXInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"

// The devices of TInputDXInterface.dll. DirectInput calls their methods "device", so here that is
// the "direct device". Member names are ours.
namespace Toshi
{

class TInputDXDeviceController : public TInputDeviceController
{
public:
	TInputDXDeviceController();
	~TInputDXDeviceController() override;

	TClass& GetClass() const override;
	// Tells the interface's listeners when the controller is found or lost.
	bool Acquire() override;
	bool Unacquire() override;
	void Release() override;
	void Update(float deltaTime) override;
	int ProcessEvents(InputEmitter& emitter, float deltaTime) override;
	int GetButtonCount() override;
	int GetAxisCount() override;
	bool IsDown(int doodad) const override;
	int GetAxisInt(int doodad, int axis) const override;
	float GetAxisFloat(int doodad, int axis) const override;
	bool WasDown(int doodad) const override;
	virtual bool Initialise();
	virtual bool Deinitialise();

	// Takes over the reference to the direct device.
	const bool BindToDIDevice(HWND__* window, const DIDEVICEINSTANCEA* instance, IDirectInputDevice8A* directDevice);
	int TranslateDXButtonToDoodad(int button) const; // 0 if there is none
	int TranslateDoodadToDXButton(int doodad) const; // -1 if there is none

	static TClass m_sClass;

private:
	static const int STICK_CENTRE;
	static const int STICK_DEADZONE;
	static const int STICK_SATURATE;
	static const int STICK_RANGE;

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static int TSTDCALL EnumerateObjectCallback(const DIDEVICEOBJECTINSTANCEA* object, void* controller);
	// -1 to 1, and 0 near the centre.
	static float TSTDCALL NormaliseStick(int position);

	DIDEVICEINSTANCEA m_oInstance;
	DIDEVCAPS m_oCaps;
	IDirectInputDevice8A* m_pDirectDevice;
	DIJOYSTATE m_oState;
	DIJOYSTATE m_oPreviousState;
	float m_fLeftX;
	float m_fLeftY;
	float m_fRightX;
	float m_fRightY;
	bool m_bHasState;
};

JPOG_ASSERT_SIZE(TInputDXDeviceController, 0x37C);

class TInputDXDeviceKeyboard : public TInputDeviceKeyboard
{
	friend class TInputDXInterface;

public:
	TInputDXDeviceKeyboard();
	~TInputDXDeviceKeyboard() override;

	TClass& GetClass() const override;
	bool Acquire() override;
	bool Unacquire() override;
	void Release() override;
	void Update(float deltaTime) override;
	bool Flush() override;
	int ProcessEvents(InputEmitter& emitter, float deltaTime) override;
	int GetButtonCount() override; // 0
	bool IsDown(int doodad) const override;
	bool IsShiftDown() const override;
	bool IsControlDown() const override;
	bool IsAltDown() const override;
	// For Shift, Control and Alt only if both keys were down.
	bool WasDown(int doodad) const override;
	unsigned short TranslateDoodadToCharacter(int doodad) const override; // always 0
	virtual bool Initialise();
	virtual bool Deinitialise();
	// Reads the whole keyboard; the next ProcessEvents throws what changed.
	virtual void RefreshDirect();

	// The key's name from Windows; null if it has none.
	TLString GetLocalisedKeyName(int doodad) const;

	static TClass m_sClass;

protected:
	// Between our numbers and DirectInput's (DIK_...); 0 if there is none.
	static int TSTDCALL TranslateDXToDoodad(int key);
	static int TSTDCALL TranslateDoodadToDX(int doodad);

	// Notes the change and throws an event, except for Alt+Tab. `state` has bit 7 set for down.
	bool HandleKeyChange(InputEmitter& emitter, int key, unsigned char state);
	void SetUp(int key);
	void SetDown(int key);
	void Clear(int key);
	void ClearAll();

private:
	static const int sm_ciKeyboardBufferSize;
	static constexpr int KEY_COUNT = 0x100;
	static constexpr int DOODAD_FIRST = 0x20000;
	static constexpr int DOODAD_COUNT = 0x80;

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	const bool BindToDIDevice(HWND__* window, const DIDEVICEINSTANCEA* instance, IDirectInputDevice8A* directDevice);
	static int TSTDCALL EnumObjectCallback(const DIDEVICEOBJECTINSTANCEA* object, void* keyboard);

	int m_iCurrentState; // always 0
	unsigned char* m_pState;
	unsigned char* m_pPreviousState;
	unsigned char m_aStates[2][KEY_COUNT];
	TLString m_aKeyNames[DOODAD_COUNT];
	bool m_bHasState;
	DIDEVICEINSTANCEA m_oInstance;
	DIDEVCAPS m_oCaps;
	IDirectInputDevice8A* m_pDirectDevice;
	bool m_bRefreshed;
};

JPOG_ASSERT_SIZE(TInputDXDeviceKeyboard, 0x6F4);

class TInputDXDeviceMouse : public TInputDeviceMouse
{
	friend class TInputDXInterface;

public:
	TInputDXDeviceMouse();
	~TInputDXDeviceMouse() override;

	TClass& GetClass() const override;
	bool Acquire() override;
	bool Unacquire() override;
	void Release() override;
	void Update(float deltaTime) override;
	bool Flush() override;
	// The wheel throws its movement and also acts as two buttons.
	int ProcessEvents(InputEmitter& emitter, float deltaTime) override;
	int GetButtonCount() override;
	int GetAxisCount() override;
	bool IsDown(int doodad) const override;
	int GetAxisInt(int doodad, int axis) const override;
	float GetAxisFloat(int doodad, int axis) const override;
	virtual bool Initialise();
	virtual bool Deinitialise();
	// Meant to read the buttons as they are now, without events.
	virtual void RefreshDirect();
	virtual bool WasDown(int doodad) const;

	static TClass m_sClass;
	static const int sm_ciMouseBufferSize;

private:
	enum : int
	{
		WHEEL_UP = 0x30009,
		WHEEL_DOWN = 0x3000A,
	};
	static constexpr int BUTTON_COUNT = 8;

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	const bool BindToDIDevice(HWND__* window, const DIDEVICEINSTANCEA* instance, IDirectInputDevice8A* directDevice);

	bool m_bSwapButtons; // always false
	unsigned int m_uiButtons;
	unsigned int m_uiPreviousButtons;
	int m_iX; // all movement since Initialise
	int m_iY;
	int m_iWheel;
	int m_iDeltaX; // the last update's movement
	int m_iDeltaY;
	int m_iDeltaWheel;
	int m_aiUnknown60[7]; // only set by Initialise: five zeros and two -1
	int m_iWheelStep;     // the movement of one notch
	DIDEVICEINSTANCEA m_oInstance;
	DIDEVCAPS m_oCaps;
	IDirectInputDevice8A* m_pDirectDevice;
};

JPOG_ASSERT_SIZE(TInputDXDeviceMouse, 0x2F4);

} // namespace Toshi
