#pragma once

// What the game and the renderer give the GUI, for tests: factories that only number names, and contexts that log
// what is painted and played.

#include "ppropertyparser/PPropertyName.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIFont.h"
#include "toshi/gui/TGUIInputContext.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TLocale.h"

#include <cstdio>
#include <string>
#include <vector>

namespace jpog::test
{

inline std::string g_oGuiLog;

template <typename... Args> void Log(const char* format, Args... args)
{
	if constexpr (sizeof...(Args) == 0)
		g_oGuiLog += format;
	else
	{
		char text[1024];
		std::snprintf(text, sizeof text, format, args...);
		g_oGuiLog += text;
	}
}

// Numbers the names it is asked for.
class Names
{
public:
	int Get(const Toshi::TPCString& name)
	{
		const int known = Find(name);
		if (known >= 0)
			return known;
		m_oNames.push_back(name);
		return static_cast<int>(m_oNames.size()) - 1;
	}
	int Find(const Toshi::TPCString& name) const
	{
		for (size_t i = 0; i < m_oNames.size(); ++i)
		{
			if (m_oNames[i] == name)
				return static_cast<int>(i);
		}
		return -1;
	}
	const Toshi::TPCString& GetName(int id) const { return m_oNames[static_cast<size_t>(id)]; }
	int GetCount() const { return static_cast<int>(m_oNames.size()); }

private:
	std::vector<Toshi::TPCString> m_oNames;
};

class TextureFactory : public Toshi::TGUITextureFactory
{
public:
	short GetTextureID(const Toshi::TPCString& name) override { return static_cast<short>(m_oNames.Get(name)); }
	short FindTextureID(const Toshi::TPCString& name) override { return static_cast<short>(m_oNames.Find(name)); }
	const Toshi::TPCString& GetTextureName(short id) const override { return m_oNames.GetName(id); }
	short GetTextureWidth(short) const override { return 256; }
	short GetTextureHeight(short) const override { return 128; }
	bool GetTextureFlag(short, TextureFlag) const override { return false; }
	void SetTextureFlag(short, TextureFlag, bool) override {}
	short GetFirstTextureID() const override { return m_oNames.GetCount() > 0 ? 0 : -1; }
	short GetNextTextureID(short id) const override
	{
		return id + 1 < m_oNames.GetCount() ? static_cast<short>(id + 1) : -1;
	}

private:
	Names m_oNames;
};

class FontFactory : public Toshi::TGUIFontFactory
{
public:
	int GetFontID(const Toshi::TPCString& name) override { return m_oNames.Get(name); }
	int FindFontID(const Toshi::TPCString& name) override { return m_oNames.Find(name); }
	const Toshi::TPCString& GetFontName(int id) const override { return m_oNames.GetName(id); }

private:
	Names m_oNames;
};

class SoundFactory : public Toshi::TGUISoundFactory
{
public:
	short GetSoundID(const PPropertyName& name) override { return FindSoundID(name); }
	short FindSoundID(const PPropertyName& name) override
	{
		return name.GetName().IsEmpty() || name.GetSubName().IsEmpty()
		           ? short{-1}
		           : static_cast<short>(m_oNames.Get(name.GetName()) * 100 + m_oNames.Get(name.GetSubName()));
	}
	PPropertyName GetSoundName(short) const override { return PPropertyName(); }

private:
	Names m_oNames;
};

class AudioContext : public Toshi::TGUIAudioContext
{
public:
	void PlaySound(short sound) override { Log("sound %d\n", sound); }
};

// Logs what is painted.
class InputContext : public Toshi::TGUIInputContext
{
public:
	void UpdateStatusDisplay() override { Log("status\n"); }

protected:
	void SetContextCommand(ContextCommandInfo&, int, const Toshi::TLString&) override {}
};

class DisplayContext : public Toshi::TGUIDisplayContext
{
public:
	void PushClip(int x, int y, int width, int height) override
	{
		Log(" clip %d %d %d %d\n", x, y, width, height);
		Toshi::TGUIDisplayContext::PushClip(x, y, width, height);
	}
	void PopClip() override
	{
		Log(" end of clip\n");
		Toshi::TGUIDisplayContext::PopClip();
	}
	void PushRotation(float angle) override { Log(" rotation %a\n", angle); }
	void PushRotation(float angle, int x, int y) override { Log(" rotation %a around %d %d\n", angle, x, y); }
	void PushScale(float x, float y) override { Log(" scale %a %a\n", x, y); }
	void PopTransform() override { Log(" end of transform\n"); }
	void PushModulateColour(const Toshi::TGUIColour& colour) override { Log(" modulate %08x\n", colour.GetARGB()); }
	void PopModulateColour() override { Log(" end of modulate\n"); }
	void PushAdditiveColour(const Toshi::TGUIColour& colour) override { Log(" add %08x\n", colour.GetARGB()); }
	void PopAdditiveColour() override { Log(" end of add\n"); }
	void BeginScene() override { Log(" begin\n"); }
	void EndScene() override { Log(" end\n"); }
	void BeginPostpone() override { Log(" postpone\n"); }
	void EndPostpone() override { Log(" end of postpone\n"); }
	void DrawPostpone() override { Log(" draw postponed\n"); }
	void DrawLine(int x0, int y0, int x1, int y1, const Toshi::TGUIColour& colour) override
	{
		Log(" line %d %d %d %d %08x\n", x0, y0, x1, y1, colour.GetARGB());
	}
	void DrawTexturePie(const Toshi::TGUITextureSection* section, const Toshi::TGUIColour& colour, int x, int y,
	                    float start, float end) override
	{
		Log(" pie %s %08x %d %d %a %a\n", GetSectionName(section), colour.GetARGB(), x, y, start, end);
	}
	void DrawLabel(const Toshi::TGUIRectangle* rectangle, const Toshi::TGUIFont* font, const Toshi::TGUIColour& colour,
	               const Toshi::TWString& text, bool temporary) override
	{
		Log(" text %d", temporary);
		LogLabel(rectangle, font, colour, text);
	}
	void DrawLabel(const Toshi::TGUIRectangle* rectangle, const Toshi::TGUIFont* font, const Toshi::TGUIColour& colour,
	               const Toshi::TLString& text) override
	{
		Log(" label");
		LogLabel(rectangle, font, colour, text.GetLocalisedString());
	}
	void DrawLabel(const Toshi::TGUIRectangle* rectangle, const Toshi::TGUIFont* font, const Toshi::TGUIColour& colour,
	               const Toshi::TLString& text, const Toshi::TGUIRectangle* offset) override
	{
		Log(" label moved by %d %d %d %d", offset->iX, offset->iY, offset->iWidth, offset->iHeight);
		LogLabel(rectangle, font, colour, text.GetLocalisedString());
	}

protected:
	void Imp_DrawTextureSection(const Toshi::TGUITextureSection* section, const Toshi::TGUIColour& colour, int x, int y,
	                            int width, int height, Toshi::TGUIAlignment alignX,
	                            Toshi::TGUIAlignment alignY) override
	{
		Log(" picture %s %08x %d %d %d %d %d %d at %a\n", GetSectionName(section), colour.GetARGB(), x, y, width,
		    height, static_cast<int>(alignX), static_cast<int>(alignY), GetCurrentTime());
	}
	void Imp_DrawFilledRectangle(int x0, int y0, int x1, int y1, const Toshi::TGUIColour& colour) override
	{
		Log(" fill %d %d %d %d %08x\n", x0, y0, x1, y1, colour.GetARGB());
	}
	void Imp_DrawOutlineRectangle(int x0, int y0, int x1, int y1, const Toshi::TGUIColour& colour) override
	{
		Log(" outline %d %d %d %d %08x\n", x0, y0, x1, y1, colour.GetARGB());
	}

private:
	static const char* GetSectionName(const Toshi::TGUITextureSection* section)
	{
		return section != nullptr ? section->GetName().GetCString().GetString(0) : "none";
	}
	static void LogLabel(const Toshi::TGUIRectangle* rectangle, const Toshi::TGUIFont* font,
	                     const Toshi::TGUIColour& colour, const Toshi::TWString& text)
	{
		Log(" %s %08x %d %d %d %d ", font->GetName().GetCString().GetString(0), colour.GetARGB(), rectangle->iX,
		    rectangle->iY, rectangle->iWidth, rectangle->iHeight);
		for (int i = 0; i < text.Length(); ++i)
			Log("%x,", text.GetString(i)[0]);
		Log("\n");
	}
};

} // namespace jpog::test
