#pragma once

#include "game/AHudElement.h"
#include "game/DeclareClass.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/THashMap.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

#include <vector>

namespace Toshi
{
class TGUITextureSection;
} // namespace Toshi

// What is around the car or the helicopter of a small game; the way it faces is up (SimJP.exe). Except for the
// class of the targets, the names are ours. The original can also draw the park's roads and buildings on a texture,
// but nothing calls that, so it isn't here.
class ARadarHudElement : public AWidgetHudElement
{
	JPOG_DECLARE_GAME_CLASS()

public:
	class Target : public Toshi::TNodeList<Target>::TNode
	{
	public:
		enum Symbol : int
		{
			SYMBOL_NONE,
			SYMBOL_SQUARE_SMALL,
			SYMBOL_CIRCLE_SMALL,
			SYMBOL_PLUS_SMALL,
			SYMBOL_TRIANGLE_SMALL,
			SYMBOL_CROSS_SMALL,
			SYMBOL_SQUARE_BIG,
			SYMBOL_CIRCLE_BIG,
			SYMBOL_PLUS_BIG,
			SYMBOL_TRIANGLE_BIG,
			SYMBOL_CROSS_BIG,
			SYMBOL_HELIPAD,
			SYMBOL_MUSTER,
			SYMBOL_HOME,
			SYMBOL_NORTH,
			NUM_SYMBOLS
		};
		enum Flags : unsigned int
		{
			FLAG_SELECTED = 1,  // has corners around it that move
			FLAG_PERMANENT = 2, // others go away unless they are added again in each frame
			FLAG_BLINKING = 4
		};

		virtual ~Target() = default;

		void SetFlags(unsigned int flags) { m_uiFlags |= flags; }
		void ClearFlags(unsigned int flags) { m_uiFlags &= ~flags; }
		bool HasFlags(unsigned int flags) const { return (m_uiFlags & flags) != 0; }

		int m_iID = 0;
		int m_iOrder = 50; // those with a smaller one are drawn first
		Toshi::TVector3 m_oPosition = Toshi::TVector3::VEC_ZERO;
		Toshi::TGUIColour m_oColour;
		Symbol m_eSymbol = SYMBOL_NONE;
		unsigned int m_uiFlags = 0;
		int m_iFrame = -1; // when it was last added
		float m_fAge = 0.0f;
	};

	ARadarHudElement();
	~ARadarHudElement() override;

	bool Init() override;
	void SetPosition(int x, int y) override;
	void SetHudVisibility(AGUIGameHUD::HUDComponents components) override;

	void SetViewer(const Toshi::TVector3& position, const Toshi::TVector3& facing, float range);
	// Adds a target or changes the one with the number. Null if there are too many (70).
	Target* AddTarget(int id, const Toshi::TVector3& position, Target::Symbol symbol, const Toshi::TGUIColour& colour);
	Target* FindTarget(int id) const;                 // or null
	int GetNewTargetID() { return m_iNewTargetID--; } // for what isn't a unit

protected:
	void Imp_UpdateAesthetics(float deltaTime) override;
	virtual bool OnPaintRadar(Toshi::TGUIWidget* widget, Toshi::TGUIWidgetPaintEvent* event);

private:
	using PaintListener = Toshi::TListener<ARadarHudElement, Toshi::TGUIWidget, Toshi::TGUIWidgetPaintEvent>;

	static bool TSTDCALL OnPaint(ARadarHudElement* element, Toshi::TGUIWidget* widget,
	                             Toshi::TGUIWidgetPaintEvent* event);
	static bool TSTDCALL OnPaintBefore(ARadarHudElement* element, Toshi::TGUIWidget* widget,
	                                   Toshi::TGUIWidgetPaintEvent* event);
	static bool TSTDCALL OnPaintAfter(ARadarHudElement* element, Toshi::TGUIWidget* widget,
	                                  Toshi::TGUIWidgetPaintEvent* event);

	void SetRange(float range);
	void RemoveTarget(Target& target);
	// From -1 to 1 within the range, and at the edge outside of it.
	Toshi::TVector2 GetPlace(const Toshi::TVector3& position) const;
	void DrawTarget(Toshi::TGUIDisplayContext& context, const Target& target) const;
	void DrawCorners(Toshi::TGUIDisplayContext& context, float age, int x, int y, int width, int height) const;

	static constexpr int MAX_TARGETS = 70;
	static constexpr int NUM_PICTURES = 19;

	int m_iNewTargetID = -1;
	int m_iCentreX = 0;
	int m_iCentreY = 0;
	float m_fScale = 1.0f; // pixels per unit of length
	Toshi::TVector3 m_oViewer = Toshi::TVector3::VEC_ZERO;
	Toshi::TVector2 m_oFacing = Toshi::TVector2::VEC_ZERO;
	float m_fAngle = 0.0f;
	float m_fRange = 0.0f;
	float m_fInverseRange = 1.0f;
	Toshi::TGUIWidget* m_pRadar = nullptr;
	Toshi::TGUITextureSection* m_apPictures[NUM_PICTURES]{};
	std::vector<Target> m_aTargets;
	Toshi::TNodeList<Target> m_oFreeTargets;
	Toshi::THashMap<int, Target*> m_oTargets;
	PaintListener m_oPaintListener;
	PaintListener m_oBeforeListener;
	PaintListener m_oAfterListener;
};
