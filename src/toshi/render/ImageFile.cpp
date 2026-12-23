#include "toshi/render/ImageFile.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace jpog
{

namespace
{

constexpr unsigned int MAX_SIZE = 16384;

using Pixels = std::vector<unsigned char>;

std::uint32_t Read(const unsigned char* data, unsigned int bytes)
{
	std::uint32_t value = 0;
	for (unsigned int i = 0; i < bytes; ++i)
		value |= static_cast<std::uint32_t>(data[i]) << (i * 8);
	return value;
}

void Write(unsigned char* data, unsigned int bytes, std::uint32_t value)
{
	for (unsigned int i = 0; i < bytes; ++i)
		data[i] = static_cast<unsigned char>(value >> (i * 8));
}

unsigned int GetPixelSize(PixelFormat format)
{
	switch (format)
	{
	case PixelFormat::A8R8G8B8:
	case PixelFormat::X8R8G8B8:
		return 4;
	case PixelFormat::R8G8B8:
		return 3;
	default:
		return 2;
	}
}

// The bits of each channel; those that aren't used are 0.
std::array<std::uint32_t, 4> GetMasks(PixelFormat format)
{
	switch (format)
	{
	case PixelFormat::A8R8G8B8:
		return {0xFF, 0xFF00, 0xFF0000, 0xFF000000};
	case PixelFormat::R5G6B5:
		return {0x1F, 0x7E0, 0xF800, 0};
	case PixelFormat::X1R5G5B5:
		return {0x1F, 0x3E0, 0x7C00, 0};
	case PixelFormat::A1R5G5B5:
		return {0x1F, 0x3E0, 0x7C00, 0x8000};
	case PixelFormat::A4R4G4B4:
		return {0xF, 0xF0, 0xF00, 0xF000};
	default:
		return {0xFF, 0xFF00, 0xFF0000, 0};
	}
}

unsigned int Halve(unsigned int size)
{
	return std::max(size / 2, 1u);
}

std::uint32_t Average(const std::array<std::uint32_t, 4>& pixels, std::uint32_t mask)
{
	std::uint64_t sum = std::uint64_t{mask & (~mask + 1)} * 2; // rounds up from .5
	for (const std::uint32_t pixel : pixels)
		sum += pixel & mask;
	return static_cast<std::uint32_t>(sum / 4) & mask;
}

// D3DX averages pictures of one row or column like this, which rounds some halves down.
std::uint32_t AverageAsFloat(const std::array<std::uint32_t, 4>& pixels, std::uint32_t mask)
{
	const std::uint32_t lowestBit = mask & (~mask + 1), largest = mask / lowestBit;
	const float scale = 1.0f / static_cast<float>(largest);
	std::array<float, 4> values;
	for (std::size_t i = 0; i < values.size(); ++i)
		values[i] = static_cast<float>((pixels[i] & mask) / lowestBit) * scale;
	const float average = (values[1] + values[0] + values[2] + values[3]) * 0.25f;
	return static_cast<std::uint32_t>(static_cast<double>(average) * largest + 0.5) * lowestBit;
}

// --- Compressed blocks ---

std::uint32_t ExpandColour(std::uint32_t colour)
{
	const std::uint32_t red = colour >> 11, green = (colour >> 5) & 0x3F, blue = colour & 0x1F;
	return ((red << 3) | (red >> 2)) << 16 | ((green << 2) | (green >> 4)) << 8 | ((blue << 3) | (blue >> 2));
}

std::uint32_t MixColours(std::uint32_t a, std::uint32_t b, std::uint32_t weightA, std::uint32_t weightB)
{
	std::uint32_t mixed = 0;
	for (int shift = 0; shift < 24; shift += 8)
	{
		const std::uint32_t sum = ((a >> shift) & 0xFF) * weightA + ((b >> shift) & 0xFF) * weightB;
		mixed |= sum / (weightA + weightB) << shift;
	}
	return mixed;
}

void UnpackColours(const unsigned char* block, bool isDXT1, std::array<std::uint32_t, 16>& pixels)
{
	const std::uint32_t first = Read(block, 2), second = Read(block + 2, 2);
	std::array<std::uint32_t, 4> colours = {ExpandColour(first), ExpandColour(second), 0, 0};
	std::uint32_t transparent = 0xFF000000;
	if (isDXT1 && first <= second)
	{
		colours[2] = MixColours(colours[0], colours[1], 1, 1);
		transparent = 0;
	}
	else
	{
		colours[2] = MixColours(colours[0], colours[1], 2, 1);
		colours[3] = MixColours(colours[0], colours[1], 1, 2);
	}
	const std::uint32_t indices = Read(block + 4, 4);
	for (unsigned int i = 0; i < 16; ++i)
	{
		const std::uint32_t index = (indices >> (i * 2)) & 3;
		pixels[i] = colours[index] | (index == 3 ? transparent : 0xFF000000);
	}
}

void UnpackAlpha(const unsigned char* block, PixelFormat format, std::array<std::uint32_t, 16>& pixels)
{
	std::array<std::uint32_t, 8> alphas = {block[0], block[1], 0, 0, 0, 0, 0, 0xFF};
	const std::uint32_t steps = alphas[0] > alphas[1] ? 7 : 5;
	for (std::uint32_t i = 1; i < steps; ++i)
		alphas[i + 1] = ((steps - i) * alphas[0] + i * alphas[1]) / steps;
	for (unsigned int i = 0; i < 16; ++i)
	{
		std::uint32_t alpha;
		if (format == PixelFormat::DXT3)
		{
			alpha = ((block[i / 2] >> (i % 2 * 4)) & 0xFu) * 17;
		}
		else
		{
			const std::uint32_t half = Read(block + 2 + i / 8 * 3, 3);
			alpha = alphas[(half >> (i % 8 * 3)) & 7];
		}
		pixels[i] = (pixels[i] & 0xFFFFFF) | alpha << 24;
	}
}

// --- Files ---

std::optional<PixelFormat> GetDDSFormat(const unsigned char* data)
{
	constexpr std::uint32_t HAS_FOURCC = 0x4, HAS_RGB = 0x40;
	const std::uint32_t flags = Read(data + 80, 4), fourCC = Read(data + 84, 4), bits = Read(data + 88, 4);
	const std::uint32_t green = Read(data + 96, 4), alpha = (flags & 1) != 0 ? Read(data + 104, 4) : 0;
	if ((flags & HAS_FOURCC) != 0)
	{
		const auto format = static_cast<PixelFormat>(fourCC);
		return IsCompressed(format) ? std::optional(format) : std::nullopt;
	}
	if ((flags & HAS_RGB) == 0)
		return std::nullopt;
	if (bits == 32 && green == 0xFF00)
		return alpha != 0 ? PixelFormat::A8R8G8B8 : PixelFormat::X8R8G8B8;
	if (bits == 24 && green == 0xFF00)
		return PixelFormat::R8G8B8;
	if (bits != 16)
		return std::nullopt;
	if (green == 0x7E0)
		return PixelFormat::R5G6B5;
	if (green == 0x3E0)
		return alpha != 0 ? PixelFormat::A1R5G5B5 : PixelFormat::X1R5G5B5;
	if (green == 0xF0 && alpha != 0)
		return PixelFormat::A4R4G4B4;
	return std::nullopt;
}

std::optional<Image> ReadDDS(const unsigned char* data, std::size_t size)
{
	constexpr std::size_t HEADER_SIZE = 128;
	if (size < HEADER_SIZE)
		return std::nullopt;
	const std::optional<PixelFormat> format = GetDDSFormat(data);
	if (!format)
		return std::nullopt;
	Image image = {*format, *format, Read(data + 16, 4), Read(data + 12, 4), {}};
	if (image.uiWidth - 1 >= MAX_SIZE || image.uiHeight - 1 >= MAX_SIZE)
		return std::nullopt;
	const std::uint32_t numLevels = std::max<std::uint32_t>(Read(data + 28, 4), 1);
	std::size_t offset = HEADER_SIZE;
	unsigned int width = image.uiWidth, height = image.uiHeight;
	for (std::uint32_t level = 0; level < numLevels; ++level)
	{
		const std::size_t levelSize = GetRowSize(*format, width) * GetNumRows(*format, height);
		if (levelSize > size - offset)
			return std::nullopt;
		image.aLevels.emplace_back(data + offset, data + offset + levelSize);
		offset += levelSize;
		if (width == 1 && height == 1)
			break;
		width = Halve(width);
		height = Halve(height);
	}
	return image;
}

std::optional<Image> ReadTGA(const unsigned char* data, std::size_t size)
{
	constexpr std::size_t HEADER_SIZE = 18;
	constexpr unsigned int TRUE_COLOUR = 2, TRUE_COLOUR_PACKED = 10;
	if (size < HEADER_SIZE)
		return std::nullopt;
	const unsigned int type = data[2], bits = data[16], descriptor = data[17];
	const bool hasPalette = data[1] != 0;
	if (hasPalette || (type != TRUE_COLOUR && type != TRUE_COLOUR_PACKED))
		return std::nullopt;
	PixelFormat format;
	if (bits == 32)
		format = PixelFormat::A8R8G8B8;
	else if (bits == 24)
		format = PixelFormat::R8G8B8;
	else if (bits == 16)
		format = PixelFormat::A1R5G5B5;
	else
		return std::nullopt;
	const unsigned int width = Read(data + 12, 2), height = Read(data + 14, 2);
	if (width - 1 >= MAX_SIZE || height - 1 >= MAX_SIZE)
		return std::nullopt;

	const std::size_t pixelSize = bits / 8, rowSize = width * pixelSize, imageSize = rowSize * height;
	std::size_t offset = HEADER_SIZE + data[0];
	Pixels pixels;
	if (type == TRUE_COLOUR)
	{
		if (offset > size || imageSize > size - offset)
			return std::nullopt;
		pixels.assign(data + offset, data + offset + imageSize);
	}
	while (pixels.size() < imageSize)
	{
		if (offset >= size)
			return std::nullopt;
		const unsigned int count = (data[offset] & 0x7Fu) + 1;
		const bool isRun = (data[offset] & 0x80) != 0;
		++offset;
		const std::size_t packed = isRun ? pixelSize : count * pixelSize;
		if (packed > size - offset || count * pixelSize > imageSize - pixels.size())
			return std::nullopt;
		for (unsigned int i = 0; i < (isRun ? count : 1); ++i)
			pixels.insert(pixels.end(), data + offset, data + offset + packed);
		offset += packed;
	}

	const bool isTopDown = (descriptor & 0x20) != 0, isMirrored = (descriptor & 0x10) != 0;
	if (!isTopDown)
	{
		for (unsigned int y = 0; y < height / 2; ++y)
			std::swap_ranges(&pixels[y * rowSize], &pixels[y * rowSize] + rowSize, &pixels[(height - 1 - y) * rowSize]);
	}
	if (isMirrored)
	{
		for (std::size_t left = 0; left < pixels.size(); left += pixelSize)
		{
			const std::size_t row = left / rowSize * rowSize, right = row + rowSize - pixelSize - (left - row);
			if (left < right)
				std::swap_ranges(&pixels[left], &pixels[left] + pixelSize, &pixels[right]);
		}
	}
	return Image{format, format, width, height, {std::move(pixels)}};
}

// Graphics cards have no format with 3 bytes for a pixel.
void AddFourthByte(Image& image)
{
	for (Pixels& level : image.aLevels)
	{
		Pixels wide;
		wide.reserve(level.size() / 3 * 4);
		for (std::size_t i = 0; i < level.size(); i += 3)
			wide.insert(wide.end(), {level[i], level[i + 1], level[i + 2], 0});
		level = std::move(wide);
	}
	image.eFormat = PixelFormat::X8R8G8B8;
}

} // namespace

bool IsCompressed(PixelFormat format)
{
	return format == PixelFormat::DXT1 || format == PixelFormat::DXT3 || format == PixelFormat::DXT5;
}

std::size_t GetRowSize(PixelFormat format, unsigned int width)
{
	if (IsCompressed(format))
		return std::size_t{(width + 3) / 4} * (format == PixelFormat::DXT1 ? 8 : 16);
	return std::size_t{width} * GetPixelSize(format);
}

unsigned int GetNumRows(PixelFormat format, unsigned int height)
{
	return IsCompressed(format) ? (height + 3) / 4 : height;
}

std::optional<Image> ReadImage(const void* data, std::size_t size)
{
	const auto* bytes = static_cast<const unsigned char*>(data);
	const bool isDDS = size >= 4 && std::memcmp(bytes, "DDS ", 4) == 0;
	std::optional<Image> image = isDDS ? ReadDDS(bytes, size) : ReadTGA(bytes, size);
	if (image && image->eFormat == PixelFormat::R8G8B8)
		AddFourthByte(*image);
	return image;
}

std::vector<unsigned char> Unpack(PixelFormat format, unsigned int width, unsigned int height,
                                  const std::vector<unsigned char>& blocks)
{
	Pixels pixels(std::size_t{width} * height * 4);
	const unsigned char* block = blocks.data();
	for (unsigned int y = 0; y < height; y += 4)
	{
		for (unsigned int x = 0; x < width; x += 4)
		{
			std::array<std::uint32_t, 16> unpacked;
			const bool isDXT1 = format == PixelFormat::DXT1;
			UnpackColours(isDXT1 ? block : block + 8, isDXT1, unpacked);
			if (!isDXT1)
				UnpackAlpha(block, format, unpacked);
			block += isDXT1 ? 8 : 16;
			for (unsigned int i = 0; i < 16; ++i)
			{
				const unsigned int column = x + i % 4, row = y + i / 4;
				if (column < width && row < height)
					Write(&pixels[(std::size_t{row} * width + column) * 4], 4, unpacked[i]);
			}
		}
	}
	return pixels;
}

std::vector<unsigned char> HalveImage(PixelFormat format, unsigned int width, unsigned int height,
                                      const std::vector<unsigned char>& pixels)
{
	const unsigned int size = GetPixelSize(format), newWidth = Halve(width), newHeight = Halve(height);
	const std::array<std::uint32_t, 4> masks = GetMasks(format);
	const std::size_t right = width > 1 ? size : 0, below = height > 1 ? std::size_t{width} * size : 0;
	Pixels halved(std::size_t{newWidth} * newHeight * size);
	for (unsigned int y = 0; y < newHeight; ++y)
	{
		for (unsigned int x = 0; x < newWidth; ++x)
		{
			const unsigned char* corner = &pixels[(std::size_t{y} * 2 * width + std::size_t{x} * 2) * size];
			const std::array<std::uint32_t, 4> four = {Read(corner, size), Read(corner + right, size),
			                                           Read(corner + below, size), Read(corner + below + right, size)};
			std::uint32_t average = 0;
			for (const std::uint32_t mask : masks)
			{
				if (mask != 0)
					average |= width > 1 && height > 1 ? Average(four, mask) : AverageAsFloat(four, mask);
			}
			Write(&halved[(std::size_t{y} * newWidth + x) * size], size, average);
		}
	}
	return halved;
}

void AddMipmaps(Image& image)
{
	std::size_t wanted = 1;
	for (unsigned int size = std::max(image.uiWidth, image.uiHeight); size > 1; size /= 2)
		++wanted;
	if (image.aLevels.size() >= wanted)
		return;
	if (IsCompressed(image.eFormat))
	{
		image.aLevels = {Unpack(image.eFormat, image.uiWidth, image.uiHeight, image.aLevels[0])};
		image.eFormat = PixelFormat::A8R8G8B8;
	}
	while (image.aLevels.size() < wanted)
	{
		const std::size_t last = image.aLevels.size() - 1;
		image.aLevels.push_back(HalveImage(image.eFormat, std::max(image.uiWidth >> last, 1u),
		                                   std::max(image.uiHeight >> last, 1u), image.aLevels[last]));
	}
}

} // namespace jpog
