#pragma once

#include "common/abi.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TScheduler.h"

// Reads the mouse and keyboard and passes their events to the GUI and the current state
// (SimJP.exe, no exported names), a task under Input. Not yet (#82): controllers, and AInputMap
// with the keys of `controls.ini`.
class AInputHandler : public Toshi::TTask
{
public:
	AInputHandler();
	~AInputHandler() override;

	Toshi::TClass& GetClass() const override;

	static Toshi::TClass m_sClass;

protected:
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;

private:
	static bool TSTDCALL OnInputEvent(AInputHandler* handler, Toshi::TInputInterface* input,
	                                  Toshi::TInputInterface::InputEvent* event);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TInputInterface* m_pInputInterface; // original +0x24
	Toshi::TListener<AInputHandler, Toshi::TInputInterface, Toshi::TInputInterface::InputEvent>
	    m_oInputListener; // +0x58
};
