#pragma once

#include "common/layout.h"

namespace Toshi
{

// Text on the screen for debugging (TRenderInterface.dll). The Direct3D renderer has one, but the game never uses
// it. Clear and Render are our names.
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

	virtual void Clear() = 0;
	virtual void Destroy() = 0; // frees the object
	virtual void Render() = 0;  // draws and clears the strings
	// Makes room for a string of this length, including the terminating zero.
	virtual String* CreateString(unsigned short length) = 0;

	// Return null if there is no room.
	String* PrintString(unsigned short x, unsigned short y, const char* text, unsigned short flags);
	String* AddString(const char* text, unsigned short flags);

protected:
	TDebugText();
	virtual ~TDebugText();

	class TRenderInterface* m_pRenderer;
	unsigned int m_uiBufferSize;
	char* m_pBufferEnd; // where the next string goes
};

JPOG_ASSERT_SIZE(TDebugText, 0x10);

} // namespace Toshi
