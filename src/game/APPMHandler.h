#pragma once

#include <cstddef>
#include <vector>

// A picture of a PPM file: P6, or Blue Tongue's P7 which has an alpha channel (SimJP.exe, which doesn't export it).
class APPMHandler
{
public:
	bool Load(const char* fileName);

	unsigned int GetWidth() const { return m_uiWidth; }
	unsigned int GetHeight() const { return m_uiHeight; }
	bool HasAlpha() const { return m_bHasAlpha; }
	// Red, green, blue and alpha of each pixel.
	const std::vector<unsigned char>& GetPixels() const { return m_aPixels; }
	// Those of one pixel; the picture, whose sizes should be powers of two, goes on in all directions.
	const unsigned char* GetPixel(int x, int y) const;

private:
	unsigned int m_uiWidth = 0;
	unsigned int m_uiHeight = 0;
	bool m_bHasAlpha = false;
	std::vector<unsigned char> m_aPixels;
};
