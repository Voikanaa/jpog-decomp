#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TArray.h"

#include <memory>

namespace Toshi
{
class TGUIScreen;
class TGUIScreenPaintEvent;
class TGUITextureSection;
class TTextureResource;
} // namespace Toshi

// The curve of the last samples of a value (SimJP.exe), which nothing in the game shows. SetSamples comes before Init.
class AGraphHudElement : public AHudElement
{
public:
	AGraphHudElement();
	~AGraphHudElement() override;

	bool Init() override;
	int GetWidth() const override;
	int GetHeight() const override;
	void GetPosition(int& x, int& y) const override;
	void GetBBox(Toshi::TGUIRectangle& rectangle) const override;
	void SetPosition(int x, int y) override;
	void SetSize(int width, int height) override; // does nothing
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void SetSamples(int count); // rounded up to a power of two
	void SetRange(float low, float high);
	void PushSample(float sample); // instead of the oldest
	void Refresh();                // draws the curve

protected:
	void OnChangeVisibility(bool isShown) override;

	JPOG_DECLARE_GAME_CLASS()

	static bool TSTDCALL OnGUIPaint(AGraphHudElement* graph, Toshi::TGUIScreen* screen,
	                                Toshi::TGUIScreenPaintEvent* event);
	void CreateTexture();

	static Toshi::TListener<AGraphHudElement, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> sm_oGUIPaintListener;

	std::unique_ptr<unsigned int[]> m_aPixels;
	Toshi::TTextureResource* m_pTexture = nullptr;
	int m_iUnused1C = 0;
	std::unique_ptr<Toshi::TGUITextureSection> m_pSection;
	short m_sTexture = 0; // of the GUI
	int m_iWidth = 64;
	int m_iHeight = 64;
	bool m_bPaints = false;
	int m_iUnused34 = 0; // never set
	unsigned int m_uiBackground = 0x3F000000;
	unsigned int m_uiCurve = 0xFFFFFFFF;
	unsigned int m_uiFrame = 0xFFCCCCCC;
	int m_iX = 60;
	int m_iY = 290;
	Toshi::TArray<float> m_aSamples{10, 0};
	float m_fLow = 0.0f; // the original leaves them undefined
	float m_fHigh = 0.0f;
};

JPOG_ASSERT_SIZE(AGraphHudElement, 0x64);
