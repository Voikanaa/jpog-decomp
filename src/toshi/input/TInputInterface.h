#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TRefCounted.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{

class TInputDevice;
class TInputDeviceChangeEvent;

// The interface to all input devices (TInputInterface.dll), whose buttons and axes ("doodads")
// throw events. TInputDXInterface.dll implements it with DirectInput.
class TInputInterface : public TObject, public TRefCounted
{
public:
	// Our names.
	enum EventType : int
	{
		EVENT_BUTTON_DOWN = 0,
		EVENT_BUTTON_UP = 1,
		EVENT_BUTTON_REPEAT = 2,
		EVENT_AXIS_ABSOLUTE = 3,
		EVENT_AXIS_RELATIVE = 4, // the mouse
	};

	class InputEvent
	{
	public:
		InputEvent(TInputDevice* source, int doodad, EventType type);
		InputEvent(TInputDevice* source, int doodad, EventType type, int magnitude);
		InputEvent(TInputDevice* source, int doodad, EventType type, int x, int y);
		InputEvent(TInputDevice* source, int doodad, EventType type, float magnitude);
		InputEvent(TInputDevice* source, int doodad, EventType type, float x, float y);
		InputEvent(const InputEvent& other) = default;
		InputEvent& operator=(const InputEvent& other);

		int GetDoodad() const;
		EventType GetEventType() const;
		TInputDevice* GetSource() const;
		signed char GetAxisCount() const;
		bool IsMagnitudeFloat() const;
		bool IsMagnitudeInt() const;
		// A float axis gives -1, 0 or 1, for more than half way.
		int GetMagnitudeInt(int axis) const;
		float GetMagnitudeFloat(int axis) const;

	private:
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

	TInputInterface();
	~TInputInterface() override;

	TClass& GetClass() const override;
	virtual bool Initialise() = 0;
	virtual bool Deinitialise() = 0;
	virtual bool AcquireAll();
	virtual bool UnacquireAll();
	virtual bool FlushAll();
	virtual void SetExclusiveMode(bool exclusive);
	virtual bool GetExclusiveMode() const;
	// Updates the devices and throws their events; returns how many there were.
	virtual int ProcessEvents(float deltaTime);
	virtual void StopAllRepeats();

	// The interface owns its devices.
	void AddDevice(TInputDevice* device);
	void RemoveDevice(TInputDevice* device);

	// The original has no exported getters for these.
	TNodeList<TInputDevice>& GetDevices() { return m_oDevices; }
	TEmitter<TInputInterface, InputEvent>* GetInputEventEmitter() { return &m_oInputEmitter; }
	TEmitter<TInputInterface, TInputDeviceChangeEvent>* GetDeviceChangeEmitter() { return &m_oDeviceChangeEmitter; }

	TINPUT_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool m_bExclusiveMode;
	TNodeList<TInputDevice> m_oDevices;
	TEmitter<TInputInterface, InputEvent> m_oInputEmitter;
	TEmitter<TInputInterface, TInputDeviceChangeEvent> m_oDeviceChangeEmitter;
};

JPOG_ASSERT_SIZE(TInputInterface, 0x34);
JPOG_ASSERT_SIZE(TInputInterface::InputEvent, 0x1C);

} // namespace Toshi
