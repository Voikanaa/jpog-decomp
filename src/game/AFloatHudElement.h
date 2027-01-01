#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/containers/TSortedArray.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TGUIFont;
class TGUITextureSection;
} // namespace Toshi

// A text at a place in the park.
class AFloat
{
public:
	// The order of the distances, with the nearest first.
	static int Compare(const AFloat* a, const AFloat* b);

	Toshi::TGUITextureSection* m_apPictures[2]{}; // our names. Never drawn
	Toshi::TGUIColour m_oColour;
	Toshi::TLString m_sText;
	short m_iX = 0; // on the screen
	short m_iY = 0;
	float m_fDistanceSq = 0.0f; // to the camera
};

// The texts that float over the park: names, for one picture, and amounts of money that rise (SimJP.exe).
class AFloatHudElement : public AHudElement
{
	JPOG_DECLARE_GAME_CLASS()

public:
	static constexpr int MAX_FLOATS = 64; // our name, of each kind

	AFloatHudElement();
	~AFloatHudElement() override;

	int GetWidth() const override; // it is as large as the screen
	int GetHeight() const override;
	void GetPosition(int& x, int& y) const override;
	void GetBBox(Toshi::TGUIRectangle& rectangle) const override;
	void SetPosition(int x, int y) override;
	void SetSize(int width, int height) override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	// For the next picture. The nearest ones are shown if there are too many.
	void AddFloat(const Toshi::TLString& text, const Toshi::TGUIColour& colour, const Toshi::TVector3& position);
	// Quirk `float-pictures`: the pictures are never drawn, but the last text that was in the same place is.
	void AddFloat(Toshi::TGUITextureSection* picture1, Toshi::TGUITextureSection* picture2,
	              const Toshi::TGUIColour& colour, const Toshi::TVector3& position);
	// For `duration` seconds, moving along y by `speed` a second (up is negative). False if there are too many.
	bool AddTimedFloat(const Toshi::TLString& text, const Toshi::TGUIColour& colour, const Toshi::TVector3& position,
	                   float duration, float speed);

protected:
	void Imp_Update(float deltaTime) override;
	void Imp_UpdateAesthetics(float deltaTime) override;
	void OnChangeVisibility(bool isShown) override;

private:
	class ATimedFloat : public AFloat, public Toshi::TNodeList<ATimedFloat>::TNode // our names
	{
	public:
		Toshi::TVector3 m_vPosition;
		float m_fTime = 0.0f; // left
		float m_fSpeed = 0.0f;
	};
	using SortedFloats = Toshi::TSortedArray<AFloat*, AFloat>;

	bool GUIPaintHandler(Toshi::TGUIScreen* screen);
	static bool TSTDCALL OnGUIPaint(AFloatHudElement* element, Toshi::TGUIScreen* screen,
	                                Toshi::TGUIScreenPaintEvent* event);
	AFloat* AddFloat(const Toshi::TGUIColour& colour, const Toshi::TVector3& position); // null if it can't be seen
	void SortTimedFloats();                                                             // moves them, too

	Toshi::TGUIFont* m_pFont = nullptr; // our names
	AFloat m_aFloats[MAX_FLOATS];
	SortedFloats m_oSortedFloats{10, MAX_FLOATS};
	int m_iNumFloats = 0;
	Toshi::TNodeList<ATimedFloat> m_oTimedFloats;
	Toshi::TNodeList<ATimedFloat> m_oFreeTimedFloats;
	SortedFloats m_oSortedTimedFloats{10, MAX_FLOATS};
	int m_iNumTimedFloats = 0; // of those that are drawn
	Toshi::TListener<AFloatHudElement, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oPaintListener;
};

JPOG_ASSERT_SIZE(AFloatHudElement, 0x674);
