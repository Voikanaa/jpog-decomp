#include "toshi/renderd3d/TRenderCaptureD3D.h"

#include "toshi/kernel/memory/TMemory.h"
#include "toshi/renderd3d/TD3DAdapter.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

#include <algorithm>

namespace Toshi
{

TRenderCaptureD3D::TRenderCaptureD3D() : m_pBuffer(nullptr), m_eFormat(), m_iWidth(0), m_iHeight(0), m_aUnused()
{
}

TRenderCaptureD3D::~TRenderCaptureD3D() = default;

bool TRenderCaptureD3D::Create(FORMAT format, int width, int height)
{
	m_eFormat = format;
	m_iWidth = width;
	m_iHeight = height;
	return true;
}

void TRenderCaptureD3D::Destroy()
{
	ReleaseBuffer();
}

bool TRenderCaptureD3D::Request()
{
	ReleaseBuffer();
	if (m_iWidth <= 0 || m_iHeight <= 0)
		return false;
	auto* renderer = static_cast<TRenderD3DInterface*>(TRenderInterface::GetInterface());
	IDirect3DDevice8* device = renderer->GetD3DDevice();
	auto* mode = static_cast<TD3DAdapter::Mode*>(renderer->GetCurrentDevice()->GetMode());
	const TD3DAdapter::Mode& desktop = static_cast<TD3DAdapter*>(mode->GetAdapter())->m_oDesktopMode;

	// Direct3D 8 only gives the whole screen.
	const int screenWidth = static_cast<int>(desktop.GetWidth());
	const int screenHeight = static_cast<int>(desktop.GetHeight());
	IDirect3DSurface8* surface = nullptr;
	if (FAILED(device->CreateImageSurface(desktop.GetWidth(), desktop.GetHeight(), D3DFMT_A8R8G8B8, &surface)))
		return false;
	D3DLOCKED_RECT locked;
	if (FAILED(device->GetFrontBuffer(surface)) || FAILED(surface->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
	{
		surface->Release();
		return false;
	}

	RECT area = {0, 0, static_cast<LONG>(mode->GetWidth()), static_cast<LONG>(mode->GetHeight())};
	if (renderer->GetCurrentDisplayParams()->bWindowed)
	{
		// Without the frame of a normal window, although the game's has none.
		GetWindowRect(renderer->GetMSWindow()->GetHWND(), &area);
		area.left += 10;
		area.top += 25;
		area.right -= 10;
		area.bottom -= 10;
	}
	const int stepX = std::max(0L, area.right - area.left) / m_iWidth;
	const int stepY = std::max(0L, area.bottom - area.top) / m_iHeight;

	const int size = m_iWidth * m_iHeight * 4;
	auto* target = static_cast<unsigned char*>(tmalloc(size, nullptr, -1));
	m_pBuffer = target;
	if (target != nullptr)
	{
		std::fill_n(target, size, static_cast<unsigned char>(0xFF));
		for (int row = 0; row < m_iHeight; ++row)
		{
			for (int column = 0; column < m_iWidth; ++column, target += 4)
			{
				// The original reads outside the screen when the window is partly there.
				const int x = area.left + column * stepX;
				const int y = area.top + row * stepY;
				if (x < 0 || x >= screenWidth || y < 0 || y >= screenHeight)
					continue;
				const unsigned char* pixel = static_cast<const unsigned char*>(locked.pBits) + y * locked.Pitch + x * 4;
				target[0] = pixel[2];
				target[1] = pixel[1];
				target[2] = pixel[0];
			}
		}
	}
	surface->UnlockRect();
	surface->Release();
	return m_pBuffer != nullptr;
}

bool TRenderCaptureD3D::Wait()
{
	return true;
}

bool TRenderCaptureD3D::Poll()
{
	return m_pBuffer != nullptr;
}

void* TRenderCaptureD3D::ObtainBuffer()
{
	return m_pBuffer;
}

void TRenderCaptureD3D::ReleaseBuffer()
{
	tfree(m_pBuffer);
	m_pBuffer = nullptr;
}

} // namespace Toshi
