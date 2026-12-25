#pragma once

// A graphics card with three modes: 640x480 with 16 and 32 bits and 1024x768 with 32 bits.

#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TRenderAdapter.h"

namespace jpog::test
{

class FakeAdapterDevice : public Toshi::TRenderAdapter::Mode::Device
{
public:
	FakeAdapterDevice(Toshi::TRenderAdapter::Mode* mode, bool software) : m_pMode(mode), m_bSoftware(software) {}
	Toshi::TRenderAdapter::Mode* GetMode() const override { return m_pMode; }
	int GetIndex() const override { return 0; }
	const char* GetTypeString() const override { return m_bSoftware ? "REF" : "HAL"; }
	bool IsSoftware() const override { return m_bSoftware; }
	bool CanRenderWindowed() const override { return m_pMode->Is32Bit(); }
	bool SupportsHardwareTransfomations() const override { return !m_bSoftware; }
	bool IsDepthStencilFormatSupported(DEPTHSTENCILFORMAT format) const override
	{
		return format == DEPTHSTENCILFORMAT_D16_S0 || format == DEPTHSTENCILFORMAT_D24_S8;
	}

private:
	Toshi::TRenderAdapter::Mode* m_pMode;
	bool m_bSoftware;
};

class FakeAdapterMode : public Toshi::TRenderAdapter::Mode
{
public:
	FakeAdapterMode(int index, unsigned int width, unsigned int height, bool is32Bit)
	    : m_iIndex(index), m_uiWidth(width), m_uiHeight(height), m_bIs32Bit(is32Bit),
	      m_aDevices{{this, true}, {this, false}}
	{
	}
	Toshi::TRenderAdapter* GetAdapter() const override { return nullptr; }
	int GetIndex() const override { return m_iIndex; }
	unsigned int GetWidth() const override { return m_uiWidth; }
	unsigned int GetHeight() const override { return m_uiHeight; }
	bool Is32Bit() const override { return m_bIs32Bit; }
	bool Is16Bit() const override { return !m_bIs32Bit; }
	unsigned int GetRefreshRate() const override { return 60; }
	Device* GetDevice(int index) override { return &m_aDevices[index]; }

private:
	int m_iIndex;
	unsigned int m_uiWidth;
	unsigned int m_uiHeight;
	bool m_bIs32Bit;
	FakeAdapterDevice m_aDevices[2];
};

class FakeAdapter : public Toshi::TRenderAdapter
{
public:
	FakeAdapter()
	{
		GetModeList()->InsertTail(new FakeAdapterMode(0, 640, 480, false));
		GetModeList()->InsertTail(new FakeAdapterMode(1, 640, 480, true));
		GetModeList()->InsertTail(new FakeAdapterMode(2, 1024, 768, true));
	}
	int GetIndex() override { return 0; }
	const Toshi::TCString& GetDriver() override { return m_oDriver; }
	const Toshi::TCString& GetDescription() override { return m_oDescription; }
	unsigned int GetProductID() override { return 1; }
	unsigned int GetVersion() override { return 2; }
	unsigned int GetSubVersion() override { return 3; }
	unsigned int GetBuild() override { return 4; }
	const Identifier* GetIdentifier() override { return &m_oIdentifier; }
	int GetNumSupportedDevices() override { return 2; }

private:
	Toshi::TCString m_oDriver{"driver.dll"};
	Toshi::TCString m_oDescription{"A card"};
	Identifier m_oIdentifier{5, 6, 7, {8}};
};

} // namespace jpog::test
