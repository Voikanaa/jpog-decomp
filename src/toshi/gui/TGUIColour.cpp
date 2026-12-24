#include "toshi/gui/TGUIColour.h"

#include <cstdint>

namespace Toshi
{

namespace
{

// Cuts off the fraction; numbers outside 0 to 1 wrap around.
unsigned char ToByte(float value)
{
	return static_cast<unsigned char>(static_cast<int64_t>(value * 255.0f));
}

unsigned char Multiply(unsigned char a, unsigned char b)
{
	return static_cast<unsigned char>(a * b >> 8);
}

} // namespace

TGUIColour::TGUIColour(const TGUIColour& other) = default;

TGUIColour::TGUIColour(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha)
    : m_uiAlpha(alpha), m_uiRed(red), m_uiGreen(green), m_uiBlue(blue)
{
}

TGUIColour::TGUIColour(unsigned int colour, FormatARGB)
    : m_uiAlpha(static_cast<unsigned char>(colour >> 24)), m_uiRed(static_cast<unsigned char>(colour >> 16)),
      m_uiGreen(static_cast<unsigned char>(colour >> 8)), m_uiBlue(static_cast<unsigned char>(colour))
{
}

TGUIColour::TGUIColour(unsigned int colour, FormatABGR)
    : m_uiAlpha(static_cast<unsigned char>(colour >> 24)), m_uiRed(static_cast<unsigned char>(colour)),
      m_uiGreen(static_cast<unsigned char>(colour >> 8)), m_uiBlue(static_cast<unsigned char>(colour >> 16))
{
}

TGUIColour::TGUIColour(float red, float green, float blue, float alpha)
    : m_uiAlpha(ToByte(alpha)), m_uiRed(ToByte(red)), m_uiGreen(ToByte(green)), m_uiBlue(ToByte(blue))
{
}

bool TGUIColour::operator==(const TGUIColour& other)
{
	return GetARGB() == other.GetARGB();
}

bool TGUIColour::operator!=(const TGUIColour& other)
{
	return GetARGB() != other.GetARGB();
}

TGUIColour& TGUIColour::operator*=(const TGUIColour& other)
{
	m_uiAlpha = Multiply(m_uiAlpha, other.m_uiAlpha);
	m_uiRed = Multiply(m_uiRed, other.m_uiRed);
	m_uiGreen = Multiply(m_uiGreen, other.m_uiGreen);
	m_uiBlue = Multiply(m_uiBlue, other.m_uiBlue);
	return *this;
}

void TGUIColour::Get(float& alpha, float& red, float& green, float& blue) const
{
	constexpr float SCALE = 1.0f / 255.0f;
	alpha = static_cast<float>(m_uiAlpha) * SCALE;
	red = static_cast<float>(m_uiRed) * SCALE;
	green = static_cast<float>(m_uiGreen) * SCALE;
	blue = static_cast<float>(m_uiBlue) * SCALE;
}

unsigned int TGUIColour::GetARGB() const
{
	return static_cast<unsigned int>(m_uiAlpha) << 24 | static_cast<unsigned int>(m_uiRed) << 16 |
	       static_cast<unsigned int>(m_uiGreen) << 8 | m_uiBlue;
}

unsigned int TGUIColour::GetABGR() const
{
	return static_cast<unsigned int>(m_uiAlpha) << 24 | static_cast<unsigned int>(m_uiBlue) << 16 |
	       static_cast<unsigned int>(m_uiGreen) << 8 | m_uiRed;
}

unsigned int TGUIColour::GetPlatformColour() const
{
	return GetARGB();
}

void TGUIColour::SetAlpha(float alpha)
{
	m_uiAlpha = ToByte(alpha);
}

} // namespace Toshi
