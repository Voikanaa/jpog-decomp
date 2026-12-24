#include "toshi/gui/TGUIFormattedText.h"

namespace Toshi
{

TGUIFormattedText::Segment::Segment(unsigned short width, unsigned short height, const TGUIColour& colour,
                                    const TGUIFont* font, const TPWString& text, TGUIAlignment alignment)
    : m_uiWidth(width), m_uiHeight(height), m_oColour(colour), m_pFont(font), m_oText(text), m_eAlignment(alignment)
{
}

// The original copies the links too, so that the copy would break the list of the other one.
TGUIFormattedText::Segment::Segment(const Segment& other)
    : TNode(), m_uiWidth(other.m_uiWidth), m_uiHeight(other.m_uiHeight), m_oColour(other.m_oColour),
      m_pFont(other.m_pFont), m_oText(other.m_oText), m_eAlignment(other.m_eAlignment)
{
}

TGUIFormattedText::Segment::~Segment()
{
}

TGUIFormattedText::Segment& TGUIFormattedText::Segment::operator=(const Segment& other)
{
	m_uiWidth = other.m_uiWidth;
	m_uiHeight = other.m_uiHeight;
	m_oColour = other.m_oColour;
	m_pFont = other.m_pFont;
	m_oText = other.m_oText;
	m_eAlignment = other.m_eAlignment;
	return *this;
}

TGUIFormattedText::TGUIFormattedText(bool temporary) : m_bTemporary(temporary)
{
}

TGUIFormattedText::~TGUIFormattedText()
{
}

TNodeList<TGUIFormattedText::Segment>& TGUIFormattedText::GetSegments()
{
	return m_oSegments;
}

bool TGUIFormattedText::IsTemporaryString() const
{
	return m_bTemporary;
}

void TGUIFormattedText::SetTemporaryString(bool temporary)
{
	m_bTemporary = temporary;
}

} // namespace Toshi
