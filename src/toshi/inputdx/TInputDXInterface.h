#pragma once

#include "common/layout.h"
#include "toshi/input/TInputInterface.h"

#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <windows.h>
#include <dinput.h>

namespace Toshi
{

// Toshi's input on DirectInput 8 (TInputDXInterface.dll): one mouse for all mice and one device per
// keyboard. Controllers are not looked for, although the class for them exists.
class TInputDXInterface : public TInputInterface
{
public:
	TInputDXInterface();
	~TInputDXInterface() override;

	TClass& GetClass() const override;
	// Finds the renderer's window and creates the devices. Set the exclusive mode before.
	bool Initialise() override;
	bool Deinitialise() override;
	virtual void RefreshDirect(); // does nothing

	HWND__* GetMainWindow() const;
	void SetMainWindow(HWND__* window);
	static TInputDXInterface* TSTDCALL GetInterface();

	static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static int TSTDCALL EnumerateDeviceCallback(const DIDEVICEINSTANCEA* instance, void* input);
	IDirectInput8A* GetDirectInput() const;

	static TInputDXInterface* ms_pTheInterface;

	IDirectInput8A* m_pDirectInput;
	HWND__* m_hMainWindow;
};

JPOG_ASSERT_SIZE(TInputDXInterface, 0x3C);

} // namespace Toshi
