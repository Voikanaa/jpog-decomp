#include "render/FakeRenderer.h"
#include "render/GameFiles.h"
#include "render/OriginalRender.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;
using Device = TRenderAdapter::Mode::Device;

namespace
{

class FakeMode;

class FakeDevice : public Device
{
public:
	FakeDevice(TRenderAdapter::Mode* mode, bool software) : m_pMode(mode), m_bSoftware(software) {}
	TRenderAdapter::Mode* GetMode() const override { return m_pMode; }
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
	TRenderAdapter::Mode* m_pMode;
	bool m_bSoftware;
};

class FakeMode : public TRenderAdapter::Mode
{
public:
	FakeMode(int index, unsigned int width, unsigned int height, bool is32Bit)
	    : m_iIndex(index), m_uiWidth(width), m_uiHeight(height), m_bIs32Bit(is32Bit),
	      m_aDevices{{this, true}, {this, false}}
	{
	}
	TRenderAdapter* GetAdapter() const override { return nullptr; }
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
	FakeDevice m_aDevices[2];
};

class FakeAdapter : public TRenderAdapter
{
public:
	FakeAdapter()
	{
		GetModeList()->InsertTail(new FakeMode(0, 640, 480, false));
		GetModeList()->InsertTail(new FakeMode(1, 640, 480, true));
		GetModeList()->InsertTail(new FakeMode(2, 1024, 768, true));
	}
	int GetIndex() override { return 0; }
	const TCString& GetDriver() override { return m_oDriver; }
	const TCString& GetDescription() override { return m_oDescription; }
	unsigned int GetProductID() override { return 1; }
	unsigned int GetVersion() override { return 2; }
	unsigned int GetSubVersion() override { return 3; }
	unsigned int GetBuild() override { return 4; }
	const Identifier* GetIdentifier() override { return &m_oIdentifier; }
	int GetNumSupportedDevices() override { return 2; }

private:
	TCString m_oDriver{"driver.dll"};
	TCString m_oDescription{"A card"};
	Identifier m_oIdentifier{5, 6, 7, {8}};
};

} // namespace

TEST_SUITE("TRenderInterface")
{
	TEST_CASE("life cycle")
	{
		FakeRenderer renderer;
		CHECK(TRenderInterface::GetRenderer() == &renderer);
		CHECK_FALSE(renderer.IsCreated());
		CHECK(renderer.Create(nullptr));
		CHECK(renderer.IsCreated());
		TRenderContext* context = renderer.GetCurrentRenderContext();
		REQUIRE(context != nullptr);
		CHECK(&context->GetRenderer() == &renderer);
		CHECK(renderer.SetCurrentRenderContext(nullptr) == context);
		CHECK(renderer.CreateDisplay(nullptr));
		CHECK(renderer.IsDisplayCreated());
		renderer.BeginScene();
		renderer.BeginScene();
		CHECK(renderer.GetRenderFrameCount() == 2);
		CHECK(renderer.DestroyDisplay());
		CHECK_FALSE(renderer.IsDisplayCreated());
		CHECK(renderer.Destroy());
		CHECK_FALSE(renderer.IsCreated());
		CHECK(renderer.GetCurrentRenderContext() == nullptr);
	}

	TEST_CASE("system resources")
	{
		FakeRenderer renderer;
		REQUIRE(renderer.CreateSystemResources());
		CHECK(renderer.FindResource("Shaders/SHSKIN", nullptr) ==
		      renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSKIN));
		CHECK(renderer.FindResource("Storage\\Textures", nullptr) ==
		      renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTURES));
		auto* skin = static_cast<TVertexFactoryResourceInterface*>(
		    renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_VFSKIN));
		CHECK(skin->GetVertexFormat()->m_aStreams[0].uiVertexSize == 0x28);
		CHECK(skin->GetMaxStaticVertices() == 11000);

		s_aLog.clear();
		renderer.FlushShaders(); // nothing outside of a scene
		CHECK(s_aLog.empty());

		renderer.CreateMaterialLibraryManager();
		TMaterial* invalid = renderer.GetMaterialLibraryManager()->GetInvalidMaterial();
		REQUIRE(invalid != nullptr);
		CHECK(invalid->GetNumTextures() == 4);
		CHECK(renderer.GetMaterialLibraryManager()->GetMaterial("anything") == invalid);
		renderer.DestroyMaterialLibraryManager();
		CHECK(invalid->IsDying());
		renderer.Update(0.0f);

		renderer.DestroyShaders();
		CHECK(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS)->IsDying());
	}

	TEST_CASE("devices")
	{
		FakeRenderer renderer;
		renderer.GetAdapterList()->InsertTail(new FakeAdapter());
		TRenderInterface::DisplayParams params{640, 480, 32, Device::DEPTHSTENCILFORMAT_D24_S8, false};
		const Device* device = renderer.FindDevice(&params);
		REQUIRE(device != nullptr);
		CHECK_FALSE(device->IsSoftware());
		CHECK(device->GetMode()->GetIndex() == 1);
		params.uiColourDepth = 16;
		CHECK(renderer.FindDevice(&params)->GetMode()->GetIndex() == 0);
		params.bWindowed = true;
		CHECK(renderer.FindDevice(&params) == nullptr);
		params = {1024, 768, 32, Device::DEPTHSTENCILFORMAT_D32_S0, false};
		CHECK(renderer.FindDevice(&params) == nullptr);
	}

	TEST_CASE("DumpStats")
	{
		const auto folder = std::filesystem::temp_directory_path() / "jpog_dump_stats_test";
		std::filesystem::create_directories(folder);
		{
			const LocalFiles files(folder);
			TFileManager::GetFileManager()->SetSystemPath("local");
			FakeRenderer renderer;
			renderer.GetAdapterList()->InsertTail(new FakeAdapter());
			renderer.DumpStats();
		}
		std::ifstream in(folder / "TRenderInterface.txt", std::ios::binary);
		const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
		in.close();
		CHECK(text.find("object [\"TRenderInterface\"] Version : 1.0\r\n") != std::string::npos);
		CHECK(text.find("  Driver      : driver.dll\r\n") != std::string::npos);
		CHECK(text.find("  GUID        : 5-6-7-8\r\n  Supports 3 modes:\r\n") != std::string::npos);
		CHECK(text.find("    Mode 2: 1024x768 , 60hz") != std::string::npos);
		CHECK(text.find("Modes : \"D16_S0\" \"D24_S8\" \r\n") != std::string::npos);
		std::filesystem::remove_all(folder);
	}

	TEST_CASE("colours and depth formats")
	{
		CHECK(TRenderInterface::MakeRGBA(1, 2, 3, 4) == 0x04010203);
		CHECK(TRenderInterface::MakeRGBA(1u, 2u, 3u, 4u) == 0x04010203);
		CHECK(TRenderInterface::MakeRGBA(1.0f, 0.5f, 0.0f, 1.0f) == 0xFFFF7F00);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

TEST_SUITE("TRenderInterface (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("construction")
	{
		alignas(void*) unsigned char original[sizeof(TRenderInterface)] = {};
		OriginalRender<Method<void>>("??0TRenderInterface@Toshi@@QAE@XZ")(original);
		const auto* theirs = reinterpret_cast<const TRenderInterface*>(original);
		{
			FakeRenderer ours;
			CHECK(std::memcmp(&theirs->GetLightDirectionMatrix(), &ours.GetLightDirectionMatrix(), sizeof(TMatrix44)) ==
			      0);
			CHECK(std::memcmp(&theirs->GetLightColourMatrix(), &ours.GetLightColourMatrix(), sizeof(TMatrix44)) == 0);
			// Up to the system resources, without the virtual function table and the padding at 0xB.
			const auto* bytes = reinterpret_cast<const unsigned char*>(&ours);
			CHECK(std::memcmp(original + 4, bytes + 4, 0xB - 4) == 0);
			CHECK(std::memcmp(original + 0xC, bytes + 0xC, 0x6C - 0xC) == 0);

			using Format = Device::DEPTHSTENCILFORMAT;
			const auto makeFormat = OriginalRender<Method<Format, unsigned int, unsigned int>>(
			    "?MakeDepthStencilFormat@TRenderInterface@Toshi@@QAE?AW4DEPTHSTENCILFORMAT@Device@Mode@TRenderAdapter@"
			    "2@II@"
			    "Z");
			for (unsigned int depth = 0; depth < 40; ++depth)
			{
				for (unsigned int stencil = 0; stencil < 10; ++stencil)
					CHECK(makeFormat(original, depth, stencil) == ours.MakeDepthStencilFormat(depth, stencil));
			}
			CHECK(OriginalRender<Method<float>>("?GetScreenAspectRatio@TRenderInterface@Toshi@@UAEMXZ")(original) ==
			      ours.GetScreenAspectRatio());
			CHECK(OriginalRender<Method<float>>("?GetPixelAspectRatio@TRenderInterface@Toshi@@UAEMXZ")(original) ==
			      ours.GetPixelAspectRatio());
		}
		OriginalRender<Method<void>>("??1TRenderInterface@Toshi@@UAE@XZ")(original);
	}

	TEST_CASE("MakeRGBA")
	{
		using MakeRGBA = unsigned int(__stdcall*)(float, float, float, float);
		const auto original = OriginalRender<MakeRGBA>("?MakeRGBA@TRenderInterface@Toshi@@SGIMMMM@Z");
		const GamePrecisionScope precision;
		for (int i = -300; i < 600; ++i)
		{
			const float value = static_cast<float>(i) / 256.0f;
			CHECK(original(value, 0.3f, value * 0.5f, 1.0f) ==
			      TRenderInterface::MakeRGBA(value, 0.3f, value * 0.5f, 1.0f));
		}
	}
}

#endif
