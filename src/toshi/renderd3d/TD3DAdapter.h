#pragma once

#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TRenderAdapter.h"
#include "toshi/renderd3d/Direct3D8.h"

namespace Toshi
{

// A graphics card of the Direct3D 8 renderer with its display modes (TRenderD3DInterface.dll). The names of the
// class and its two nested ones are the original's, the rest is ours. TRenderD3DInterface fills them in.
class TD3DAdapter : public TRenderAdapter
{
public:
	static constexpr int NUM_DEVICES = 2; // drawing by the card and by Microsoft's reference software

	class Mode : public TRenderAdapter::Mode
	{
	public:
		// A way of drawing in the mode.
		class Device : public TRenderAdapter::Mode::Device
		{
		public:
			TRenderAdapter::Mode* GetMode() const override { return m_pMode; }
			int GetIndex() const override { return m_iIndex; }
			const char* GetTypeString() const override { return m_iIndex == 0 ? "HAL" : "REF"; }
			bool IsSoftware() const override { return m_bSoftware; }
			bool CanRenderWindowed() const override { return m_bWindowed; }
			bool SupportsHardwareTransfomations() const override { return m_bHardwareTransformations; }
			bool IsDepthStencilFormatSupported(DEPTHSTENCILFORMAT format) const override
			{
				return m_aDepthStencilFormats[format];
			}
			virtual bool SupportsPureDevice() const { return m_bPureDevice; }

			D3DDEVTYPE GetD3DType() const { return m_iIndex == 0 ? D3DDEVTYPE_HAL : D3DDEVTYPE_REF; }

			D3DCAPS8 m_oCaps = {};
			DWORD m_uiBehaviourFlags = 0; // for IDirect3D8::CreateDevice
			Mode* m_pMode = nullptr;
			int m_iIndex = 0;
			bool m_bSoftware = false;
			bool m_bWindowed = false;
			bool m_bHardwareTransformations = false;
			bool m_bPureDevice = false;
			bool m_bCurvedSurfaces = false;
			bool m_aDepthStencilFormats[NUM_DEPTHSTENCILFORMATS] = {};
		};

		TRenderAdapter* GetAdapter() const override { return m_pAdapter; }
		int GetIndex() const override { return m_iIndex; }
		unsigned int GetWidth() const override { return m_uiWidth; }
		unsigned int GetHeight() const override { return m_uiHeight; }
		bool Is32Bit() const override { return m_eFormat == D3DFMT_X8R8G8B8; }
		bool Is16Bit() const override
		{
			return m_eFormat == D3DFMT_R5G6B5 || m_eFormat == D3DFMT_X1R5G5B5 || m_eFormat == D3DFMT_X4R4G4B4;
		}
		unsigned int GetRefreshRate() const override { return m_uiRefreshRate; }
		Device* GetDevice(int index) override
		{
			return index >= 0 && index < NUM_DEVICES ? &m_aDevices[index] : nullptr;
		}

		TD3DAdapter* m_pAdapter = nullptr;
		unsigned int m_uiWidth = 0;
		unsigned int m_uiHeight = 0;
		unsigned int m_uiRefreshRate = 0;
		D3DFORMAT m_eFormat = D3DFMT_UNKNOWN;
		int m_iIndex = 0;
		Device m_aDevices[NUM_DEVICES];
	};

	int GetIndex() override { return m_iIndex; }
	const TCString& GetDriver() override { return m_sDriver; }
	const TCString& GetDescription() override { return m_sDescription; }
	unsigned int GetProductID() override { return m_aDriverVersion[3]; }
	unsigned int GetVersion() override { return m_aDriverVersion[2]; }
	unsigned int GetSubVersion() override { return m_aDriverVersion[1]; }
	unsigned int GetBuild() override { return m_aDriverVersion[0]; }
	const Identifier* GetIdentifier() override { return &m_oIdentifier; }
	int GetNumSupportedDevices() override { return NUM_DEVICES; }

	D3DADAPTER_IDENTIFIER8 m_oD3DIdentifier = {};
	Mode m_oDesktopMode;
	int m_iIndex = 0;
	TCString m_sDriver;
	TCString m_sDescription;
	WORD m_aDriverVersion[4] = {};
	DWORD m_uiVendor = 0;
	DWORD m_uiDevice = 0;
	DWORD m_uiSubSystem = 0;
	DWORD m_uiRevision = 0;
	Identifier m_oIdentifier = {};
};

JPOG_ASSERT_SIZE(TD3DAdapter::Mode::Device, 0xFC);
JPOG_ASSERT_SIZE(TD3DAdapter::Mode, 0x220);
JPOG_ASSERT_SIZE(TD3DAdapter, 0x6A8);

} // namespace Toshi
