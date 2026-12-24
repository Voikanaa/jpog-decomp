#pragma once

#include "toshi/render/TRenderInterface.h"
#include "toshi/renderd3d/Direct3D8.h"
#include "toshi/renderd3d/TD3DAdapter.h"
#include "toshi/renderd3d/TMSWindow.h"

struct ID3DXBuffer;

namespace Toshi
{

// The Direct3D 8 renderer (TRenderD3DInterface.dll, #94). The virtuals after TRenderInterface's are in vtable
// order (symbols/vtables.csv). The game reaches it through TRenderInterface::GetInterface().
class TRenderD3DInterface : public TRenderInterface
{
public:
	enum : unsigned int // for Clear; our names
	{
		CLEAR_COLOUR = 0x1,
		CLEAR_DEPTH = 0x2,
		CLEAR_STENCIL = 0x4,
	};

	TRenderD3DInterface();
	~TRenderD3DInterface() override;

	TClass& GetClass() const override;
	// Starts Direct3D and makes the window, which stays hidden until there is a display.
	bool Create(TKernelInterface* kernel) override;
	bool Destroy() override;
	bool CreateDisplay(const DisplayParams* params) override;
	bool DestroyDisplay() override;
	// Handles the window's messages, also while the game is paused. False after Exit.
	bool Update(float deltaTime) override;
	bool BeginScene() override;
	bool EndScene() override; // shows the picture
	TD3DAdapter::Mode::Device* GetCurrentDevice() const override;
	const DisplayParams* GetCurrentDisplayParams() const override;
	float GetPixelAspectRatio() override;
	bool SetPixelAspectRatio(float ratio) override;
	bool IsTextureFormatSupported(TTEXTURERESOURCEFORMAT format) override;
	bool Supports32BitTextures() override;
	TRenderContext* CreateRenderContext() override;
	TRenderCapture* CreateCapture() override;
	void DestroyCapture(TRenderCapture* capture) override;
	// Clears the viewport's background and depth before it is drawn.
	void ConnectDefaultViewportHandlers(TViewport& viewport) override;
	TModel* CreateModel(const char* name, bool load) override; // null if loading fails
	// The texts are in Setup.ini.
	void FailedD3DMessageBox() override;
	void FailedDisplayMessageBox() override;
	void RenderIndexPrimitive(PRIMITIVETYPE type, unsigned int numVertices, unsigned int numPrimitives,
	                          const unsigned short* indices, const void* vertices, unsigned short stride) override;
	virtual bool AdjustDisplay(const DisplayParams* params); // changes the resolution
	// Colour correction with Direct3D's gamma ramp, which only works on the full screen. All four are from 0 to 1,
	// and 0.5 changes nothing. The saturation has no effect.
	virtual void SetContrast(float contrast);
	virtual void SetBrightness(float brightness);
	virtual void SetGamma(float gamma);
	virtual void SetSaturate(float saturate);
	virtual float GetContrast() const;
	virtual float GetBrightness() const;
	virtual float GetGamma() const;
	virtual float GetSaturate() const;
	virtual void UpdateColourSettings(); // each scene does this
	virtual bool IsCapableColourCorrection();
	virtual void EnableColourCorrection(bool enable);
	virtual void ForceEnableColourCorrection(bool enable); // even if the graphics card can't
	virtual bool IsColourCorrection();

	TMSWindow* GetMSWindow();
	IDirect3D8* GetD3DInterface();
	IDirect3DDevice8* GetD3DDevice();
	HACCEL__* GetAcceleratorTable() const;
	unsigned int GetMaxTextureWidth();
	unsigned int GetMaxTextureHeight();
	bool IsTextureFormatSupported(D3DFORMAT format);
	D3DFORMAT GetD3DDepthStencilFormat(TRenderAdapter::Mode::Device::DEPTHSTENCILFORMAT format);

	void Exit(); // Update returns false from now on
	bool IsDeviceLost();
	// Windows takes the screen away when the player switches to another program: frees what has to be freed, then
	// makes it again when the game is back.
	void LostDevice();
	void ResetDevice();

	// The names of the errors of Direct3D 8 and what they mean.
	static const char* TSTDCALL D3DGetErrorString(long result);
	static const char* TSTDCALL D3DGetErrorDescriptionString(long result);
	// Not supported: nothing in the game assembles shaders, and it would need Microsoft's D3DX.
	static long TSTDCALL LoadAndAssembleShader(char* module, char* extension, ID3DXBuffer** shader);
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

	TRENDERD3D_DATA static TClass m_sClass;
	TRENDERD3D_DATA static const float scm_fContrastPeak; // unused
	TRENDERD3D_DATA static const float scm_fGammaMin;
	TRENDERD3D_DATA static const float scm_fGammaMax;

protected:
	void SetDefaultRenderStates();
	bool LoadShaders();   // all DLLs in Shaders/D3D
	void UnloadShaders(); // does nothing

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void BuildAdapterDatabase();
	void DestroyAdapterDatabase();
	int GetNumAdapters();
	void CreateAcceleratorTableA();
	void DestroyAcceleratorTable();

	void ComputeTables();
	D3DGAMMARAMP* GetCurrentColourRamp();
	float TransformGamma(float gamma, float value);
	float TransformContrast(float contrast, float value);
	float TransformBrightness(float brightness, float value);
	float NormalizeValue(float value) const;   // from 0..1 to -1..1
	float DeNormalizeValue(float value) const; // and back

	IDirect3D8* m_pD3D;
	IDirect3DDevice8* m_pDevice;
	D3DPRESENT_PARAMETERS8 m_oPresentParameters;
	D3DSURFACE_DESC8 m_oBackBufferDesc;
	float m_fPixelAspectRatio;
	HACCEL__* m_pAcceleratorTable;
	TD3DAdapter::Mode::Device* m_pCurrentDevice;
	DisplayParams m_oDisplayParams;
	TMSWindow m_oWindow;
	bool m_bExit;
	float m_fContrast;
	float m_fBrightness;
	float m_fGamma;
	float m_fSaturate;
	bool m_bColourRampOutdated;
	bool m_bColourCorrectionChecked; // never set
	bool m_bCapableColourCorrection;
	bool m_bColourCorrection;
	D3DGAMMARAMP m_oColourRamp;
	bool m_bDeviceLost;
};

JPOG_ASSERT_SIZE(TRenderD3DInterface, 0x820);

} // namespace Toshi
