#include "pguirenderer/PGUITRFontFactory.h"

#include "toshi/render/DefineClass.h"

using namespace Toshi;

JPOG_DEFINE_CLASS(PGUITRFontFactory, TGUIFontFactory)

PGUITRFontFactory::Font::Font()
{
}

PGUITRFontFactory::Font::Font(const TPCString& name) : m_oName(name)
{
}

PGUITRFontFactory::Font::~Font()
{
}

PGUITRFontFactory::Font& PGUITRFontFactory::Font::operator=(const Font& other)
{
	m_oName = other.m_oName;
	return *this;
}

const TPCString& PGUITRFontFactory::Font::GetName() const
{
	return m_oName;
}

PGUITRFontFactory::PGUITRFontFactory()
{
}

// The original leaks the fonts.
PGUITRFontFactory::~PGUITRFontFactory()
{
	for (int i = 0; i < m_aFonts.GetNumElements(); ++i)
		delete m_aFonts[i];
}

void PGUITRFontFactory::Create(PGUITRDisplayContext* context)
{
	m_pDisplayContext = context;
}

int PGUITRFontFactory::GetFontID(const TPCString& name)
{
	const int id = FindFontID(name);
	if (id != -1)
		return id;
	m_aFonts.Push(new Font(name));
	return m_aFonts.GetNumElements() - 1;
}

int PGUITRFontFactory::FindFontID(const TPCString& name)
{
	for (int i = 0; i < m_aFonts.GetNumElements(); ++i)
	{
		if (m_aFonts[i]->GetName() == name)
			return i;
	}
	return -1;
}

const TPCString& PGUITRFontFactory::GetFontName(int id) const
{
	return m_aFonts[id]->GetName();
}

bool PGUITRFontFactory::IsFontIDValid(int id) const
{
	return id >= 0 && id < m_aFonts.GetNumElements();
}

PGUITRFontFactory::Font* PGUITRFontFactory::GetFont(int id) const
{
	return m_aFonts[id];
}

int PGUITRFontFactory::GetFontCount() const
{
	return m_aFonts.GetNumElements();
}
