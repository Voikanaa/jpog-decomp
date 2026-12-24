#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"

struct HINSTANCE__;
struct HWND__;

namespace Toshi
{

class TRenderD3DInterface;

// The game's window (TRenderD3DInterface.dll).
class TMSWindow : public TObject
{
public:
	TMSWindow();
	~TMSWindow() override; // doesn't destroy the window

	TClass& GetClass() const override;

	// The window is hidden until Enable.
	bool Create(TRenderD3DInterface* renderer, const char* title);
	void Destroy();
	void Enable();
	void Disable();
	void SetWindowed();
	void SetFullscreen();
	bool IsWindowed();
	void Position(int x, int y, int width, int height);

	HWND__* GetHWND() const;
	operator HWND__*() const;
	TRenderD3DInterface* GetD3DInterface() const; // the renderer

	TRENDERD3D_DATA static TClass m_sClass;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	HWND__* m_pWindow;
	TRenderD3DInterface* m_pRenderer;
	bool m_bEnabled;
	bool m_bWindowed;
	HINSTANCE__* m_pInstance;
};

JPOG_ASSERT_SIZE(TMSWindow, 0x14);

} // namespace Toshi
