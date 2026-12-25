#pragma once

#include "game/ARootState.h"
#include "game/DeclareClass.h"
#include "game/FeatureLock.h"
#include "toshi/kernel/TEvent.h"

namespace Toshi
{
class TGUIScreen;
class TGUIScreenPaintEvent;
} // namespace Toshi

// The screen becomes black and bright again, then another state follows (SimJP.exe).
class ADissolveState : public ARootState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	class ADissolveEvent
	{
	public:
		enum Type : int // our names
		{
			DISSOLVE_BEGIN = 0,
			DISSOLVE_BLACK = 1,
			DISSOLVE_END = 2
		};
		Type m_eType;
	};

	// Without a next state, the one below goes on. The times are in seconds.
	ADissolveState(ARootState* nextState = nullptr, float darkenTime = 1.0f, float blackTime = 0.75f,
	               float brightenTime = 1.0f);
	~ADissolveState() override;

	void ProcessControllerLoss(Toshi::TInputDevice* controller) override; // waits for the end
	bool ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map) override;
	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	bool ParentAllowed(ARootState& parent) override; // all
	virtual bool OnGUIPaint(Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event);

	Toshi::TEmitter<ADissolveState, ADissolveEvent>& GetDissolveEventEmitter();
	static bool TSTDCALL OnGUIPaintHandler(ADissolveState* state, Toshi::TGUIScreen* screen,
	                                       Toshi::TGUIScreenPaintEvent* event);

private:
	ARootState* m_pNextState; // ours, until it follows
	float m_fDarkenTime;
	float m_fBlackTime;
	float m_fBrightenTime;
	float m_fTime = 0.0f;
	bool m_bWasBlack = false;
	bool m_bIsControllerLost = false;
	jpog::FeatureLock m_oFeatureLock;
	Toshi::TListener<ADissolveState, Toshi::TGUIScreen, Toshi::TGUIScreenPaintEvent> m_oPaintListener;
	Toshi::TEmitter<ADissolveState, ADissolveEvent> m_oDissolveEmitter;
};
