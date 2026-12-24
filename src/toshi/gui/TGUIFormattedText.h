#pragma once

#include "common/layout.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TWStringPool.h"

namespace Toshi
{

class TGUIFont;

// Text that is broken into lines (TGuiInterface.dll).
class TGUIFormattedText
{
public:
	// A line.
	class Segment : public TNodeList<Segment>::TNode
	{
	public:
		Segment(unsigned short width, unsigned short height, const TGUIColour& colour, const TGUIFont* font,
		        const TPWString& text, TGUIAlignment alignment);
		Segment(const Segment& other);
		~Segment();
		Segment& operator=(const Segment& other);

		unsigned short m_uiWidth;
		unsigned short m_uiHeight;
		TGUIColour m_oColour;
		const TGUIFont* m_pFont;
		TPWString m_oText;
		TGUIAlignment m_eAlignment;
	};

	explicit TGUIFormattedText(bool temporary = false);
	~TGUIFormattedText();

	TNodeList<Segment>& GetSegments();
	bool IsTemporaryString() const;
	void SetTemporaryString(bool temporary);

private:
	TNodeList<Segment> m_oSegments;
	bool m_bTemporary; // the text changes often
};

JPOG_ASSERT_SIZE(TGUIFormattedText::Segment, 0x20);
JPOG_ASSERT_SIZE(TGUIFormattedText, 0x14);

} // namespace Toshi
