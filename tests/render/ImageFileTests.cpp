#include "toshi/render/ImageFile.h"

#include <cstdint>
#include <doctest/doctest.h>
#include <vector>

using namespace jpog;

namespace
{

using Bytes = std::vector<unsigned char>;

void Set(Bytes& bytes, std::size_t offset, std::uint32_t value)
{
	for (std::size_t i = 0; i < 4; ++i)
		bytes[offset + i] = static_cast<unsigned char>(value >> (i * 8));
}

Bytes MakeDDS(std::uint32_t width, std::uint32_t height, std::uint32_t levels, const Bytes& data)
{
	Bytes file(128);
	Set(file, 0, 0x20534444); // "DDS "
	Set(file, 12, height);
	Set(file, 16, width);
	Set(file, 28, levels);
	file.insert(file.end(), data.begin(), data.end());
	return file;
}

Bytes MakeDXT(PixelFormat format, const Bytes& block)
{
	Bytes file = MakeDDS(4, 4, 1, block);
	Set(file, 80, 4);
	Set(file, 84, static_cast<std::uint32_t>(format));
	return file;
}

Bytes MakeTGA(unsigned char type, unsigned char width, unsigned char height, unsigned char bits,
              unsigned char descriptor, const Bytes& data)
{
	Bytes file(18);
	file[2] = type;
	file[12] = width;
	file[14] = height;
	file[16] = bits;
	file[17] = descriptor;
	file.insert(file.end(), data.begin(), data.end());
	return file;
}

} // namespace

TEST_SUITE("ImageFile")
{
	TEST_CASE("reads DDS files with mipmaps")
	{
		Bytes file = MakeDDS(2, 2, 2, {1, 0, 2, 0, 3, 0, 4, 0, 5, 0});
		Set(file, 80, 0x40);
		Set(file, 88, 16);
		Set(file, 96, 0x7E0);
		const auto image = ReadImage(file.data(), file.size());
		REQUIRE(image);
		CHECK(image->eFormat == PixelFormat::R5G6B5);
		CHECK(image->aLevels == std::vector<Bytes>{{1, 0, 2, 0, 3, 0, 4, 0}, {5, 0}});
	}

	TEST_CASE("unpacks compressed blocks")
	{
		// Red and blue; the four pixels of each row use all four colours.
		const Bytes colours = {0x00, 0xF8, 0x1F, 0x00, 0xE4, 0xE4, 0xE4, 0xE4};
		const Bytes dxt1 = Unpack(PixelFormat::DXT1, 4, 4, colours);
		CHECK(Bytes(dxt1.begin(), dxt1.begin() + 16) ==
		      Bytes{0, 0, 255, 255, 255, 0, 0, 255, 85, 0, 170, 255, 170, 0, 85, 255});
		Bytes dxt5 = {255, 0, 0x88, 0xC6, 0xFA, 0x88, 0xC6, 0xFA};
		dxt5.insert(dxt5.end(), colours.begin(), colours.end());
		const Bytes unpacked = Unpack(PixelFormat::DXT5, 4, 4, dxt5);
		CHECK(unpacked[3] == 255);
		CHECK(unpacked[7] == 0);
		CHECK(unpacked[11] == 218);
		CHECK(unpacked[15] == 182);
		Bytes dxt3 = {0xF0, 0x73, 0, 0, 0, 0, 0, 0};
		dxt3.insert(dxt3.end(), colours.begin(), colours.end());
		const Bytes four = Unpack(PixelFormat::DXT3, 4, 4, dxt3);
		CHECK(four[3] == 0);
		CHECK(four[7] == 255);
		CHECK(four[11] == 0x33);
		CHECK(four[15] == 0x77);
	}

	TEST_CASE("compressed files without mipmaps get uncompressed ones")
	{
		const Bytes file = MakeDXT(PixelFormat::DXT1, {0x00, 0xF8, 0x00, 0xF8, 0, 0, 0, 0});
		auto image = ReadImage(file.data(), file.size());
		REQUIRE(image);
		CHECK(image->eFormat == PixelFormat::DXT1);
		AddMipmaps(*image);
		CHECK(image->eFormat == PixelFormat::A8R8G8B8);
		REQUIRE(image->aLevels.size() == 3);
		CHECK(image->aLevels[2] == Bytes{0, 0, 255, 255});
	}

	TEST_CASE("reads TGA files")
	{
		const Bytes upsideDown = MakeTGA(2, 1, 2, 24, 0, {1, 2, 3, 4, 5, 6});
		auto image = ReadImage(upsideDown.data(), upsideDown.size());
		REQUIRE(image);
		CHECK(image->eFormat == PixelFormat::X8R8G8B8);
		CHECK(image->eFileFormat == PixelFormat::R8G8B8);
		CHECK(image->aLevels[0] == Bytes{4, 5, 6, 0, 1, 2, 3, 0});

		const Bytes packed = MakeTGA(10, 3, 1, 16, 0x30, {0x81, 1, 2, 0x00, 3, 4});
		image = ReadImage(packed.data(), packed.size());
		REQUIRE(image);
		CHECK(image->aLevels[0] == Bytes{3, 4, 1, 2, 1, 2}); // mirrored
	}

	TEST_CASE("refuses damaged files")
	{
		CHECK_FALSE(ReadImage(nullptr, 0));
		const Bytes tga = MakeTGA(10, 3, 1, 16, 0x20, {0x81, 1, 2, 0x00, 3, 4});
		for (std::size_t size = 0; size < tga.size(); ++size)
			CHECK_FALSE(ReadImage(Bytes(tga.begin(), tga.begin() + static_cast<std::ptrdiff_t>(size)).data(), size));
		const Bytes tooLong = MakeTGA(10, 1, 1, 16, 0x20, {0x81, 1, 2});
		CHECK_FALSE(ReadImage(tooLong.data(), tooLong.size()));
		const Bytes dds = MakeDXT(PixelFormat::DXT1, Bytes(7));
		CHECK_FALSE(ReadImage(dds.data(), dds.size()));
		Bytes huge = MakeDXT(PixelFormat::DXT1, Bytes(8));
		Set(huge, 16, 0xFFFFFFFF);
		CHECK_FALSE(ReadImage(huge.data(), huge.size()));
	}

	TEST_CASE("averages round up from .5")
	{
		CHECK(HalveImage(PixelFormat::A8R8G8B8, 2, 2, {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255}) ==
		      Bytes{1, 0, 0, 64});
		CHECK(HalveImage(PixelFormat::A4R4G4B4, 1, 2, {0xBB, 0xEC, 0x45, 0x5E}) ==
		      Bytes{0x88, 0x9D}); // one column: 9.5 is 9
	}
}
