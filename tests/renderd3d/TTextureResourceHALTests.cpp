#include "render/GameFiles.h"
#include "renderd3d/D3DRenderer.h"
#include "toshi/renderd3d/TTextureResourceHAL.h"

#include <algorithm>
#include <cstdlib>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace jpog::test;
using namespace Toshi;

namespace
{

// A texture factory of the original or of ours, on its own renderer.
class TextureSide
{
public:
	explicit TextureSide(bool original, std::size_t padding = 0) : m_bOriginal(original)
	{
		m_oRenderer.GetFakeDevice().m_uiTexturePadding = padding;
		m_oRenderer.CreateSystemResources();
		const TClass* factory = &TTextureFactoryHAL::m_sClass;
		if (original)
		{
			REQUIRE(OriginalModule::TRenderD3DInterface().IsLoaded());
			SetOriginalInterface(&m_oRenderer);
			using Find = const TClass*(__stdcall*)(const char*, const TClass*);
			factory = OriginalModule::Kernel().Get<Find>("?Find@TClass@Toshi@@SGPBV12@PBDPBV12@@Z")(
			    "TTextureFactoryHAL", nullptr);
			REQUIRE(factory != nullptr);
		}
		m_pFactory = static_cast<TTextureFactory*>(m_oRenderer.CreateResource(factory, "factory", nullptr));
	}
	~TextureSide()
	{
		m_oRenderer.DestroyResource(m_pFactory);
		m_oRenderer.FlushDyingResources();
		if (m_bOriginal)
			SetOriginalInterface(nullptr);
	}

	TTextureFactory* operator->() const { return m_pFactory; }

private:
	static void SetOriginalInterface(TRenderInterface* renderer)
	{
		*OriginalRender<TRenderInterface**>("?s_Interface@TRenderInterface@Toshi@@0PAV12@A") = renderer;
	}

	bool m_bOriginal;
	D3DRenderer m_oRenderer;
	TTextureFactory* m_pFactory;
};

struct Picture
{
	int iWidth = 0;
	int iHeight = 0;
	jpog::PixelFormat eFormat = {};
	std::vector<std::vector<BYTE>> aLevels;

	bool operator==(const Picture&) const = default;
};

Picture GetPicture(TTextureResource* resource)
{
	Picture picture = {resource->GetWidth(), resource->GetHeight(), {}, {}};
	auto* texture = static_cast<FakeD3DTexture*>(static_cast<TTextureResourceHAL*>(resource)->GetD3DTexture());
	if (texture == nullptr)
		return picture;
	picture.eFormat = texture->GetLevels()[0]->GetFormat();
	for (const FakeSurface* level : texture->GetLevels())
		picture.aLevels.push_back(level->GetPixels());
	return picture;
}

std::string Describe(const Picture& picture)
{
	std::string text = std::to_string(picture.iWidth) + "x" + std::to_string(picture.iHeight) + " format " +
	                   std::to_string(static_cast<unsigned int>(picture.eFormat)) + " levels";
	for (const std::vector<BYTE>& level : picture.aLevels)
		text += " " + std::to_string(std::hash<std::string>()(std::string(level.begin(), level.end())));
	return text;
}

std::vector<std::filesystem::path> FindPictures()
{
	std::vector<std::filesystem::path> found;
	const std::filesystem::path data = std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data";
	if (!std::filesystem::exists(data))
		return found;
	for (const auto& entry : std::filesystem::recursive_directory_iterator(data))
	{
		std::string extension = entry.path().extension().string();
		std::transform(extension.begin(), extension.end(), extension.begin(),
		               [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
		if (extension == ".dds" || extension == ".tga")
			found.push_back(entry.path());
	}
	return found;
}

Bytes ReadAll(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// How far the channels of the pixels of one level are apart.
double GetAverageDifference(const Picture& a, const Picture& b, std::size_t level)
{
	std::vector<BYTE> pixels[2];
	for (int i = 0; i < 2; ++i)
	{
		const Picture& picture = i == 0 ? a : b;
		pixels[i] = picture.aLevels[level];
		if (jpog::IsCompressed(picture.eFormat))
			pixels[i] = jpog::Unpack(picture.eFormat, std::max(static_cast<unsigned int>(picture.iWidth) >> level, 1u),
			                         std::max(static_cast<unsigned int>(picture.iHeight) >> level, 1u), pixels[i]);
	}
	REQUIRE(pixels[0].size() == pixels[1].size());
	int sum = 0;
	for (std::size_t i = 0; i < pixels[0].size(); ++i)
		sum += std::abs(pixels[0][i] - pixels[1][i]);
	return static_cast<double>(sum) / static_cast<double>(pixels[0].size());
}

Bytes MakeRandomPixels(InputGenerator& random, std::size_t size)
{
	Bytes pixels(size);
	for (unsigned char& byte : pixels)
		byte = static_cast<unsigned char>(random.NextInt(0, 255));
	return pixels;
}

} // namespace

TEST_SUITE("TTextureResourceHAL")
{
	TEST_CASE("the game's pictures equal the original's" *
	          doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
	{
		const GamePrecisionScope precision;
		const TextureSide original(true), ours(false);
		int count = 0;
		for (const std::filesystem::path& path : FindPictures())
		{
			INFO(path.string());
			Bytes file = ReadAll(path);
			const auto size = static_cast<unsigned int>(file.size());
			const Picture theirs = GetPicture(original->CreateTextureFromMemory(file.data(), size, 0, 0, 0));
			const Picture mine = GetPicture(ours->CreateTextureFromMemory(file.data(), size, 0, 0, 0));
			REQUIRE_FALSE(theirs.aLevels.empty());
			++count;
			if (!jpog::IsCompressed(theirs.eFormat))
			{
				CHECK_MESSAGE(mine == theirs, Describe(mine), " | ", Describe(theirs));
				continue;
			}
			// The original compresses the mipmaps it makes, and the last ones once more. Ours stay exact.
			REQUIRE(mine.aLevels.size() == theirs.aLevels.size());
			for (std::size_t level = 0; level < mine.aLevels.size(); ++level)
			{
				INFO("level ", level);
				if (mine.eFormat == theirs.eFormat && level + 2 < mine.aLevels.size())
					CHECK(mine.aLevels[level] == theirs.aLevels[level]);
				CHECK(GetAverageDifference(theirs, mine, level) < 10.0);
			}
		}
		CHECK(count > 200);
	}

	TEST_CASE("random pictures equal the original's" * doctest::skip(!OriginalModule::TRenderD3DInterface().IsLoaded()))
	{
		const GamePrecisionScope precision;
		const TextureSide original(true), ours(false);
		InputGenerator random;
		for (int i = 0; i < 400; ++i)
		{
			const unsigned int width = 1u << random.NextInt(0, 6), height = 1u << random.NextInt(0, 6);
			Bytes pixels = MakeRandomPixels(random, std::size_t{width} * height * 4);
			const auto size = static_cast<unsigned int>(pixels.size());
			constexpr unsigned int LAYOUTS[] = {TTextureResourceHAL::FLAG_A1B5G5R5, TTextureResourceHAL::FLAG_A4B4G4R4,
			                                    TTextureResourceHAL::FLAG_A8B8G8R8};
			const unsigned int layout = LAYOUTS[random.NextInt(0, 2)];
			INFO(width, " x ", height, " layout ", layout);
			{
				const Picture theirs =
				    GetPicture(original->CreateTextureFromMemory(pixels.data(), size, layout, width, height));
				const Picture mine =
				    GetPicture(ours->CreateTextureFromMemory(pixels.data(), size, layout, width, height));
				CHECK_MESSAGE(mine == theirs, Describe(mine), " | ", Describe(theirs));
			}
			constexpr TTEXTURERESOURCEFORMAT FORMATS[] = {TEXTUREFORMAT_A8R8G8B8, TEXTUREFORMAT_R8G8B8,
			                                              TEXTUREFORMAT_A1R5G5B5, TEXTUREFORMAT_A4R4G4B4};
			const TTEXTURERESOURCEFORMAT format = FORMATS[random.NextInt(0, 3)];
			INFO("format ", int{format});
			const Picture theirs = GetPicture(original->CreateEx(pixels.data(), size, width, height, 1, format, 1));
			const Picture mine = GetPicture(ours->CreateEx(pixels.data(), size, width, height, 1, format, 1));
			CHECK_MESSAGE(mine == theirs, Describe(mine), " | ", Describe(theirs));
		}
	}

	TEST_CASE("loads a file once, by name")
	{
		const TemporaryFolder folder("jpog_textures");
		Bytes tga(18);
		tga[2] = 2; // uncompressed
		tga[12] = tga[14] = 2;
		tga[16] = 32;
		for (unsigned char i = 0; i < 16; ++i)
			tga.push_back(i);
		folder.Write("a.tga", tga);
		folder.Write("b.ppm", tga);
		const LocalFiles files(folder.Get());
		TFileManager::GetFileManager()->SetSystemPath("local");
		const TextureSide factory(false);

		TTextureResource* texture = factory->CreateTextureFromFile("a.tga", 0);
		CHECK(factory->CreateTextureFromFile("a.tga", 0) == texture);
		CHECK(texture->IsValid());
		CHECK(texture->GetWidth() == 2);
		CHECK(texture->GetHeight() == 2);
		const Picture picture = GetPicture(texture);
		REQUIRE(picture.aLevels.size() == 2);
		CHECK(picture.aLevels[0] == Bytes{8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7}); // upside down
		CHECK(picture.aLevels[1] == Bytes{6, 7, 8, 9});

		TTextureResource::LOCKSTATE lock = {};
		REQUIRE(texture->Lock(lock));
		CHECK(lock.iPitch == 8);
		CHECK(static_cast<unsigned char*>(lock.pBits)[0] == 8);
		texture->Unlock();

		texture->Invalidate();
		CHECK(static_cast<TTextureResourceHAL*>(texture)->GetD3DTexture() == nullptr);
		CHECK(texture->GetWidth() == 2); // loads it again
		CHECK(GetPicture(texture) == picture);

		for (const char* name : {"b.ppm", "missing.dds"})
		{
			TTextureResource* empty = factory->CreateTextureFromFile(name, 0);
			REQUIRE(empty != nullptr);
			CHECK(static_cast<TTextureResourceHAL*>(empty)->GetD3DTexture() == nullptr);
			CHECK_FALSE(empty->Lock(lock));
		}
	}

	TEST_CASE("rows may have gaps between them")
	{
		Bytes pixels(4 * 4 * 4);
		for (std::size_t i = 0; i < pixels.size(); ++i)
			pixels[i] = static_cast<unsigned char>(i);
		Picture pictures[2];
		for (int i = 0; i < 2; ++i)
		{
			const TextureSide factory(false, i * 12u);
			pictures[i] = GetPicture(factory->CreateTextureFromMemory(
			    pixels.data(), static_cast<unsigned int>(pixels.size()), TTextureResourceHAL::FLAG_A8B8G8R8, 4, 4));
		}
		CHECK(pictures[0] == pictures[1]);
		CHECK(pictures[0].aLevels[0][0] == 2); // red and blue are swapped
	}
}
