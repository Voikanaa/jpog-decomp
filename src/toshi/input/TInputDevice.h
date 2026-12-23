#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/containers/TArray.h"

// Toshi's input devices (TInputInterface.dll): the parts that don't depend on DirectInput. A device's
// buttons and axes are its "doodads", numbered 0x100xx (controller), 0x200xx (keyboard) and
// 0x300xx (mouse). SimJP's AInputMap has the names; ours follow them.
namespace Toshi
{

class TInputDevice : public TObject, public TNodeList<TInputDevice>::TNode
{
public:
	using InputEmitter = TEmitter<TInputInterface, TInputInterface::InputEvent>;

	struct DoodadProperties
	{
		int m_iAxisCount;     // our names
		bool m_bAbsoluteAxis; // the controller's sticks, not the mouse
	};

	// A button that is held down and throws repeat events.
	struct RepeatInfo
	{
		int m_iDoodad; // our names
		float m_fTimeLeft;
		float m_fInterval;
	};

	TInputDevice();
	~TInputDevice() override;

	TClass& GetClass() const override;
	virtual bool Acquire() = 0;
	virtual bool Unacquire() = 0;
	virtual void Release() = 0;
	virtual void Update(float deltaTime) = 0;
	virtual bool Flush();
	virtual int ProcessEvents(InputEmitter& emitter, float deltaTime) = 0;
	virtual int GetButtonCount() = 0;
	virtual int GetAxisCount() = 0;
	// False if the device doesn't have the doodad.
	virtual bool GetDoodadProperties(int doodad, DoodadProperties& properties) const = 0;
	// Repeats a button after `delay` seconds and then every `interval`. If it already repeats, only
	// the interval changes.
	virtual bool StartRepeat(int doodad, float delay, float interval);
	virtual void StopRepeat(int doodad);
	virtual void StopAllRepeats();
	virtual void ThrowRepeatEvent(InputEmitter& emitter, RepeatInfo* repeat, float deltaTime);
	virtual bool IsForceFeedbackDevice();
	virtual bool IsDown(int doodad) const = 0;
	virtual int GetAxisInt(int doodad, int axis) const = 0;
	virtual float GetAxisFloat(int doodad, int axis) const = 0;

	bool IsAcquired() const;
	TInputInterface* GetInputInterface();
	void SetInputInterface(TInputInterface* input);

	// A list of doodads that the caller marks.
	bool Latch(int doodad);
	void Unlatch(int doodad);
	// The argument is unused.
	void UnlatchAll(int doodad);
	bool IsLatched(int doodad);

	TINPUT_DATA static TClass m_sClass;

protected:
	// Throws the repeats that are due and drops buttons that are up; returns the number thrown.
	int ProcessRepeats(InputEmitter& emitter, float deltaTime);

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iUnknown10; // the original never sets it
	TArray<RepeatInfo> m_oRepeats;
	TArray<int> m_oLatches;
	bool m_bUnknown34;

protected:
	bool m_bIsAcquired;

private:
	TInputInterface* m_pInputInterface;
};

JPOG_ASSERT_SIZE(TInputDevice, 0x3C);

// A gamepad with two sticks and a directional pad. Each stick also acts as four buttons.
class TInputDeviceController : public TInputDevice
{
public:
	enum VIBRATION_ACTUATOR : int
	{
	};

	enum : int
	{
		DPAD_UP = 0x10001,
		DPAD_RIGHT = 0x10002,
		DPAD_DOWN = 0x10003,
		DPAD_LEFT = 0x10004,
		// Up, right, down and left of the left stick, then of the right one.
		STICK_BUTTON_FIRST = 0x10011,
		STICK_LEFT = 0x10019,
		STICK_RIGHT = 0x1001A,
		STICK_DPAD = 0x1001B, // the pad as a stick
	};

	TInputDeviceController();
	~TInputDeviceController() override;

	TClass& GetClass() const override;
	bool GetDoodadProperties(int doodad, DoodadProperties& properties) const override;
	bool IsDown(int doodad) const override; // the stick buttons
	virtual void SetVibration(VIBRATION_ACTUATOR actuator, float strength);
	virtual bool WasDown(int doodad) const;

	TINPUT_DATA static TClass m_sClass;

protected:
	virtual int ProcessVirtualButtons(InputEmitter& emitter, float deltaTime);
	void UpdateVirtualButtons();

private:
	static constexpr int STICK_BUTTON_COUNT = 8;

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool* m_pStickButtons;
	bool* m_pPreviousStickButtons;
	float m_fPadX = 0.0f;
	float m_fPadY = 0.0f;
	float m_fPreviousPadX = 0.0f;
	float m_fPreviousPadY = 0.0f;
};

JPOG_ASSERT_SIZE(TInputDeviceController, 0x54);

// Two sets of four keys act together as one stick.
class TInputDeviceKeyboard : public TInputDevice
{
public:
	enum : int
	{
		// Thrown on every update, also at rest.
		VIRTUAL_STICK = 0x20001,
		KEY_SHIFT = 0x20002,
		KEY_CONTROL = 0x20003,
		KEY_ALT = 0x20004,
		KEY_ESCAPE = 0x20005,
		KEY_RETURN = 0x20020,
		KEY_LEFT_CONTROL = 0x20021,
		KEY_LEFT_SHIFT = 0x2002E,
		KEY_RIGHT_SHIFT = 0x2003A,
		KEY_LEFT_ALT = 0x2003C,
		KEY_SPACE = 0x2003D,
		KEY_RIGHT_CONTROL = 0x2006B,
		KEY_RIGHT_ALT = 0x2006F,
	};

	TInputDeviceKeyboard();
	~TInputDeviceKeyboard() override;

	TClass& GetClass() const override;
	int GetAxisCount() override;
	bool GetDoodadProperties(int doodad, DoodadProperties& properties) const override;
	int GetAxisInt(int doodad, int axis) const override;
	float GetAxisFloat(int doodad, int axis) const override;
	virtual bool IsShiftDown() const = 0;
	virtual bool IsControlDown() const = 0;
	virtual bool IsAltDown() const = 0;
	virtual bool WasDown(int doodad) const = 0;
	virtual unsigned short TranslateDoodadToCharacter(int doodad) const = 0;

	// The keys of one of the two sets; 0 for none.
	void SetVirtStickDoodads(int set, int up, int down, int left, int right);
	void GetVirtStickDoodads(int set, int& up, int& down, int& left, int& right);

	TINPUT_DATA static TClass m_sClass;

protected:
	virtual int ProcessVirtualButtons(InputEmitter& emitter, float deltaTime);
	void UpdateVirtualButtons();

private:
	struct StickKeys
	{
		int m_iUp;
		int m_iDown;
		int m_iLeft;
		int m_iRight;
	};

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fStickX = 0.0f;
	float m_fStickY = 0.0f;
	float m_fPreviousStickX = 0.0f;
	float m_fPreviousStickY = 0.0f;
	StickKeys m_aStickKeys[2] = {};
};

JPOG_ASSERT_SIZE(TInputDeviceKeyboard, 0x6C);

class TInputDeviceMouse : public TInputDevice
{
public:
	enum : int
	{
		BUTTON_1 = 0x30001,
		CURSOR = 0x3000B,
		WHEEL = 0x3000C,
	};

	TInputDeviceMouse();
	~TInputDeviceMouse() override;

	TClass& GetClass() const override;
	bool GetDoodadProperties(int doodad, DoodadProperties& properties) const override;

	TINPUT_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TInputDeviceMouse, 0x3C);

// Thrown when a controller is plugged in or lost.
class TInputDeviceChangeEvent
{
public:
	enum Type : int
	{
		DEVICE_FOUND = 0, // our names
		DEVICE_LOST = 1,
	};

	TInputDeviceChangeEvent(TInputDevice* device, Type type);
	TInputDeviceChangeEvent(const TInputDeviceChangeEvent& other) = default;
	TInputDeviceChangeEvent& operator=(const TInputDeviceChangeEvent& other);

	TInputDevice* GetDevice() const;
	Type GetType() const;

private:
	TInputDevice* m_pDevice;
	Type m_eType;
};

JPOG_ASSERT_SIZE(TInputDeviceChangeEvent, 8);

} // namespace Toshi
