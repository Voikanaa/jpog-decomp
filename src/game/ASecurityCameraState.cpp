#include "game/ASecurityCameraState.h"

#include "game/AGUISystem.h"
#include "game/AScopeCamera.h"
#include "game/ASecurityCameraComponent.h"
#include "game/AUnitProxy.h"
#include "game/AVisibleUnit.h"
#include "game/UnitLink.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIScreen;
using Toshi::TGUIScreenPaintEvent;
using Toshi::TInputInterface;
using Toshi::TManagedPtr;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(ASecurityCameraState, AMiniGameState)

const char* ASecurityCameraState::sm_caOverlayTextureNames[] = {"cfilter1", "icon_bubble_health"};
const Toshi::TCString ASecurityCameraState::sm_sCameraLocatorName("bld_camera1");
const float ASecurityCameraState::sm_fFilterAlpha = 0.5f;
const float ASecurityCameraState::sm_fRecordIconFlashInterval = 1.0f;

namespace
{

ASecurityCameraComponent* FindCamera(AUnit& building)
{
	return static_cast<ASecurityCameraComponent*>(
	    static_cast<AVisibleUnit&>(building).GetComponent(ASecurityCameraComponent::m_sClass));
}

} // namespace

ASecurityCameraState::ASecurityCameraState(TManagedPtr<AUnitProxy> owner)
    : AMiniGameState(owner), m_pCamera(FindCamera(*owner->GetUnit()))
{
}

ASecurityCameraState::ASecurityCameraState(AUnit* owner) : AMiniGameState(owner), m_pCamera(FindCamera(*owner))
{
}

ASecurityCameraState::~ASecurityCameraState() = default;

bool ASecurityCameraState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	return AMiniGameState::ProcessCommand(command, widget);
}

bool ASecurityCameraState::OnUpdate(float deltaTime)
{
	const bool isHandled = AMiniGameState::OnUpdate(deltaTime);
	if (m_eViewState == VIEW_AUTOMATIC)
		AutomaticCameraControl(deltaTime);
	// Quirk `camera-record-icon`: the original doesn't count the time down, but begins again with each frame.
	m_fRecordIconTime = -deltaTime;
	if (m_fRecordIconTime <= 0.0f)
	{
		m_fRecordIconTime = sm_fRecordIconFlashInterval;
		ToggleRecordIcon();
	}
	return isHandled;
}

void ASecurityCameraState::OnInsertion()
{
	AMiniGameState::OnInsertion();
	LoadOverlayTextures();
	m_bScoreShown = false;
	m_bTimeShown = false;
	m_bRadarShown = false;
	m_bStatsShown = false;
	EnableTargettingRectical(false);
	m_pCamera->ForceFacingUpdate(true);
}

void ASecurityCameraState::OnRemoval()
{
	AMiniGameState::OnRemoval();
	m_pCamera->ForceFacingUpdate(false);
}

void ASecurityCameraState::OnActivate()
{
	AMiniGameState::OnActivate();
	AttachScopeCamera();
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
}

void ASecurityCameraState::OnDeactivate()
{
	AMiniGameState::OnDeactivate();
	if (m_pCamera)
		m_pCamera->ShowCameraAttachment();
}

// The stick does nothing while the camera turns by itself.
bool ASecurityCameraState::ProcessInput_View(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (m_eViewState != VIEW_PLAYER && event->GetEventType() == TInputInterface::EVENT_AXIS_ABSOLUTE)
		return true;
	return AMiniGameState::ProcessInput_View(event, map);
}

// The filter covers each quarter of the screen.
bool ASecurityCameraState::OnGUIPaint(TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	constexpr float STRENGTH = 0.8f;
	static const Toshi::TGUIColour colour(1.0f, 1.0f, 1.0f, sm_fFilterAlpha * STRENGTH);
	if (event->m_ePhase == TGUIScreenPaintEvent::PHASE_END)
		return true;
	Toshi::TGUIDisplayContext& context = *screen->GetDisplayContext();
	const int width = screen->GetWidth() / 2;
	const int height = screen->GetHeight() / 2;
	for (const int y : {0, height})
		for (const int x : {0, width})
			context.DrawTextureSection(m_apOverlay[0], colour, x, y, width, height, Toshi::ALIGN_STRETCH,
			                           Toshi::ALIGN_STRETCH);
	return true;
}

void ASecurityCameraState::AttachScopeCamera()
{
	SetScopeCameraAttachPoint(GetOwner(), sm_sCameraLocatorName, false);
	SetState_View();
	GetScopeCamera()->SetHorizBoundAngle(-1.0f);
	if (m_pCamera)
		m_pCamera->HideCameraAttachment();
}

bool ASecurityCameraState::IsRecordIconOn()
{
	return m_bRecordIconOn;
}

bool ASecurityCameraState::IsCameraViewState(CameraViewState state)
{
	return m_eViewState == state;
}

void ASecurityCameraState::SetCameraViewState(CameraViewState state)
{
	m_eViewState = state;
}

ASecurityCameraComponent* ASecurityCameraState::GetCameraComponent()
{
	return m_pCamera;
}

void ASecurityCameraState::AutomaticCameraControl(float)
{
	GetScopeCamera()->SetFacing(m_pCamera->CameraFacing().GetVector3XZ());
}

void ASecurityCameraState::LoadOverlayTextures()
{
	for (int i = 0; i < 2; ++i)
		m_apOverlay[i] = jpog::FindTextureSection(Toshi::TSystem::GetCStringPool()->Get(sm_caOverlayTextureNames[i]));
}

void ASecurityCameraState::ToggleRecordIcon()
{
	m_bRecordIconOn = false;
}
