#pragma once

#include "toshi/render/TRenderInterface.h"

struct HACCEL__;
struct HWND__;
struct IDirect3D8;
struct IDirect3DDevice8;

namespace Toshi
{

// The game's window. Declaration only; the renderer creates it.
class TMSWindow
{
public:
	HWND__* GetHWND() const;

private:
	void* m_apUnknown[5];
};

// The Direct3D 8 renderer (TRenderD3DInterface.dll), implemented in parts (#94). The virtuals after
// TRenderInterface's are in vtable order (symbols/vtables.csv). The game reaches it through
// TRenderInterface::GetInterface().
class TRenderD3DInterface : public TRenderInterface
{
public:
	enum : unsigned int // for Clear; our names
	{
		CLEAR_COLOUR = 0x1,
		CLEAR_DEPTH = 0x2,
		CLEAR_STENCIL = 0x4,
	};

	void RenderIndexPrimitive(PRIMITIVETYPE type, unsigned int numVertices, unsigned int numPrimitives,
	                          const unsigned short* indices, const void* vertices, unsigned short stride) override;
	virtual bool AdjustDisplay(const DisplayParams* params);
	// Colour correction (gamma ramp) settings.
	virtual void SetContrast(float contrast);
	virtual void SetBrightness(float brightness);
	virtual void SetGamma(float gamma);
	virtual void SetSaturate(float saturate);
	virtual float GetContrast() const;
	virtual float GetBrightness() const;
	virtual float GetGamma() const;
	virtual float GetSaturate() const;
	virtual void UpdateColourSettings();
	virtual bool IsCapableColourCorrection();
	virtual void EnableColourCorrection(bool enable);
	virtual void ForceEnableColourCorrection(bool enable);
	virtual bool IsColourCorrection();

	TMSWindow* GetMSWindow();
	IDirect3D8* GetD3DInterface();
	IDirect3DDevice8* GetD3DDevice();

	// Prints a failed Direct3D call to the log and the debugger.
	static void TSTDCALL TD3DAssert(long result, const char* what);
	// The whole target is cleared; the first four, a rectangle, are ignored.
	void Clear(unsigned int x, unsigned int y, unsigned int width, unsigned int height, unsigned int flags,
	           unsigned char red, unsigned char green, unsigned char blue, float depth, unsigned int stencil);
	// 0 wraps, 1 mirrors, 2 clamps, 3 uses the border colour, in both directions.
	void SetTextureAddressMode(unsigned int stage, unsigned int mode);
	void SetTextureColorStage(unsigned int stage, unsigned int argument1, unsigned int operation,
	                          unsigned int argument2);
	void SetTextureAlphaStage(unsigned int stage, unsigned int argument1, unsigned int operation,
	                          unsigned int argument2);

protected:
	void SetDefaultRenderStates();

private:
	IDirect3D8* m_pD3D;
	IDirect3DDevice8* m_pDevice;
	unsigned int m_aPresentParameters[13];
	unsigned int m_aUnknown1B0[8];
	float m_fPixelAspectRatio;
	HACCEL__* m_pAcceleratorTable;
	TRenderAdapter::Mode::Device* m_pCurrentDevice;
	DisplayParams m_oDisplayParams;
	TMSWindow m_oWindow;
	bool m_bExit;
	float m_fContrast;
	float m_fBrightness;
	float m_fGamma;
	float m_fSaturate;
	bool m_bUnknown218;
	bool m_bColourCorrectionChecked;
	bool m_bCapableColourCorrection;
	bool m_bColourCorrection;
	unsigned short m_aColourRamp[3][256];
	bool m_bDeviceLost;
};

JPOG_ASSERT_SIZE(TRenderD3DInterface, 0x820);

} // namespace Toshi
