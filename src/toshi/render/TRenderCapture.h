#pragma once

namespace Toshi
{

// Copies the screen into memory (TRenderInterface.dll); implemented by TRenderD3DInterface.
class TRenderCapture
{
public:
	enum FORMAT : int; // unknown values

	TRenderCapture();
	virtual ~TRenderCapture();

	virtual bool Create(FORMAT format, int width, int height) = 0;
	virtual void Destroy() = 0;
	virtual bool Request() = 0;
	virtual bool Wait() = 0;
	virtual bool Poll() = 0;
	virtual void* ObtainBuffer() = 0;
	virtual void ReleaseBuffer() = 0;
};

} // namespace Toshi
