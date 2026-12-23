#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"

namespace Toshi
{

class TCString;

// A display adapter, its modes and each mode's devices (TRenderInterface.dll; TD3DAdapter in
// TRenderD3DInterface.dll implements them). The virtual order matches the original vtables (symbols/vtables.csv). The
// abstract slots have no exported names: ours come from how the engine uses them (TRenderInterface::FindDevice) and
// from what DumpStats and SimJP.exe print; UnknownN slots are unused.
class TRenderAdapter : public TNodeList<TRenderAdapter>::TNode
{
public:
	// A Windows GUID.
	struct Identifier
	{
		unsigned int uiData1;
		unsigned short uiData2;
		unsigned short uiData3;
		unsigned char aData4[8];
	};

	class Mode : public TNodeList<Mode>::TNode
	{
	public:
		class Device : public TNodeList<Device>::TNode
		{
		public:
			// The names in TRenderInterface::DumpStats: bits of depth and of stencil.
			enum DEPTHSTENCILFORMAT : int
			{
				DEPTHSTENCILFORMAT_D16_S0,
				DEPTHSTENCILFORMAT_D15_S1,
				DEPTHSTENCILFORMAT_D24_S0, // MakeDepthStencilFormat wants 1 bit of stencil for it
				DEPTHSTENCILFORMAT_D24_S8,
				DEPTHSTENCILFORMAT_D32_S0,
				NUM_DEPTHSTENCILFORMATS,
				DEPTHSTENCILFORMAT_INVALID = -1,
			};

			Device();
			Device(const Device& other);
			virtual ~Device();
			Device& operator=(const Device& other);

			virtual Mode* GetMode() const = 0;
			virtual int Unknown2() const = 0;
			virtual const char* GetTypeString() const = 0;
			virtual bool IsSoftware() const = 0;
			virtual bool CanRenderWindowed() const = 0;
			virtual bool SupportsHardwareTransfomations() const = 0;
			virtual bool IsDepthStencilFormatSupported(DEPTHSTENCILFORMAT format) const = 0;
		};

		Mode();
		Mode(const Mode& other);
		virtual ~Mode();
		Mode& operator=(const Mode& other);

		virtual void* Unknown1() const = 0;
		virtual int GetIndex() const = 0;
		virtual unsigned int GetWidth() const = 0;
		virtual unsigned int GetHeight() const = 0;
		virtual bool Is32Bit() const = 0;
		virtual bool Is16Bit() const = 0;
		virtual unsigned int GetRefreshRate() const = 0;
		virtual Device* GetDevice(int index) = 0;
	};

	TRenderAdapter();
	virtual ~TRenderAdapter();
	virtual int GetIndex() = 0;
	virtual const TCString& GetDriver() = 0;
	virtual const TCString& GetDescription() = 0;
	virtual unsigned int GetProductID() = 0;
	virtual unsigned int GetVersion() = 0;
	virtual unsigned int GetSubVersion() = 0;
	virtual unsigned int GetBuild() = 0;
	virtual const Identifier* GetIdentifier() = 0;
	// Devices per mode (each mode has the same set).
	virtual int GetNumSupportedDevices() = 0;

	TNodeList<Mode>* GetModeList();

private:
	TNodeList<Mode> m_oModes;
};

JPOG_ASSERT_SIZE(TRenderAdapter::Mode::Device, 0x10);
JPOG_ASSERT_SIZE(TRenderAdapter::Mode, 0x10);
JPOG_ASSERT_SIZE(TRenderAdapter, 0x20);

} // namespace Toshi
