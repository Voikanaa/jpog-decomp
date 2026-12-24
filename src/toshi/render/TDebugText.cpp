#include "toshi/render/TDebugText.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/memory/TMemory.h"

namespace Toshi
{

TDebugText::TDebugText() : m_pRenderer(nullptr), m_uiBufferSize(0), m_pBufferEnd(nullptr)
{
}

TDebugText::TDebugText(const TDebugText& other) = default;
TDebugText::~TDebugText() = default;
TDebugText& TDebugText::operator=(const TDebugText& other) = default;

void TDebugText::Destroy()
{
	tfree(this);
}

TDebugText::String* TDebugText::PrintString(unsigned short x, unsigned short y, const char* text, unsigned short flags)
{
	const int length = TSystem::StringLength(text);
	String* string = CreateString(static_cast<unsigned short>(length + 1));
	if (string == nullptr)
		return nullptr;
	string->uiX = x;
	string->uiY = y;
	string->uiLength = static_cast<unsigned short>(length);
	string->uiFlags = flags;
	TSystem::StringCopy(string->szText, text, -1);
	return string;
}

TDebugText::String* TDebugText::AddString(const char* text, unsigned short flags)
{
	return PrintString(0, 0, text, static_cast<unsigned short>(flags | 1));
}

} // namespace Toshi
