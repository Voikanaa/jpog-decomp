#include "game/AGraphHudElement.h"
#include "game/GuiSystem.h"
#include "render/FakeRenderer.h"
#include "toshi/render/TSpriteShader.h"

#include <cstring>
#include <doctest/doctest.h>
#include <limits>
#include <string>

using jpog::test::FakeTexture;
using jpog::test::GuiSystem;

namespace
{

constexpr auto TEXTURE_FACTORY = static_cast<Toshi::TRenderInterface::SYSRESOURCES>(0x12);
constexpr int HEIGHT = 64;
constexpr int PITCH_MARGIN = 8;

class GraphRenderer : public jpog::test::FakeRenderer
{
public:
	GraphRenderer()
	{
		IncRefCount(nullptr); // so that nothing deletes it
		REQUIRE(CreateSystemResources());
		static jpog::test::FakeClass<jpog::test::FakeSpriteShader> s_oClass("TGraphShader", Toshi::TShader::m_sClass);
		CreateResource(&s_oClass, "SHSPRITE", GetSystemResource(SYSRESOURCE_SHADERS));
	}
};

struct GraphFixture
{
	GraphFixture()
	{
		jpog::test::g_oStates.renderer = &m_oRenderer;
		m_oGui.m_pAccess->CreateTextures(m_oRenderer);
	}
	~GraphFixture()
	{
		// A graph doesn't destroy the first texture.
		PGUITRTextureFactory* textures = m_oGui.GetSystem().GetTextureFactory();
		if (textures->GetTextureCount() > 0)
			textures->DestroyTexture(0);
	}

	// The texture of a graph, with pixels that the graph can lock.
	FakeTexture& OpenTexture()
	{
		auto* texture = static_cast<FakeTexture*>(m_oRenderer.GetSystemResource(TEXTURE_FACTORY)->Child());
		texture->m_iPitch = 4 * texture->m_iWidth + PITCH_MARGIN;
		texture->m_aPixels.assign(static_cast<std::size_t>(texture->m_iPitch * texture->m_iHeight), 0xEE);
		return *texture;
	}

	GraphRenderer m_oRenderer;
	GuiSystem m_oGui;
};

unsigned int GetPixel(const FakeTexture& texture, int x, int y)
{
	unsigned int pixel;
	std::memcpy(&pixel, texture.m_aPixels.data() + y * texture.m_iPitch + 4 * x, 4);
	return pixel;
}

// The row of the curve in each column, or -1.
std::vector<int> GetCurve(const FakeTexture& texture)
{
	std::vector<int> rows(static_cast<std::size_t>(texture.m_iWidth), -1);
	for (int y = 0; y < texture.m_iHeight; ++y)
	{
		for (int x = 0; x < texture.m_iWidth; ++x)
		{
			if (GetPixel(texture, x, y) == 0xFFFFFFFF)
				rows[static_cast<std::size_t>(x)] = y;
		}
	}
	return rows;
}

} // namespace

TEST_SUITE("AGraphHudElement")
{
	TEST_CASE("draws its samples as a curve")
	{
		GraphFixture fixture;
		auto* graph = new AGraphHudElement();
		graph->SetSamples(3); // rounded up
		graph->SetRange(-1.0f, 3.0f);
		CHECK(graph->Init());
		fixture.m_oGui.GetSystem().AddHudElement(graph);
		CHECK(graph->GetWidth() == 4);
		CHECK(graph->GetHeight() == HEIGHT);
		FakeTexture& texture = fixture.OpenTexture();
		CHECK(texture.GetAddressMode() == Toshi::TTextureResource::ADDRESSMODE_CLAMP);

		for (const float sample : {9.0f, -1.0f, 1.0f, 2.99f, 3.0f})
			graph->PushSample(sample); // the first one is gone after the last
		graph->Refresh();
		CHECK(texture.m_iLocks == 0);
		// 64 rows for 4: 16 for each 1. The highest value is beyond the top row.
		CHECK(GetCurve(texture) == std::vector<int>{63, 31, 0, 0});
		CHECK(GetPixel(texture, 1, 0) == 0xFFCCCCCC);
		CHECK(GetPixel(texture, 1, 1) == 0x3F000000);
		CHECK(GetPixel(texture, 1, 63) == 0xFFCCCCCC);
		CHECK(GetPixel(texture, 4, 1) == 0xEEEEEEEE); // beyond the row

		graph->PushSample(-100.0f); // the bottom
		graph->PushSample(std::numeric_limits<float>::infinity());
		graph->PushSample(-std::numeric_limits<float>::infinity());
		graph->PushSample(0.99f);
		graph->Refresh();
		CHECK(GetCurve(texture) == std::vector<int>{63, 0, 0, 32});
	}

	TEST_CASE("powers of two stay as they are")
	{
		AGraphHudElement graph;
		for (const auto& [count, width] : {std::pair{1, 1}, {2, 2}, {3, 4}, {4, 4}, {5, 8}, {64, 64}, {65, 128}})
		{
			graph.SetSamples(count);
			CHECK(graph.GetWidth() == width);
		}
	}

	TEST_CASE("is painted at the end, while it is shown")
	{
		GraphFixture fixture;
		auto* graph = new AGraphHudElement();
		graph->SetSamples(16);
		graph->Init();
		fixture.m_oGui.GetSystem().AddHudElement(graph);
		graph->SetPosition(10, 20);
		graph->SetSize(1, 1);
		Toshi::TGUIRectangle place;
		graph->GetBBox(place);
		CHECK(place.iX == 10);
		CHECK(place.iY == 20);
		CHECK(place.iWidth == 16);
		CHECK(place.iHeight == HEIGHT);

		const std::string picture = " picture AMiniMap ffffffff 10 20 16 64 1 1";
		const std::string log = fixture.m_oGui.m_oGui.Paint(0.0f);
		CHECK(log.find(picture) != std::string::npos);
		CHECK(log.find(picture) == log.rfind(picture));
		graph->SetVisible(false);
		CHECK(fixture.m_oGui.m_oGui.Paint(0.0f).find(picture) == std::string::npos);
	}
}
