#include "game/AGUIMatLibPicture.h"
#include "game/AOptionLogic.h"
#include "game/AOptions.h"
#include "game/SwitchShaders.h"
#include "game/TestParkState.h"
#include "render/FakeRenderer.h"
#include "render/GameFiles.h"
#include "toshi/gui/TGUIScreen.h"

#include <cstdint>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{

constexpr int SPRITE_SHADER = 4; // in the manager of the libraries

struct Rectangle
{
	const Toshi::TMaterial* m_pMaterial;
	std::vector<float> m_aValues;
};

// Remembers what it draws.
class RectangleShader : public jpog::test::FakeSpriteShader
{
public:
	void SetMaterial(Toshi::TSpriteMaterial* material) override { m_pMaterial = material; }
	void RenderTexturedRectangle(float x0, float y0, float x1, float y1, float z, float u0, float v0, float u1,
	                             float v1) override
	{
		m_aRectangles.push_back({m_pMaterial, {x0, y0, x1, y1, z, u0, v0, u1, v1}});
	}

	const Toshi::TMaterial* m_pMaterial = nullptr;
	std::vector<Rectangle> m_aRectangles;
};

class ModernRenderer : public jpog::test::FakeRenderer
{
public:
	bool Supports32BitTextures() override { return true; }
};

void Add(std::string& data, std::uint64_t value, int bytes)
{
	for (int i = 0; i < bytes; ++i)
		data.push_back(static_cast<char>(value >> (8 * i) & 0xFF));
}

// A library with a texture as wide as `width` and the six sprite materials "<name>_1" to "<name>_6" with it.
std::string MakeLibrary(const std::string& name, unsigned int width)
{
	std::string data = "TML1";
	Add(data, 0, 4);
	Add(data, 1, 4);
	Add(data, 0, 4);
	Add(data, width * 2, 4); // bytes
	Add(data, 0, 8);
	Add(data, 2, 2); // format
	Add(data, width, 2);
	Add(data, 1, 2); // height
	Add(data, 0, 6);
	data.append(width * 2, 'x');
	Add(data, 6, 4);
	for (int i = 1; i <= 6; ++i)
	{
		std::string material = name + "_" + std::to_string(i);
		material.resize(32);
		data += material;
	}
	for (int i = 0; i < 6; ++i)
	{
		for (const unsigned int value : {0u, 0x00014000u, 0u})
			Add(data, value, 4);
	}
	return data;
}

} // namespace

TEST_SUITE("AGUIMatLibPicture")
{
	TEST_CASE("a picture of six tiles")
	{
		const fs::path folder = fs::temp_directory_path() / "jpog_picture_test";
		fs::create_directories(folder / "back");
		const auto write = [&](const std::string& file, unsigned int width)
		{
			const std::string data = MakeLibrary("title", width);
			std::ofstream(folder / "back" / file, std::ios::binary)
			    .write(data.data(), static_cast<std::streamsize>(data.size()));
		};
		write("title.tml", 2);
		write("title16.tml", 4);
		{
			const jpog::test::LocalFiles files(folder);
			AOptions options;
			options.PutOption("ScreenDepth", 32);
			ModernRenderer renderer;
			jpog::test::UseSwitchShaders();
			REQUIRE(renderer.CreateSystemResources());
			renderer.CreateMaterialLibraryManager();
			static jpog::test::FakeClass<RectangleShader> s_oShaderClass("TRectangleShader", Toshi::TShader::m_sClass);
			auto* shader = static_cast<RectangleShader*>(renderer.CreateResource(&s_oShaderClass, "SHSPRITE", nullptr));
			Toshi::TMaterialLibraryManager& manager = *renderer.GetMaterialLibraryManager();
			manager.SetShader(SPRITE_SHADER, shader);
			Toshi::TGUIScreen screen;
			screen.SetSize(1276, 447); // twice as wide as the picture
			jpog::test::g_pGuiScreen = &screen;

			AGUIMatLibPicture picture;
			picture.Create(shader);
			picture.SetFile("local:back/title.tml");
			picture.Render(); // not loaded yet
			CHECK(shader->m_aRectangles.empty());
			picture.Cache();
			picture.Render();
			REQUIRE(shader->m_aRectangles.size() == 6);
			CHECK(shader->m_aRectangles[1].m_aValues ==
			      std::vector<float>{509.5f, -0.5f, 1021.5f, 255.5f, -10.0f, 0.0f, 0.0f, 1.0f, 1.0f});
			CHECK(shader->m_aRectangles[5].m_aValues ==
			      std::vector<float>{1019.5f, 254.5f, 1275.5f, 446.5f, -10.0f, 0.0f, 0.0f, 1.0f, 0.75f});
			const auto getTextureWidth = [&]
			{ return static_cast<Toshi::TSpriteMaterial*>(manager.GetMaterial("title_6"))->m_pTexture->GetWidth(); };
			CHECK(shader->m_aRectangles[5].m_pMaterial == manager.GetMaterial("title_6"));
			CHECK(getTextureWidth() == 2);

			// With 16 bits.
			picture.Flush();
			CHECK(manager.GetMaterial("title_6") == manager.GetInvalidMaterial());
			options.PutOption("ScreenDepth", 16);
			picture.Cache();
			CHECK(getTextureWidth() == 4);

			picture.SetFile("");
			CHECK(manager.GetMaterial("title_6") == manager.GetInvalidMaterial());
			CHECK(picture.GetFileName().IsEmpty());
			shader->m_aRectangles.clear();
			picture.Render();
			CHECK(shader->m_aRectangles.empty());
			jpog::test::g_pGuiScreen = nullptr;
		}
		fs::remove_all(folder);
	}
}
