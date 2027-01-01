#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TEvent.h"

#include <memory>

namespace Toshi
{
class TGUITextureSection;
class TTextureResource;
class TWString;
} // namespace Toshi

// The map in the corner of the screen, with an arrow where the camera looks (SimJP.exe). One pixel is 16x16 squares.
class AMinimap : public AHudElement
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AMinimap();
	~AMinimap() override;

	bool Init() override;
	int GetWidth() const override;
	int GetHeight() const override;
	void GetPosition(int& x, int& y) const override;
	void GetBBox(Toshi::TGUIRectangle& rectangle) const override;
	void SetPosition(int x, int y) override;
	void SetSize(int width, int height) override; // does nothing
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	// Draws a part of the map again, whose sides belong to it.
	void Refresh(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
	void AddSaveIcon(const Toshi::TWString& text, int x, int y, bool isSelected); // does nothing; our names

protected:
	void OnChangeVisibility(bool isShown) override;

private:
	static bool TSTDCALL OnGUIPaint(AMinimap* minimap, Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event);
	void CreateTexture();
	static Toshi::TListener<AMinimap, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> sm_oGUIPaintListener;

	// Our names.
	std::unique_ptr<unsigned short[]> m_aPixels; // A1R5G5B5
	Toshi::TTextureResource* m_pTexture = nullptr;
	void* m_pUnused1C = nullptr;
	std::unique_ptr<Toshi::TGUITextureSection> m_pMap;
	short m_sTexture = 0;
	unsigned short m_uiWidth = 64;
	unsigned short m_uiHeight = 64;
	unsigned short m_uiShift = 4; // from squares to pixels
	bool m_bPaints = false;
	Toshi::TGUITextureSection* m_pArrow = nullptr;
	unsigned short m_uiWater = 0; // transparent
	unsigned short m_uiLand;
	unsigned short m_uiCoast;
	unsigned short m_uiX = 60;
	unsigned short m_uiY = 290;
};

JPOG_ASSERT_SIZE(AMinimap, 0x40);
