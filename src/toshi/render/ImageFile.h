#pragma once

// The image files the game has: DDS and TGA. The original leaves them to D3DX; this is our own reader, for every
// system. It doesn't know the other formats of D3DX (BMP, JPEG, PNG and paletted files).

#include <cstddef>
#include <optional>
#include <vector>

namespace jpog
{

// With the numbers Direct3D gives them. Pixels are little endian; the first named channel is the highest.
enum class PixelFormat : unsigned int
{
	R8G8B8 = 20, // only in files
	A8R8G8B8 = 21,
	X8R8G8B8 = 22,
	R5G6B5 = 23,
	X1R5G5B5 = 24,
	A1R5G5B5 = 25,
	A4R4G4B4 = 26,
	DXT1 = 0x31545844, // blocks of 4 x 4 pixels
	DXT3 = 0x33545844,
	DXT5 = 0x35545844,
};

struct Image
{
	PixelFormat eFormat;
	PixelFormat eFileFormat;
	unsigned int uiWidth;
	unsigned int uiHeight;
	// The image and its mipmaps, each half as big, without gaps between the rows.
	std::vector<std::vector<unsigned char>> aLevels;
};

bool IsCompressed(PixelFormat format);
// The bytes of a row of pixels, or of blocks.
std::size_t GetRowSize(PixelFormat format, unsigned int width);
// The number of rows of pixels, or of blocks.
unsigned int GetNumRows(PixelFormat format, unsigned int height);

// Nothing if the file is damaged or of another kind.
std::optional<Image> ReadImage(const void* data, std::size_t size);

// Turns a compressed image into A8R8G8B8.
std::vector<unsigned char> Unpack(PixelFormat format, unsigned int width, unsigned int height,
                                  const std::vector<unsigned char>& blocks);

// Averages 2 x 2 pixels, like D3DX's box filter. Not for compressed formats.
std::vector<unsigned char> HalveImage(PixelFormat format, unsigned int width, unsigned int height,
                                      const std::vector<unsigned char>& pixels);

// Adds the mipmaps that are missing, down to one pixel. A compressed image that lacks some is unpacked first.
void AddMipmaps(Image& image);

} // namespace jpog
