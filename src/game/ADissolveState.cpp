#include "game/ADissolveState.h"

#include "game/ALostControllerState.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "game/ScreenShade.h"
#include "game/UnitLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADissolveState, ARootState)

ADissolveState::ADissolveState(ARootState* nextState, float darkenTime, float blackTime, float brightenTime)
    : m_pNextState(nextState), m_fDarkenTime(darkenTime), m_fBlackTime(blackTime), m_fBrightenTime(brightenTime),
      m_oDissolveEmitter(this)
{
}

ADissolveState::~ADissolveState()
{
	delete m_pNextState;
}

void ADissolveState::ProcessControllerLoss(Toshi::TInputDevice*)
{
	m_bIsControllerLost = true;
}

bool ADissolveState::ProcessInput(const Toshi::TInputInterface::InputEvent*, AInputMap*)
{
	return true;
}

bool ADissolveState::OnUpdate(float deltaTime)
{
	m_fTime += deltaTime;
	const float brightenStart = m_fDarkenTime + m_fBlackTime;
	if (m_fTime <= brightenStart + m_fBrightenTime)
	{
		// Not if an update is longer than the black time, as in the original.
		if (m_fTime > m_fDarkenTime && m_fTime <= brightenStart && !m_bWasBlack)
		{
			ADissolveEvent event{ADissolveEvent::DISSOLVE_BLACK};
			m_oDissolveEmitter.Throw(&event);
			m_bWasBlack = true;
		}
		return ARootState::OnUpdate(deltaTime);
	}
	const bool isControllerLost = m_bIsControllerLost; // the state goes now
	if (ARootState* next = m_pNextState)
	{
		m_pNextState = nullptr;
		GetParent()->TransferControl(next);
	}
	else
		RemoveSelf();
	if (isControllerLost)
		jpog::GetRootStateController().GetCurrentGameState().TransferControlTemporary(new ALostControllerState());
	return true;
}

void ADissolveState::OnInsertion()
{
	m_oPaintListener.Connect(jpog::GetGUIScreen()->GetPaintEmitter(), this, OnGUIPaintHandler, 0);
	ADissolveEvent event{ADissolveEvent::DISSOLVE_BEGIN};
	m_oDissolveEmitter.Throw(&event);
	ARootState::OnInsertion();
	m_oFeatureLock.Lock();
}

void ADissolveState::OnRemoval()
{
	ADissolveEvent event{ADissolveEvent::DISSOLVE_END};
	m_oDissolveEmitter.Throw(&event);
	m_oFeatureLock.Unlock();
	ARootState::OnRemoval();
}

bool ADissolveState::ParentAllowed(ARootState&)
{
	return true;
}

bool ADissolveState::OnGUIPaint(Toshi::TGUIScreen* screen, Toshi::TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase != Toshi::TGUIScreenPaintEvent::PHASE_END)
		return true;
	const float brightenStart = m_fDarkenTime + m_fBlackTime;
	float darkness = 1.0f;
	if (m_fTime <= m_fDarkenTime)
		darkness = m_fTime / m_fDarkenTime;
	else if (m_fTime > brightenStart)
		darkness = 1.0f - (m_fTime - brightenStart) / m_fBrightenTime;
	jpog::ShadeScreen(*screen, darkness);
	return true;
}

Toshi::TEmitter<ADissolveState, ADissolveState::ADissolveEvent>& ADissolveState::GetDissolveEventEmitter()
{
	return m_oDissolveEmitter;
}

bool TSTDCALL ADissolveState::OnGUIPaintHandler(ADissolveState* state, Toshi::TGUIScreen* screen,
                                                Toshi::TGUIScreenPaintEvent* event)
{
	return state->OnGUIPaint(screen, event);
}
