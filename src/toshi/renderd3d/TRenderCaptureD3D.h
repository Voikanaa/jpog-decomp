#pragma once

#include "common/layout.h"
#include "toshi/render/TRenderCapture.h"

namespace Toshi
{

// Takes pictures of what is on the screen (TRenderD3DInterface.dll).
class TRenderCaptureD3D : public TRenderCapture
{
public:
	TRenderCaptureD3D();
	~TRenderCaptureD3D() override;

	bool Create(FORMAT format, int width, int height) override; // the format is ignored
	void Destroy() override;
	// Takes the picture and scales it down to the size, without filtering.
	bool Request() override;
	bool Wait() override;
	bool Poll() override; // whether there is a picture
	// The picture: red, green, blue and 0xFF for each pixel. It belongs to the capture.
	void* ObtainBuffer() override;
	void ReleaseBuffer() override;

private:
	void* m_pBuffer;
	FORMAT m_eFormat;
	int m_iWidth;
	int m_iHeight;
	int m_aUnused[2];
};

JPOG_ASSERT_SIZE(TRenderCaptureD3D, 0x1C);

} // namespace Toshi
