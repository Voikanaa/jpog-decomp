#pragma once

#include "common/layout.h"

namespace Toshi
{

// A colour of the GUI (TGuiInterface.dll). The constructors and the assignment are inline, as the render modules need
// them without the GUI.
class TGUIColour
{
public:
	enum FormatARGB : int
	{
		FORMAT_ARGB, // our name
	};
	enum FormatABGR : int
	{
		FORMAT_ABGR, // our name
	};

	TGUIColour() : m_uiAlpha(0xFF), m_uiRed(0xFF), m_uiGreen(0xFF), m_uiBlue(0xFF) {} // white
	TGUIColour(const TGUIColour& other);
	TGUIColour(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha);
	TGUIColour(unsigned int colour, FormatARGB format);
	TGUIColour(unsigned int colour, FormatABGR format);
	// From 0 to 1.
	TGUIColour(float red, float green, float blue, float alpha);
	TGUIColour& operator=(const TGUIColour& other) // inline for TRenderInterface.dll, which can't import it
	{
		m_uiAlpha = other.m_uiAlpha;
		m_uiRed = other.m_uiRed;
		m_uiGreen = other.m_uiGreen;
		m_uiBlue = other.m_uiBlue;
		return *this;
	}

	bool operator==(const TGUIColour& other);
	bool operator!=(const TGUIColour& other);
	// White doesn't keep the other colour, but makes it a little darker.
	TGUIColour& operator*=(const TGUIColour& other);

	void Get(float& alpha, float& red, float& green, float& blue) const;
	unsigned int GetARGB() const;
	unsigned int GetABGR() const;
	unsigned int GetPlatformColour() const; // ARGB
	void SetAlpha(float alpha);

	unsigned char m_uiAlpha;
	unsigned char m_uiRed;
	unsigned char m_uiGreen;
	unsigned char m_uiBlue;
};

JPOG_ASSERT_SIZE(TGUIColour, 4);

} // namespace Toshi
