#pragma once

#include "common/layout.h"

namespace Toshi
{

// Text on the screen for debugging (TRenderInterface.dll). No renderer of the game has one, so the
// order of the first three virtuals is a guess.
class TDebugText
{
public:
	struct String
	{
		unsigned short uiX;
		unsigned short uiY;
		unsigned short uiLength;
		unsigned short uiFlags; // 1: set by AddString
		char szText[4];         // as long as it needs to be
	};

	TDebugText(const TDebugText& other);
	TDebugText& operator=(const TDebugText& other);

	virtual void Unknown0() = 0;
	virtual void Destroy() = 0; // frees the object
	virtual void Unknown2() = 0;
	// Makes room for a string of this length, including the terminating zero.
	virtual String* CreateString(unsigned short length) = 0;

	// Return null if there is no room.
	String* PrintString(unsigned short x, unsigned short y, const char* text, unsigned short flags);
	String* AddString(const char* text, unsigned short flags);

protected:
	TDebugText();
	virtual ~TDebugText();

private:
	int m_aUnknown4[3];
};

JPOG_ASSERT_SIZE(TDebugText, 0x10);

} // namespace Toshi
