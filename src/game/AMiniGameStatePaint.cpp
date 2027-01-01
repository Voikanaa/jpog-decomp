// What a small game draws on the screen: the scope, the camera's frame and the marks around the targets
// (AMiniGameState).

#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/AGUISystem.h"
#include "game/AMiniGameState.h"
#include "game/AScopeCamera.h"
#include "game/ASteer.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "game/AVisibleUnit.h"
#include "game/GameKernel.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguirenderer/PGUITRDisplayContext.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSkeleton.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using Toshi::TGUIColour;
using Toshi::TGUIDisplayContext;
using Toshi::TGUIRectangle;
using Toshi::TGUIScreen;
using Toshi::TGUIScreenPaintEvent;
using Toshi::TGUITextureSection;
using Toshi::TManagedPtr;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TVector2;
using Toshi::TVector3;

const char* AMiniGameState::sm_cazAimCursorTextureNames[] = {
    "Scope",
    "ScopeMarkerBig_Left",
    "ScopeMarkerBig_Right",
    "ScopeMarkerBig_Up",
    "ScopeMarkerBig_Down",
    "ScopeMarkerSmall_Left",
    "ScopeMarkerSmall_Right",
    "ScopeMarkerSmall_Up",
    "ScopeMarkerSmall_Down",
    "ScopeMarkerArrow_Left",
    "ScopeMarkerArrow_Right",
    "ScopeMarkerArrow_Up",
    "ScopeMarkerArrow_Down",
};
const char* AMiniGameState::sm_cazZoomScopeTextureNames[] = {
    "sniper_scope_zoom1",
    "sniper_scope_zoom2",
    "sniper_scope_zoom3",
    "sniper_scope_zoom4",
    "sniper_scope_blackout_corner1",
    "sniper_scope_blackout_corner2",
    "sniper_scope_blackout_corner3",
    "sniper_scope_blackout_corner4",
};
const char* AMiniGameState::sm_cazArrowTextureNames[] = {"target_arrow_up", "target_arrow_right", "target_arrow_down",
                                                         "target_arrow_left"};
const char* AMiniGameState::sm_caScopeOverlayTextureNames[] = {
    "CMask_Center1",       "CMask_Center2",       "CMask_Center3",         "CMask_Center4",
    "CMask_Corner1",       "CMask_Corner2",       "CMask_Corner3",         "CMask_Corner4",
    "CMask_VerticalEdge1", "CMask_VerticalEdge2", "CMask_HorizontalEdge1", "CMask_HorizontalEdge2",
};
const Toshi::TCString AMiniGameState::sm_coHighlightRecticalTextureName("hunt_target");
const Toshi::TCString AMiniGameState::sm_coBlankTexture("BlankTexture");
const int AMiniGameState::sm_caiZoomScopeOffsetX[] = {-1, 0, -1, 0, -1, 0, -1, 0};
const int AMiniGameState::sm_caiZoomScopeOffsetY[] = {-1, -1, 0, 0, -1, -1, 0, 0};
const float AMiniGameState::sm_caiZoomScopeScaleX[] = {1.0f, 1.0f, 1.0f, 1.0f, 3.5f, 3.5f, 3.5f, 3.5f};
const float AMiniGameState::sm_caiZoomScopeScaleY[] = {1.0f, 1.0f, 1.0f, 1.0f, 3.5f, 3.5f, 3.5f, 3.5f};
const float AMiniGameState::sm_fFlashDuration = 1.0f;
const int AMiniGameState::sm_iMoneyFloatHeight = 8;
const int AMiniGameState::sm_ciBlackoutArrayIndex = 7;
const int AMiniGameState::sm_ciZoomScopeArrayIndex = 0;
const TMatrix44 AMiniGameState::sm_oArrowLightDir(0.47f, -0.74f, 0.47f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                  0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
const TMatrix44 AMiniGameState::sm_oLightColour(0.2f, 0.6f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                0.0f, 0.0f, 0.0f, 0.0f);

namespace
{

const TGUIColour WHITE;

// With a place for its top left corner.
void DrawSection(TGUIDisplayContext& context, const TGUITextureSection* section, int x, int y)
{
	context.DrawTextureSection(section, WHITE, x, y, section->GetWidth(), section->GetHeight(), Toshi::ALIGN_START,
	                           Toshi::ALIGN_START);
}

void DrawStretched(TGUIDisplayContext& context, const TGUITextureSection* section, int x, int y, int width, int height,
                   const TGUIColour& colour = WHITE)
{
	context.DrawTextureSection(section, colour, x, y, width, height, Toshi::ALIGN_STRETCH, Toshi::ALIGN_STRETCH);
}

float GetDeltaTime()
{
	return jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
}

} // namespace

bool AMiniGameState::Arrow::OnUpdate(float)
{
	if (m_pModel)
	{
		m_pModel->SetQuatDirect(m_oRotation);
		m_pModel->SetTranslateDirect(TVector3::VEC_ZERO);
	}
	return true;
}

void AMiniGameState::Arrow::LoadModel(const TGUIRectangle& box)
{
	SetViewRectangle(box);
	m_pModel = SetModel("arrow", "Data/Models");
	SetViewRadius(4.0f);
	SetViewAngle(TMath::PI / 180.0f * 20.0f);
	SetState(STATE_VISIBLE, true);
	Toshi::TLightingNode& light = *GetLight(0);
	light.SetAmbientColour(Toshi::TVector4(0.0f, 0.3f, 0.0f, 0.0f));
	light.SetLightDirectionMatrix(sm_oArrowLightDir);
	light.SetLightColourMatrix(sm_oLightColour);
}

void AMiniGameState::Arrow::PointAt(const TVector3& viewer, const TVector3& facing, const TVector3& target)
{
	const TVector3 offset = target - viewer;
	const float toTarget = static_cast<float>(std::atan2(static_cast<double>(offset.x), static_cast<double>(offset.z)));
	const float ahead = static_cast<float>(std::atan2(static_cast<double>(facing.x), static_cast<double>(facing.z)));
	m_fAngle = toTarget - ahead;
	m_oRotation.SetFromEulerRollPitchYaw(0.0f, m_fAngle + TMath::PI, 0.0f);
}

void AMiniGameState::ShowHudElements()
{
	jpog::AddRenderObject(&m_oArrow, 0);
	m_oArrow.SetState(Toshi::TGUIWidget::STATE_VISIBLE, true);
	m_oScoreHud.SetVisible(m_bScoreShown);
	m_oTimeLeftHud.SetVisible(m_bTimeShown);
	m_oStatsHud.SetVisible(m_bStatsShown);
	m_oRadarHud.SetVisible(m_bRadarShown);
	m_oMouseHud.SetVisible(m_bMouseContextShown);
	GetMessageHUD()->SetVisible(m_bStatsShown);
	m_oUnitSelectionHud.SetVisible(true);
	m_oPaintListener.Disconnect();
	m_oPaintListener.Connect(AGUISystem::GetGUISystem()->GetScreen()->GetPaintEmitter(), this, OnGUIPaintHandler, 0);
}

void AMiniGameState::HideHudElements()
{
	if (!m_bFadingIn)
		m_oPaintListener.Disconnect();
	m_oScoreHud.SetVisible(false);
	m_oTimeLeftHud.SetVisible(false);
	m_oStatsHud.SetVisible(false);
	m_oRadarHud.SetVisible(false);
	m_oMouseHud.SetVisible(false);
	SetShootAimHudVisible(false);
	GetMessageHUD()->SetVisible(false);
	m_oUnitSelectionHud.SetVisible(false);
	for (AMiniGameMsgHudElement& hud : m_aMoneyHuds)
		hud.SetVisible(false);
	m_oArrow.SetState(Toshi::TGUIWidget::STATE_VISIBLE, false);
	jpog::RemoveRenderObject(&m_oArrow);
}

void AMiniGameState::EnableFadeIn()
{
	m_bFadingIn = true;
	m_fFadeDelay = 1.0f;
	m_fFadeTime = -1.0f; // it begins with OnInsertion
	m_fFadeDuration = 2.5f;
	m_oPaintListener.Disconnect();
	m_oPaintListener.Connect(AGUISystem::GetGUISystem()->GetScreen()->GetPaintEmitter(), this, OnGUIPaintHandler, 0);
}

bool AMiniGameState::OnGUIPaintHandler(AMiniGameState* state, TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	return state->OnGUIPaint(screen, event);
}

// Before the GUI, and the fading in front of it.
bool AMiniGameState::OnGUIPaint(TGUIScreen* screen, TGUIScreenPaintEvent* event)
{
	if (event->m_ePhase == TGUIScreenPaintEvent::PHASE_END)
	{
		PaintFadeIn(*screen);
		return true;
	}
	if (!m_bActive)
		return true;
	if (m_bTargetMarks)
		DrawTargets(screen->GetDisplayContext(), GetDeltaTime());
	if (m_eState == STATE_SHOOT)
		return OnGUIPaint_Shoot(screen, event);
	if (m_eState == STATE_TAKE_PHOTO)
		return OnGUIPaint_TakePhoto(screen, event);
	return true;
}

void AMiniGameState::PaintFadeIn(TGUIScreen& screen)
{
	if (!m_bFadingIn || m_fFadeTime < 0.0f)
		return;
	if (m_fFadeDelay > 0.0f)
	{
		m_fFadeDelay -= GetDeltaTime();
	}
	else
	{
		m_fFadeTime += GetDeltaTime();
		if (m_fFadeTime > m_fFadeDuration)
			m_bFadingIn = false;
	}
	float alpha = 1.0f - m_fFadeTime / m_fFadeDuration;
	TMath::Clip(alpha, 0.0f, 1.0f);
	screen.GetDisplayContext()->DrawFilledRectangle(0, 0, screen.GetWidth(), screen.GetHeight(),
	                                                TGUIColour(0.0f, 0.0f, 0.0f, alpha));
}

// The middle of the scope, and four markers around it that are further away until the next shot is possible.
bool AMiniGameState::OnGUIPaint_Shoot(TGUIScreen* screen, TGUIScreenPaintEvent*)
{
	using Constants = AConstantTypes;
	constexpr int MARKERS_BIG = 1;
	constexpr int MARKERS_SMALL = 5;
	AScopeCamera* camera = GetScopeCamera();
	if (!camera)
		return true;
	TGUIDisplayContext& context = *screen->GetDisplayContext();
	const TVector2 cursor = camera->GetAimCursorInScreenCoords();
	const int x = static_cast<int>(cursor.x);
	const int y = static_cast<int>(cursor.y);
	const bool isZoomed = IsScopeZoomedIn();
	if (isZoomed)
	{
		PaintScope(*screen, cursor);
	}
	else
	{
		const TGUITextureSection* middle = m_apAimCursor[0];
		DrawSection(context, middle, x - middle->GetWidth() / 2, y - middle->GetHeight() / 2);
	}

	const auto get = [](Constants::eIntConstants constant)
	{ return static_cast<float>(AConstants::GetIntConstant(constant)); };
	static const float maxTime = AConstants::GetFloatConstant(Constants::MiniGameMaxReticalTime);
	float spread = (m_fWaitToShoot - GetCurTime()) / maxTime;
	TMath::Clip(spread, 0.0f, 1.0f);
	if (spread < TMath::FLOATEPSILON)
	{
		// They move a little while the player aims at something.
		constexpr double BREATH = 0.1f;
		const double wave = std::sin(static_cast<double>(TMath::TWO_PI * m_fAimTime - TMath::HALF_PI));
		spread = static_cast<float>(wave * BREATH + BREATH + static_cast<double>(spread));
		TMath::Clip(spread, 0.0f, 1.0f);
	}
	const int width = static_cast<int>(TMath::LERP(
	    get(isZoomed ? Constants::MiniGameMinReticalPtDistX_Zoomed : Constants::MiniGameMinReticalPtDistX),
	    get(isZoomed ? Constants::MiniGameMaxReticalPtDistX_Zoomed : Constants::MiniGameMaxReticalPtDistX), spread));
	const int height = static_cast<int>(TMath::LERP(
	    get(isZoomed ? Constants::MiniGameMinReticalPtDistY_Zoomed : Constants::MiniGameMinReticalPtDistY),
	    get(isZoomed ? Constants::MiniGameMaxReticalPtDistY_Zoomed : Constants::MiniGameMaxReticalPtDistY), spread));

	const TGUITextureSection* const* markers = &m_apAimCursor[isZoomed ? MARKERS_BIG : MARKERS_SMALL];
	const int left = x - width / 2;
	const int top = y - width / 2; // quirk `game-paint-height`: not the height
	DrawSection(context, markers[0], left, y - markers[0]->GetHeight() / 2);
	DrawSection(context, markers[1], left + width - markers[1]->GetWidth(), y - markers[1]->GetHeight() / 2);
	DrawSection(context, markers[2], x - markers[2]->GetWidth() / 2, top);
	DrawSection(context, markers[3], x - markers[3]->GetWidth() / 2, top + height - markers[3]->GetHeight());
	return true;
}

// The scope in the middle of a black screen.
void AMiniGameState::PaintScope(TGUIScreen& screen, const TVector2& cursor)
{
	constexpr float MAX_ALPHA = 0.7647059f;
	TGUIDisplayContext& context = *screen.GetDisplayContext();
	const PGUITRDisplayContext& scaled = *AGUISystem::GetGUISystem()->GetDisplayContext(); // the same
	const float alpha = m_fZoomLevel * MAX_ALPHA;
	const auto scale = [](int size, float factor, float contextScale)
	{
		return static_cast<int>(static_cast<float>(static_cast<int>(static_cast<float>(size) * factor)) * contextScale);
	};
	const TGUIColour white(1.0f, 1.0f, 1.0f, alpha);
	for (size_t i = 0; i < std::size(m_apZoomScope); ++i)
	{
		const TGUITextureSection* section = m_apZoomScope[i];
		const int width = scale(section->GetWidth(), sm_caiZoomScopeScaleX[i], scaled.GetScaleX());
		const int height = scale(section->GetHeight(), sm_caiZoomScopeScaleY[i], scaled.GetScaleY());
		DrawStretched(
		    context, section, static_cast<int>(static_cast<float>(sm_caiZoomScopeOffsetX[i] * width) + cursor.x),
		    static_cast<int>(static_cast<float>(sm_caiZoomScopeOffsetY[i] * height) + cursor.y), width, height, white);
	}

	const TGUIColour black(0.0f, 0.0f, 0.0f, alpha);
	const TGUITextureSection* corner = m_apZoomScope[sm_ciBlackoutArrayIndex];
	const int halfWidth = scale(corner->GetWidth(), sm_caiZoomScopeScaleX[sm_ciBlackoutArrayIndex], scaled.GetScaleX());
	const int halfHeight =
	    scale(corner->GetHeight(), sm_caiZoomScopeScaleY[sm_ciBlackoutArrayIndex], scaled.GetScaleY());
	const int left = screen.GetWidth() / 2 - halfWidth;
	const int right = screen.GetWidth() / 2 + halfWidth;
	const int top = screen.GetHeight() / 2 - halfHeight;
	const int bottom = screen.GetHeight() / 2 + halfHeight;
	context.DrawFilledRectangle(0, 0, left, screen.GetHeight(), black);
	context.DrawFilledRectangle(right, 0, screen.GetWidth(), screen.GetHeight(), black);
	context.DrawFilledRectangle(left, 0, right, top, black);
	context.DrawFilledRectangle(left, bottom, right, screen.GetHeight(), black);
}

// The flash, and the frame of the camera's picture.
bool AMiniGameState::OnGUIPaint_TakePhoto(TGUIScreen* screen, TGUIScreenPaintEvent*)
{
	constexpr float FLASH_FADES = 0.7f;
	TGUIDisplayContext& context = *screen->GetDisplayContext();
	const int width = screen->GetWidth();
	const int height = screen->GetHeight();
	if (m_eState == STATE_TAKE_PHOTO)
		context.DrawFilledRectangle(0, 0, width, height,
		                            TGUIColour(1.0f, 1.0f, 1.0f, m_fFlashTime < FLASH_FADES ? m_fFlashTime : 1.0f));

	// All have the size of the first corner.
	const TGUITextureSection* const* centres = &m_apPhotoFrame[0];
	const TGUITextureSection* const* corners = &m_apPhotoFrame[4];
	const TGUITextureSection* const* edges = &m_apPhotoFrame[8];
	const int cornerWidth = corners[0]->GetWidth();
	const int cornerHeight = corners[0]->GetHeight();
	const int centreHeight = cornerHeight * 3 / 4;
	const int x = width / 2;
	const int y = height / 2;
	DrawStretched(context, centres[0], x - cornerWidth, y - centreHeight, cornerWidth, centreHeight);
	DrawStretched(context, centres[1], x, y - centreHeight, cornerWidth, centreHeight);
	DrawStretched(context, centres[2], x, y, cornerWidth, centreHeight);
	DrawStretched(context, centres[3], x - cornerWidth, y, cornerWidth, centreHeight);

	// Quirk `photo-corners`: they stay where they were the first time, also with another resolution.
	static const int right = width - cornerWidth;
	static const int bottom = height - cornerHeight;
	DrawStretched(context, corners[0], 0, 0, cornerWidth, cornerHeight);
	DrawStretched(context, corners[1], right, 0, cornerWidth, cornerHeight);
	DrawStretched(context, corners[2], 0, bottom, cornerWidth, cornerHeight);
	DrawStretched(context, corners[3], right, bottom, cornerWidth, cornerHeight);

	const int edgeWidth = width - 2 * cornerWidth;
	const int edgeHeight = height - 2 * cornerHeight;
	DrawStretched(context, edges[0], 0, cornerHeight, edges[0]->GetWidth(), edgeHeight);
	DrawStretched(context, edges[1], width - edges[1]->GetWidth(), cornerHeight, edges[1]->GetWidth(), edgeHeight);
	DrawStretched(context, edges[2], cornerWidth, 0, edgeWidth, edges[2]->GetHeight());
	DrawStretched(context, edges[3], cornerWidth, height - edges[3]->GetHeight(), edgeWidth, edges[3]->GetHeight());
	return true;
}

bool AMiniGameState::Target::IsOnScreen() const
{
	AUnit* unit = m_pUnit ? m_pUnit->GetUnit() : nullptr;
	if (!unit)
		return false;
	TVector3 place = unit->GetSteer().GetPosition();
	jpog::ConvertToScreenCoords(place);
	const TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
	const int x = static_cast<int>(place.x);
	const int y = static_cast<int>(place.y);
	return x >= AGUISystem::SCREEN_MARGIN_LEFT && x < screen.GetWidth() - AGUISystem::SCREEN_MARGIN_RIGHT &&
	       y >= AGUISystem::SCREEN_MARGIN_TOP && y < screen.GetHeight() - AGUISystem::SCREEN_MARGIN_BOTTOM;
}

void AMiniGameState::Target::Draw(float deltaTime, TGUIDisplayContext& context, const TGUITextureSection* picture,
                                  bool isCurrent)
{
	static const TGUIColour COLOURS[] = {TGUIColour(0.1f, 0.1f, 0.1f, 1.0f), TGUIColour(0.816f, 0.349f, 0.286f, 1.0f),
	                                     TGUIColour(0.533f, 0.949f, 0.388f, 1.0f),
	                                     TGUIColour(0.537f, 0.667f, 0.957f, 1.0f),
	                                     TGUIColour(0.345f, 0.945f, 0.91f, 1.0f)};
	static const TGUIColour CURRENT(1.0f, 0.0f, 0.0f, 1.0f);
	constexpr float ALPHA = 200.0f;
	constexpr float ALPHA_CURRENT = 255.0f;
	if (!picture)
		return;
	TGUIRectangle box{0, 0, 0, 0};
	const bool isVisible = AMiniGameState::GetScreenBBox(m_pUnit, box);
	if (!isVisible && m_eMark != MARK_HIDDEN)
		SetMark(MARK_HIDDEN);

	const float zoomTime = AConstants::GetFloatConstant(AConstantTypes::TargetRecticalZoomTime);
	float strength = 1.0f;
	switch (m_eMark)
	{
	case MARK_HIDDEN:
		if (isVisible)
			SetMark(MARK_FADES_IN);
		return;
	case MARK_FADES_IN:
		m_fMarkTime += deltaTime;
		strength = std::min(m_fMarkTime / zoomTime, 1.0f);
		break;
	case MARK_FADES_OUT:
		if (m_fMarkTime <= 0.0f)
			return;
		m_fMarkTime -= deltaTime;
		strength = std::min(m_fMarkTime / (zoomTime * 0.5f), 1.0f);
		break;
	default:
		break;
	}

	TGUIColour colour = isCurrent ? CURRENT : COLOURS[m_eColour];
	colour.m_uiAlpha = static_cast<unsigned char>(static_cast<int>((isCurrent ? ALPHA_CURRENT : ALPHA) * strength));
	if (!isCurrent)
	{
		box.iX += box.iWidth / 4;
		box.iY += box.iHeight / 4;
		box.iWidth /= 2;
		box.iHeight /= 2;
	}
	DrawStretched(context, picture, box.iX, box.iY, box.iWidth, box.iHeight, colour);
	if (m_eMark == MARK_FADES_IN && m_fMarkTime > zoomTime)
		SetMark(MARK_SHOWN);
}

// Marks at most eight besides the current one.
void AMiniGameState::DrawTargets(TGUIDisplayContext* context, float deltaTime)
{
	constexpr int MAX_MARKS = 8;
	const TVector3 centre = GetOwner()->GetSteer().GetPosition();
	int count = 0;
	bool isFull = false;
	for (Target* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		AUnit* unit = target->m_pUnit ? target->m_pUnit->GetUnit() : nullptr;
		if (!unit || !target->IsOnScreen())
		{
			if (unit && target->m_bCurrent && m_eState == STATE_SHOOT)
			{
				target->SetMark(Target::MARK_HIDDEN);
				DrawArrowToTarget(*context, *target);
			}
			else if (target->m_eMark != Target::MARK_HIDDEN)
			{
				target->SetMark(Target::MARK_HIDDEN);
			}
			continue;
		}

		// These keep the time of the mark.
		const float range = m_fCurrTargetDrawDistance * m_fCurrTargetDrawDistance;
		if (isFull || TVector3::DistanceSq(unit->GetSteer().GetPosition(), centre) >= range)
		{
			target->m_eMark = Target::MARK_FADES_OUT;
		}
		else
		{
			if (target->m_eMark == Target::MARK_SHOWN ||
			    (target->m_eMark == Target::MARK_FADES_IN && !target->m_bCurrent))
				++count;
			if (target->m_eMark == Target::MARK_FADES_OUT || target->m_eMark == Target::MARK_HIDDEN)
				target->m_eMark = Target::MARK_FADES_IN;
			isFull = count >= MAX_MARKS;
		}
		target->Draw(deltaTime, *context, m_pTargetMark, target->m_bCurrent);
	}
}

// At the edge of the screen on the side where the target is.
void AMiniGameState::DrawArrowToTarget(TGUIDisplayContext& context, const Target& target)
{
	enum Side : int
	{
		SIDE_UP,
		SIDE_RIGHT,
		SIDE_DOWN,
		SIDE_LEFT,
		NUM_SIDES
	};
	AScopeCamera* camera = GetScopeCamera();
	if (!camera)
		return;
	TVector3 facing;
	camera->GetFacing(facing);
	const TVector3 position = target.m_pUnit->GetUnit()->GetSteer().GetPosition();
	const TVector3 offset = position - camera->GetPosition();
	TVector2 direction(offset.x, offset.z);
	TVector2 ahead(facing.x, facing.z);
	ahead.Normalise();
	direction.Normalise();
	const float angle = static_cast<float>(std::atan2(static_cast<double>(TVector2::CrossProduct(direction, ahead)),
	                                                  static_cast<double>(TVector2::DotProduct(ahead, direction))));

	TVector2 size;
	ACamera::GetGuiScreenSize(size);
	const auto marginLeft = static_cast<float>(AGUISystem::SCREEN_MARGIN_LEFT);
	const auto marginRight = static_cast<float>(AGUISystem::SCREEN_MARGIN_RIGHT);
	bool isAt[NUM_SIDES] = {};
	TVector2 place;
	if (std::fabs(static_cast<double>(angle)) > static_cast<double>(TMath::HALF_PI))
	{
		// Behind the player.
		const Side side = angle > 0.0f ? SIDE_RIGHT : SIDE_LEFT;
		isAt[side] = true;
		place = TVector2(side == SIDE_RIGHT ? size.x - marginRight : marginLeft, size.y / 2.0f);
	}
	else
	{
		TVector2 screen;
		jpog::ConvertToScreenCoords(*camera, position, screen);
		TVector2 first;
		TVector2 last;
		ACamera::ConvertGuiScreenToRenderScreen(TVector2(marginLeft, static_cast<float>(AGUISystem::SCREEN_MARGIN_TOP)),
		                                        first);
		ACamera::ConvertGuiScreenToRenderScreen(
		    TVector2(size.x - marginRight, size.y - static_cast<float>(AGUISystem::SCREEN_MARGIN_BOTTOM)), last);
		TVector2 centre;
		ACamera::GetRenderScreenSize(centre);
		centre = TVector2(centre.x / 2.0f, centre.y / 2.0f);
		isAt[SIDE_UP] = ClipArrowTargetPos(screen, centre, first, TVector2(last.x, first.y));
		isAt[SIDE_DOWN] = ClipArrowTargetPos(screen, centre, TVector2(first.x, last.y), last);
		isAt[SIDE_LEFT] = ClipArrowTargetPos(screen, centre, first, TVector2(first.x, last.y));
		isAt[SIDE_RIGHT] = ClipArrowTargetPos(screen, centre, TVector2(last.x, first.y), last);
		ACamera::ConvertRenderScreenToGuiScreen(screen, place);
	}

	// If there are more, the last one of these counts.
	const TGUITextureSection* picture = nullptr;
	float x = 0.0f;
	float y = 0.0f;
	for (const Side side : {SIDE_UP, SIDE_DOWN, SIDE_LEFT, SIDE_RIGHT})
	{
		if (!isAt[side])
			continue;
		picture = m_apArrows[side];
		const int width = picture->GetWidth();
		const int height = picture->GetHeight();
		const bool isVertical = side == SIDE_UP || side == SIDE_DOWN;
		x = place.x - static_cast<float>(isVertical ? width / 2 : side == SIDE_RIGHT ? width : 0);
		y = place.y - static_cast<float>(!isVertical ? height / 2 : side == SIDE_DOWN ? height : 0);
	}
	if (picture)
		DrawStretched(context, picture, static_cast<int>(x), static_cast<int>(y), picture->GetWidth(),
		              picture->GetHeight());
}

// Moves the position to where the way to it from the centre crosses the line. False if it doesn't.
bool AMiniGameState::ClipArrowTargetPos(TVector2& position, const TVector2& centre, const TVector2& lineStart,
                                        const TVector2& lineEnd)
{
	TVector2 crossing;
	if (!TMath::LineSegmentVsLine2D(position, centre, lineStart, lineEnd, crossing))
		return false;
	position = crossing;
	return true;
}

namespace
{

// ARenderer::ConvertBBoxToScreenCoords: a square around a sphere.
TGUIRectangle GetScreenSquare(const TVector3& centre, float radius)
{
	constexpr float MIN_RADIUS = 4.0f;
	TVector3 side = TVector3::VEC_POSX;
	side.Multiply(std::max(radius, MIN_RADIUS));
	side.RotateY(ACameraManager::GetCameraManager()->GetActiveCamera()->GetRotation() + Toshi::TMath::PI);
	TVector3 left = centre + side;
	TVector3 right = centre - side;
	jpog::ConvertToScreenCoords(left);
	jpog::ConvertToScreenCoords(right);
	const float size = right.x - left.x;
	return {static_cast<int>(left.x), static_cast<int>(left.y - size / 2.0f), static_cast<int>(size),
	        static_cast<int>(size)};
}

} // namespace

bool AMiniGameState::GetScreenBBox(const Toshi::TManagedPtr<AUnitProxy>& unit, TGUIRectangle& rectangle)
{
	AUnit* pointer = unit ? unit->GetUnit() : nullptr;
	return pointer && GetScreenBBox(pointer, rectangle);
}

bool AMiniGameState::GetScreenBBox(AUnit* unit, TGUIRectangle& rectangle)
{
	TVector3 centre;
	GetUnitCollisionCentre(unit, centre);
	TVector3 place = centre;
	jpog::ConvertToScreenCoords(place);
	const int x = static_cast<int>(place.x);
	const int y = static_cast<int>(place.y);
	const Toshi::TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
	if (x < 0 || x >= screen.GetWidth() || y < 0 || y >= screen.GetHeight())
		return false;
	rectangle = GetScreenSquare(centre, GetUnitCollisionRadius(unit));
	return true;
}

void AMiniGameState::GetUnitCollisionCentre(AUnit* unit, TVector3& centre)
{
	if (!unit)
		return;
	unit->GetSteerPointer()->GetPosition(centre);
	if (!unit->IsA(AVisibleUnit::m_sClass))
		return;
	AAnimatableObject* object = static_cast<AVisibleUnit*>(unit)->GetAnimatableObject();
	TVector3 offset;
	if (const Toshi::TSkeletonBone* bone = object->GetBoneByName("Center"))
	{
		const TVector3& translation = jpog::GetBaseTranslation(*bone);
		const TVector3 facing = unit->GetSteerPointer()->GetFacingDir();
		const float angle =
		    static_cast<float>(std::atan2(static_cast<double>(facing.x), static_cast<double>(facing.z)));
		// The model stands up along its z axis.
		offset = TVector3(translation.x, 0.0f, translation.y);
		offset.RotateY(angle + Toshi::TMath::PI);
	}
	else
	{
		AUnitSelection::GetExactUnitPosition(unit, offset);
	}
	centre += offset; // quirk `game-target-bone`: without the bone it is the unit's position twice
}

float AMiniGameState::GetUnitCollisionRadius(AUnit* unit)
{
	return unit ? unit->GetTrait(TRAIT_COLLISION_RADIUS) : -1.0f;
}
