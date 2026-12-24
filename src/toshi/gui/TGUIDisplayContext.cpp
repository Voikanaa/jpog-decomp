#include "toshi/gui/TGUIDisplayContext.h"

#include "toshi/gui/TGUIFormattedText.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TGUIDisplayContext, TObject)

TGUIDisplayContext::TGUIDisplayContext()
{
}

TGUIDisplayContext::~TGUIDisplayContext()
{
}

void TGUIDisplayContext::PushClip(int x, int y, int width, int height)
{
	++m_iClip;
	// The original writes over its other members when there are too many.
	if (m_iClip >= MAX_CLIPS)
		return;
	const TGUIRectangle& outer = m_aClips[m_iClip - 1];
	m_aClips[m_iClip] = {outer.iX + x, outer.iY + y, width, height};
}

void TGUIDisplayContext::PopClip()
{
	if (m_iClip > 0)
		--m_iClip;
}

void TGUIDisplayContext::PushRotation(float angle)
{
	const TGUIRectangle& clip = m_aClips[m_iClip < MAX_CLIPS ? m_iClip : MAX_CLIPS - 1];
	PushRotation(angle, clip.iWidth / 2, clip.iHeight / 2);
}

void TGUIDisplayContext::DrawFormattedText(TGUIFormattedText& text, int x, int y, int width, int)
{
	TNodeList<TGUIFormattedText::Segment>& segments = text.GetSegments();
	TGUIRectangle line = {0, y, 0, 0};
	for (const auto* segment = segments.Begin(); segment != segments.End(); segment = segment->Next())
	{
		// Any other alignment keeps the last line's position.
		if (segment->m_eAlignment == ALIGN_START)
			line.iX = x;
		else if (segment->m_eAlignment == ALIGN_CENTRE)
			line.iX = x + (width - segment->m_uiWidth) / 2;
		else if (segment->m_eAlignment == ALIGN_END)
			line.iX = x + width - segment->m_uiWidth;
		line.iWidth = segment->m_uiWidth;
		line.iHeight = segment->m_uiHeight;
		DrawLabel(&line, segment->m_pFont, segment->m_oColour, segment->m_oText.GetWString(), text.IsTemporaryString());
		line.iY += segment->m_uiHeight;
	}
}

void TGUIDisplayContext::DrawTextureSection(const TGUITextureSection* section, const TGUIColour& colour,
                                            const TGUIRectangle* rectangle, TGUIAlignment alignX, TGUIAlignment alignY)
{
	Imp_DrawTextureSection(section, colour, rectangle->iX, rectangle->iY, rectangle->iWidth, rectangle->iHeight, alignX,
	                       alignY);
}

void TGUIDisplayContext::DrawTextureSection(const TGUITextureSection* section, const TGUIColour& colour, int x, int y,
                                            int width, int height, TGUIAlignment alignX, TGUIAlignment alignY)
{
	Imp_DrawTextureSection(section, colour, x, y, width, height, alignX, alignY);
}

void TGUIDisplayContext::DrawFilledRectangle(const TGUIRectangle& rectangle, const TGUIColour& colour)
{
	Imp_DrawFilledRectangle(rectangle.iX, rectangle.iY, rectangle.iX + rectangle.iWidth,
	                        rectangle.iY + rectangle.iHeight, colour);
}

void TGUIDisplayContext::DrawFilledRectangle(int x0, int y0, int x1, int y1, const TGUIColour& colour)
{
	Imp_DrawFilledRectangle(x0, y0, x1, y1, colour);
}

void TGUIDisplayContext::DrawOutlineRectangle(const TGUIRectangle& rectangle, const TGUIColour& colour)
{
	Imp_DrawOutlineRectangle(rectangle.iX, rectangle.iY, rectangle.iX + rectangle.iWidth,
	                         rectangle.iY + rectangle.iHeight, colour);
}

void TGUIDisplayContext::DrawOutlineRectangle(int x0, int y0, int x1, int y1, const TGUIColour& colour)
{
	Imp_DrawOutlineRectangle(x0, y0, x1, y1, colour);
}

void TGUIDisplayContext::SetCurrentTime(float time)
{
	m_fTime = time;
}

void TGUIDisplayContext::SetTimeOffset(float offset)
{
	m_fCurrentTime = m_fTime + offset;
}

float TGUIDisplayContext::GetCurrentTime() const
{
	return m_fCurrentTime;
}

} // namespace Toshi
