#pragma once

#include "common/abi.h"
#include "game/AGUICommands.h"
#include "game/AInputMap.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TScheduler.h"

#include <memory>

// Reads the mouse and keyboard and passes their events to the GUI and the current state
// (SimJP.exe, no exported names), a task under Input. One controller is in use: if it is lost, the current state gets
// the events of the others.
class AInputHandler : public Toshi::TTask
{
public:
	class ControllerChangeEvent
	{
	public:
		Toshi::TInputDeviceController* m_pOldController;
		Toshi::TInputDeviceController* m_pController; // null if it was lost
	};

	AInputHandler();
	~AInputHandler() override;

	Toshi::TClass& GetClass() const override;
	void SetController(Toshi::TInputDeviceController* controller);
	Toshi::TInputInterface* GetInputInterface() const { return m_pInputInterface; } // our name
	Toshi::TEmitter<AInputHandler, ControllerChangeEvent>* GetControllerChangeEmitter()
	{
		return &m_oControllerEmitter;
	}

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;

private:
	static bool TSTDCALL OnInputEvent(AInputHandler* handler, Toshi::TInputInterface* input,
	                                  Toshi::TInputInterface::InputEvent* event);
	static bool TSTDCALL OnDeviceChange(AInputHandler* handler, Toshi::TInputInterface* input,
	                                    Toshi::TInputDeviceChangeEvent* event);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TInputInterface* m_pInputInterface;              // original +0x24
	Toshi::TInputDeviceController* m_pController = nullptr; // +0x30
	Toshi::TListener<AInputHandler, Toshi::TInputInterface, Toshi::TInputInterface::InputEvent>
	    m_oInputListener;                                                                                      // +0x58
	std::unique_ptr<AGUICommands> m_pCommands;                                                                 // +0x50
	std::unique_ptr<AInputMap> m_pInputMap;                                                                    // +0x54
	Toshi::TListener<AInputHandler, Toshi::TInputInterface, Toshi::TInputDeviceChangeEvent> m_oDeviceListener; // +0x6C
	Toshi::TEmitter<AInputHandler, ControllerChangeEvent> m_oControllerEmitter;                                // +0x80
};
