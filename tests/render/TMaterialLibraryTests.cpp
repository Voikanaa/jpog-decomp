#include "render/FakeRenderer.h"
#include "render/GameFiles.h"
#include "render/OriginalRender.h"

#include <algorithm>
#include <cstdint>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;
namespace fs = std::filesystem;

namespace
{

constexpr unsigned int INVALID_HANDLE = 0xFFFFFFFF;
constexpr int SPRITE_SHADER = 4;

void Add(std::string& data, std::uint64_t value, int bytes)
{
	for (int i = 0; i < bytes; ++i)
		data.push_back(static_cast<char>(value >> (8 * i) & 0xFF));
}

// A library with two textures, a skin material "brick" with both and a sprite material "cursor" with the second.
std::string MakeLibrary()
{
	std::string data = "TML1";
	Add(data, 0, 4);
	Add(data, 2, 4);
	for (unsigned int i = 0; i < 2; ++i)
	{
		for (const unsigned int value : {i, 4u})
			Add(data, value, 4);
		Add(data, i == 0 ? 0u : 2u, 2); // flags
		Add(data, 0, 6);
		Add(data, 2, 2); // format
		Add(data, 2, 2); // width
		Add(data, 1, 2); // height
		Add(data, 0, 6);
		Add(data, 0x12345678 + i, 4);
	}
	Add(data, 2, 4);
	for (std::string name : {"brick", "Cursor"})
	{
		name.resize(32);
		data += name;
	}
	for (const unsigned int value : {0u, 0x00020005u, 0u, 1u}) // blend mode 1, material flag 1
		Add(data, value, 4);
	for (const unsigned int value : {0u, 0x00014000u, 1u})
		Add(data, value, 4);
	return data;
}

} // namespace

TEST_SUITE("TMaterialLibrary")
{
	TEST_CASE("loading and unloading")
	{
		const fs::path folder = fs::temp_directory_path() / "jpog_material_library_test";
		fs::create_directories(folder);
		const auto write = [&](const std::string& file, const std::string& data)
		{
			std::ofstream(folder / file, std::ios::binary)
			    .write(data.data(), static_cast<std::streamsize>(data.size()));
		};
		const std::string library = MakeLibrary();
		write("good.tml", library);
		{
			const LocalFiles files(folder);
			FakeRenderer renderer;
			REQUIRE(renderer.CreateSystemResources());
			renderer.CreateMaterialLibraryManager();
			TMaterialLibraryManager& manager = *renderer.GetMaterialLibraryManager();
			auto* sprites = static_cast<TShader*>(renderer.CreateResource(&s_oSpriteShaderClass, "SHSPRITE", nullptr));
			manager.SetShader(SPRITE_SHADER, sprites);

			const unsigned int handle = manager.LoadMaterialLibrary("local:good.tml");
			REQUIRE(handle != INVALID_HANDLE);
			auto* brick = static_cast<TSkinMaterial*>(manager.GetMaterial("BRICK"));
			REQUIRE(brick != manager.GetInvalidMaterial());
			CHECK(brick->GetNumTextures() == 2);
			CHECK(brick->GetBlendMode() == 1);
			CHECK(brick->GetFlags() == 3);
			CHECK(brick->m_apTextures[0]->GetWidth() == 2);
			auto* cursor = static_cast<TSpriteMaterial*>(manager.GetMaterial("cursor"));
			CHECK(cursor->m_pTexture == brick->m_apTextures[1]);
			CHECK(cursor->m_pTexture->GetAddressMode() == TTextureResource::ADDRESSMODE_CLAMP);
			CHECK(manager.GetMaterial("nothing") == manager.GetInvalidMaterial());

			manager.UnloadMaterialLibrary(handle);
			CHECK(manager.GetMaterial("brick") == manager.GetInvalidMaterial());
			CHECK(brick->IsDying());
			renderer.FlushDyingResources();

			// Every broken file fails and leaves nothing behind.
			const int resources = renderer.GetResourceTree()->Count();
			CHECK(manager.LoadMaterialLibrary("local:missing.tml") == INVALID_HANDLE);
			for (std::size_t length = 0; length < library.size(); length += 7)
			{
				INFO("length ", length);
				write("short.tml", library.substr(0, length));
				CHECK(manager.LoadMaterialLibrary("local:short.tml") == INVALID_HANDLE);
				renderer.FlushDyingResources();
				CHECK(renderer.GetResourceTree()->Count() == resources);
			}
			std::string wrongIndex = library;
			wrongIndex.back() = 1; // the last texture index becomes 0x01000001
			write("index.tml", wrongIndex);
			CHECK(manager.LoadMaterialLibrary("local:index.tml") == INVALID_HANDLE);
			renderer.DestroyMaterialLibraryManager();
		}
		fs::remove_all(folder);
	}
}

#if JPOG_HAS_ORIGINAL_MODULES

namespace
{

unsigned int Position(TResource* resource)
{
	unsigned int position = 0;
	for (TResource* first = resource->Parent()->Child(); first != resource; first = first->Next())
		++position;
	return position;
}

// The libraries' materials in the order they were made, with their textures' positions.
std::vector<std::string> DescribeMaterials(TShader* skin, TShader* sprite)
{
	std::vector<std::string> lines;
	for (TShader* shader : {skin, sprite})
	{
		TResource* resource = shader->Child();
		for (; resource != nullptr; resource = resource->Next() == shader->Child() ? nullptr : resource->Next())
		{
			auto* material = static_cast<TMaterial*>(resource);
			std::string line = std::string(material->GetName()) + " flags " + std::to_string(material->GetFlags()) +
			                   " textures " + std::to_string(material->GetNumTextures());
			const auto addTexture = [&](TTextureResource* texture)
			{
				line += texture == nullptr
				            ? " none"
				            : " " + std::to_string(Position(texture)) + "/" + std::to_string(texture->GetAddressMode());
			};
			if (shader == skin)
			{
				for (TTextureResource* texture : static_cast<TSkinMaterial*>(material)->m_apTextures)
					addTexture(texture);
			}
			else
				addTexture(static_cast<TSpriteMaterial*>(material)->m_pTexture);
			lines.push_back(line);
		}
	}
	return lines;
}

std::vector<std::string> MaterialNames(const fs::path& path)
{
	std::ifstream in(path, std::ios::binary);
	const std::string data{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
	const auto number = [&](std::size_t offset)
	{
		unsigned int value = 0;
		if (offset + 4 <= data.size())
			std::memcpy(&value, data.data() + offset, 4);
		return value;
	};
	std::size_t offset = 12;
	for (unsigned int textures = number(8); textures > 0; --textures)
		offset += 0x1C + number(offset + 4);
	std::vector<std::string> names;
	const unsigned int count = number(offset);
	for (unsigned int i = 0; i < count; ++i)
		names.push_back(data.substr(offset + 4 + i * 32, 32).c_str());
	return names;
}

} // namespace

TEST_SUITE("TMaterialLibrary (differential)" * doctest::skip(RenderInterfaceMissing()))
{
	TEST_CASE("the game's libraries")
	{
		const fs::path folder = OriginalModuleDirectory() / "Data";
		std::vector<fs::path> paths;
		if (fs::is_directory(folder))
		{
			for (const auto& entry : fs::recursive_directory_iterator(folder))
			{
				if (entry.path().extension() == ".tml")
					paths.push_back(entry.path());
			}
		}
		if (paths.empty())
		{
			MESSAGE("no .tml files, skipped");
			return;
		}

		const LocalFiles files(folder);
		const OriginalLocalFiles originalFiles(folder);
		alignas(void*) unsigned char memory[sizeof(TRenderInterface)] = {};
		OriginalRender<Method<void>>("??0TRenderInterface@Toshi@@QAE@XZ")(memory);
		{
			// Both get the same fakes; our functions work on the original renderer, because its layout is ours.
			auto& original = *reinterpret_cast<TRenderInterface*>(memory);
			FakeRenderer ours;
			TShader* shaders[2][2];
			int side = 0;
			for (TRenderInterface* renderer : {&original, static_cast<TRenderInterface*>(&ours)})
			{
				TResource** system = reinterpret_cast<TResource**>(reinterpret_cast<unsigned char*>(renderer) + 0x20);
				system[TRenderInterface::SYSRESOURCE_TEXTUREFACTORY] =
				    renderer->CreateResource(&s_oTextureFactoryClass, "TextureFactory", nullptr);
				shaders[side][0] =
				    static_cast<TShader*>(renderer->CreateResource(&s_oSkinShaderClass, "SHSKIN", nullptr));
				shaders[side][1] =
				    static_cast<TShader*>(renderer->CreateResource(&s_oSpriteShaderClass, "SHSPRITE", nullptr));
				renderer->GetMaterialLibraryManager()->SetShader(0, shaders[side][0]);
				renderer->GetMaterialLibraryManager()->SetShader(SPRITE_SHADER, shaders[side][1]);
				++side;
			}
			const auto load = OriginalRender<Method<unsigned int, const char*>>(
			    "?LoadMaterialLibrary@TMaterialLibraryManager@Toshi@@QAEIPBD@Z");
			const auto unload = OriginalRender<Method<void, unsigned int>>(
			    "?UnloadMaterialLibrary@TMaterialLibraryManager@Toshi@@QAEXI@Z");
			const auto getMaterial = OriginalRender<Method<TMaterial*, const char*>>(
			    "?GetMaterial@TMaterialLibraryManager@Toshi@@QAEPAVTMaterial@2@PBD@Z");
			TMaterialLibraryManager* manager = original.GetMaterialLibraryManager();
			TMaterialLibraryManager* ourManager = ours.GetMaterialLibraryManager();

			std::vector<std::string> failed;
			for (const fs::path& path : paths)
			{
				const std::string name = "local:" + fs::relative(path, folder).string();
				INFO(name);
				s_aLog.clear();
				const unsigned int ourHandle = ourManager->LoadMaterialLibrary(name.c_str());
				const std::vector<std::string> ourLog = s_aLog;
				if (ourHandle == INVALID_HANDLE)
				{
					failed.push_back(path.filename().string()); // by its code, the original crashes on these
					ours.FlushDyingResources();
					continue;
				}
				s_aLog.clear();
				const unsigned int handle = load(manager, name.c_str());
				REQUIRE(handle != INVALID_HANDLE);
				REQUIRE(s_aLog == ourLog);
				REQUIRE(DescribeMaterials(shaders[0][0], shaders[0][1]) ==
				        DescribeMaterials(shaders[1][0], shaders[1][1]));

				const std::vector<std::string> materials = MaterialNames(path);
				CHECK(!materials.empty());
				for (const std::string& material : materials)
				{
					TMaterial* a = getMaterial(manager, material.c_str());
					TMaterial* b = ourManager->GetMaterial(material.c_str());
					REQUIRE(a != nullptr);
					REQUIRE(b != nullptr);
					CHECK(Position(a) == Position(b));
				}
				CHECK(getMaterial(manager, "no such material") == nullptr);
				CHECK(ourManager->GetMaterial("no such material") == nullptr);

				unload(manager, handle);
				ourManager->UnloadMaterialLibrary(ourHandle);
				original.FlushDyingResources();
				ours.FlushDyingResources();
				REQUIRE(shaders[0][0]->Child() == nullptr);
				REQUIRE(original.GetResourceTree()->Count() == ours.GetResourceTree()->Count());
			}
			std::sort(failed.begin(), failed.end());
			CHECK(failed == std::vector<std::string>{"gui_FrontEnd.tml", "gui_FrontEnd16.tml", "gui_Japanese.tml"});

			// Our objects have to be freed by our kernel.
			for (TResource* resource : {shaders[0][0]->Next()->Next(), static_cast<TResource*>(shaders[0][0]),
			                            static_cast<TResource*>(shaders[0][1])})
				original.DestroyResource(resource);
			original.FlushDyingResources();
			CHECK(original.GetResourceTree()->Count() == 0);
		}
		OriginalRender<Method<void>>("??1TRenderInterface@Toshi@@UAE@XZ")(memory);
	}
}

#endif
