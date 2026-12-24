#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{

class TGUIColour;
class TGUIFont;
class TGUIFormattedText;
class TGUITextureSection;
class TLString;
class TWString;

// What a screen draws on (TGuiInterface.dll); PGUITRDisplayContext implements it. Positions are in pixels of the
// screen, from the corner of the innermost clip rectangle.
class TGUIDisplayContext : public TObject
{
public:
	TGUIDisplayContext();
	~TGUIDisplayContext() override;

	TClass& GetClass() const override;
	// Moves the origin. Nothing is really cut off.
	virtual void PushClip(int x, int y, int width, int height);
	virtual void PopClip();
	// Around the middle of the clip rectangle, or around a point. MSVC puts overloads in the vtable in reverse order.
	virtual void PushRotation(float angle);
	virtual void PushRotation(float angle, int x, int y) = 0;
	virtual void PushScale(float x, float y) = 0;
	virtual void PopTransform() = 0;
	// Everything is multiplied by the last one, and the last additive colour is added.
	virtual void PushModulateColour(const TGUIColour& colour) = 0;
	virtual void PopModulateColour() = 0;
	virtual void PushAdditiveColour(const TGUIColour& colour) = 0;
	virtual void PopAdditiveColour() = 0;
	virtual void BeginScene() = 0;
	virtual void EndScene() = 0;
	virtual void BeginPostpone() = 0;
	virtual void EndPostpone() = 0;
	virtual void DrawPostpone() = 0;
	virtual void DrawLine(int x0, int y0, int x1, int y1, const TGUIColour& colour) = 0;
	// The part of a picture between two angles, clockwise from the right. `x` and `y` are its middle.
	virtual void DrawTexturePie(const TGUITextureSection* section, const TGUIColour& colour, int x, int y, float start,
	                            float end) = 0;
	virtual void DrawLabel(const TGUIRectangle* rectangle, const TGUIFont* font, const TGUIColour& colour,
	                       const TWString& text, bool temporary) = 0;
	virtual void DrawLabel(const TGUIRectangle* rectangle, const TGUIFont* font, const TGUIColour& colour,
	                       const TLString& text) = 0;
	// `offset` moves the text and makes every character larger.
	virtual void DrawLabel(const TGUIRectangle* rectangle, const TGUIFont* font, const TGUIColour& colour,
	                       const TLString& text, const TGUIRectangle* offset) = 0;
	virtual void DrawFormattedText(TGUIFormattedText& text, int x, int y, int width, int height);

protected:
	virtual void Imp_DrawTextureSection(const TGUITextureSection* section, const TGUIColour& colour, int x, int y,
	                                    int width, int height, TGUIAlignment alignX, TGUIAlignment alignY) = 0;
	virtual void Imp_DrawFilledRectangle(int x0, int y0, int x1, int y1, const TGUIColour& colour) = 0;
	virtual void Imp_DrawOutlineRectangle(int x0, int y0, int x1, int y1, const TGUIColour& colour) = 0;

public:
	// Fills the rectangle with copies of the picture, or stretches it.
	void DrawTextureSection(const TGUITextureSection* section, const TGUIColour& colour, const TGUIRectangle* rectangle,
	                        TGUIAlignment alignX, TGUIAlignment alignY);
	void DrawTextureSection(const TGUITextureSection* section, const TGUIColour& colour, int x, int y, int width,
	                        int height, TGUIAlignment alignX, TGUIAlignment alignY);
	void DrawFilledRectangle(const TGUIRectangle& rectangle, const TGUIColour& colour);
	void DrawFilledRectangle(int x0, int y0, int x1, int y1, const TGUIColour& colour);
	void DrawOutlineRectangle(const TGUIRectangle& rectangle, const TGUIColour& colour);
	void DrawOutlineRectangle(int x0, int y0, int x1, int y1, const TGUIColour& colour);

	// The offset counts from the time that was set before it.
	void SetCurrentTime(float time);
	void SetTimeOffset(float offset);
	float GetCurrentTime() const; // with the offset

	TIMPORT_DATA static TClass m_sClass;

protected:
	static constexpr int MAX_CLIPS = 32;

	int m_iClip = 0;
	TGUIRectangle m_aClips[MAX_CLIPS]; // relative to the screen
	float m_fTime = 0.0f;
	float m_fCurrentTime = 0.0f;

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGUIDisplayContext, 0x210);

} // namespace Toshi
