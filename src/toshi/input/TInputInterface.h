#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

// The input system (TInputInterface.dll): devices whose buttons and axes ("doodads") send events.
// Declarations only; the virtual order matches the original vtables (symbols/vtables.csv).
namespace Toshi
{

class TInputDevice;

// The interface to all devices; TInputDXInterface.dll implements it with DirectInput.
class TInputInterface : public TObject
{
public:
	enum EventType : int
	{
		// Our names.
		EVENT_BUTTON_DOWN = 0,
		EVENT_BUTTON_UP = 1,
		EVENT_BUTTON_REPEAT = 2,
		EVENT_AXIS_ABSOLUTE = 3,
		EVENT_AXIS_RELATIVE = 4, // the mouse
	};

	class InputEvent
	{
	public:
		int m_iDoodad;
		EventType m_eType;
		bool m_bMagnitudeFloat;
		signed char m_iAxisCount;
		TInputDevice* m_pSource;
		union
		{
			int m_aiMagnitude[3];
			float m_afMagnitude[3];
		};
	};

	~TInputInterface() override;
	TClass& GetClass() const override;
	virtual bool Initialise();
	virtual bool Deinitialise();
	virtual bool AcquireAll();
	virtual bool UnacquireAll();
	virtual bool FlushAll();
	virtual void SetExclusiveMode(bool exclusive);
	virtual bool GetExclusiveMode() const;
	// Updates the devices and throws their events; returns how many there were.
	virtual int ProcessEvents(float deltaTime);
	virtual void StopAllRepeats();

	// The original has no exported getters for these two.
	TNodeList<TInputDevice>& GetDevices() { return m_oDevices; }
	TEmitter<TInputInterface, InputEvent>* GetInputEventEmitter() { return &m_oInputEmitter; }

private:
	void* m_pUnknown4;
	bool m_bExclusiveMode;
	TNodeList<TInputDevice> m_oDevices;
	TEmitter<TInputInterface, InputEvent> m_oInputEmitter;
	TGenericEmitter m_oDeviceChangeEmitter;
};

JPOG_ASSERT_SIZE(TInputInterface, 0x34);
JPOG_ASSERT_SIZE(TInputInterface::InputEvent, 0x1C);

// A device. The game only passes them around.
class TInputDevice : public TObject, public TNodeList<TInputDevice>::TNode
{
public:
	TClass& GetClass() const override;
};

class TInputDeviceKeyboard : public TInputDevice
{
public:
	enum : int
	{
		// The arrow keys as a stick; sent on every update, also at rest.
		VIRTUAL_STICK = 0x20001,
		KEY_ESCAPE = 0x20005,
		KEY_RETURN = 0x20020,
		KEY_SPACE = 0x2003D,
	};

	TIMPORT_DATA static TClass m_sClass;
};

class TInputDeviceMouse : public TInputDevice
{
public:
	enum : int
	{
		BUTTON_1 = 0x30001,
	};

	TIMPORT_DATA static TClass m_sClass;
};

} // namespace Toshi
