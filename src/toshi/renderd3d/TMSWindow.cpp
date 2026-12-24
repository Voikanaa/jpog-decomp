#include "toshi/renderd3d/TMSWindow.h"

#include "toshi/kernel/TKernelInterface.h"
#include "toshi/render/DefineClass.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

namespace Toshi
{

JPOG_DEFINE_CLASS(TMSWindow, TObject)

namespace
{

// The window class has the renderer's name.
const char* GetWindowClassName()
{
	return TRenderD3DInterface::m_sClass.GetName();
}

LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	if (message == WM_CREATE)
	{
		const auto* parameters = reinterpret_cast<const CREATESTRUCTA*>(lParam);
		SetWindowLongPtrA(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(parameters->lpCreateParams));
		return 0;
	}
	auto* self = reinterpret_cast<TMSWindow*>(GetWindowLongPtrA(window, GWLP_USERDATA));
	TRenderD3DInterface* renderer = self != nullptr ? self->GetD3DInterface() : nullptr;
	if (renderer == nullptr)
		return DefWindowProcA(window, message, wParam, lParam);

	switch (message)
	{
	case WM_CLOSE:
		renderer->Exit();
		return 0;
	case WM_DESTROY:
	case WM_COMMAND:
		return 0;
	case WM_PAINT:
	{
		PAINTSTRUCT paint;
		BeginPaint(window, &paint);
		EndPaint(window, &paint);
		return 0;
	}
	case WM_SETCURSOR:
		// The game draws its own.
		SetCursor(nullptr);
		if (renderer->GetD3DDevice() != nullptr)
			renderer->GetD3DDevice()->ShowCursor(TRUE);
		return 1;
	case WM_ACTIVATEAPP:
	{
		const bool active = wParam == TRUE;
		renderer->GetKernelInterface()->Pause(!active);
		if (renderer->GetD3DDevice() == nullptr)
			return 0;
		if (active)
			renderer->ResetDevice();
		else
			renderer->LostDevice();
		return 0;
	}
	case WM_SYSCOMMAND:
		// No moving, menus or screen savers over the whole screen.
		if (!self->IsWindowed() && (wParam == SC_SIZE || wParam == SC_MOVE || wParam == SC_MAXIMIZE ||
		                            wParam == SC_KEYMENU || wParam == SC_MONITORPOWER))
			return 1;
		break;
	default:
		break;
	}
	return DefWindowProcA(window, message, wParam, lParam);
}

} // namespace

TMSWindow::TMSWindow()
    : m_pWindow(nullptr), m_pRenderer(nullptr), m_bEnabled(false), m_bWindowed(true), m_pInstance(nullptr)
{
}

TMSWindow::~TMSWindow() = default;

bool TMSWindow::Create(TRenderD3DInterface* renderer, const char* title)
{
	Destroy();
	m_pInstance = GetModuleHandleA(nullptr);
	m_pRenderer = renderer;

	WNDCLASSA windowClass = {};
	windowClass.lpfnWndProc = WindowProcedure;
	windowClass.hInstance = m_pInstance;
	windowClass.hIcon = LoadIconA(nullptr, reinterpret_cast<LPCSTR>(IDI_APPLICATION));
	windowClass.lpszClassName = GetWindowClassName();
	RegisterClassA(&windowClass);

	m_pWindow = CreateWindowExA(0, GetWindowClassName(), title, WS_POPUP | WS_VISIBLE, 0, 0, 0, 0, nullptr, nullptr,
	                            m_pInstance, this);
	if (m_pWindow == nullptr)
		return false;
	Disable();
	return true;
}

void TMSWindow::Destroy()
{
	if (m_pWindow != nullptr)
	{
		Disable();
		DestroyWindow(m_pWindow);
		m_pWindow = nullptr;
	}
	if (m_pRenderer != nullptr)
	{
		UnregisterClassA(GetWindowClassName(), m_pInstance);
		m_pRenderer = nullptr;
	}
}

void TMSWindow::Enable()
{
	EnableWindow(m_pWindow, TRUE);
	ShowWindow(m_pWindow, SW_SHOW);
	m_bEnabled = true;
}

void TMSWindow::Disable()
{
	EnableWindow(m_pWindow, FALSE);
	ShowWindow(m_pWindow, SW_HIDE);
	m_bEnabled = false;
}

void TMSWindow::SetWindowed()
{
	m_bWindowed = true;
}

void TMSWindow::SetFullscreen()
{
	m_bWindowed = false;
}

bool TMSWindow::IsWindowed()
{
	return m_bWindowed;
}

void TMSWindow::Position(int x, int y, int width, int height)
{
	SetWindowPos(m_pWindow, nullptr, x, y, width, height, 0);
}

HWND TMSWindow::GetHWND() const
{
	return m_pWindow;
}

TMSWindow::operator HWND() const
{
	return m_pWindow;
}

TRenderD3DInterface* TMSWindow::GetD3DInterface() const
{
	return m_pRenderer;
}

} // namespace Toshi
