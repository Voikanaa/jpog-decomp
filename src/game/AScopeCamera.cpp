#include "game/AScopeCamera.h"

#include "game/AAnimatableObject.h"
#include "game/AConstants.h"
#include "game/AGUISystem.h"
#include "game/ALocator.h"
#include "game/ASteer.h"
#include "game/AVisibleUnit.h"
#include "game/UnitLink.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AScopeCamera, AWorldCamera)

namespace
{

using Types = AConstantTypes;

constexpr float NO_RECOIL = -1.0f;
constexpr int NO_LOCATOR = -1;
constexpr float MARGIN_X = 50.0f; // pixels
constexpr float MARGIN_Y = 40.0f;
constexpr float SCROLL_BORDER = 10.0f;

float GetYaw(const TVector3& direction)
{
	return static_cast<float>(std::atan2(static_cast<double>(direction.x), static_cast<double>(direction.z)));
}

double GetSinPitch(const TVector3& direction)
{
	return std::sin(static_cast<double>(-direction.y));
}

// How fast the view scrolls when the cursor is so far in the border.
float GetScroll(float distance, float border, float deltaTime, float speed)
{
	if (border > TMath::FLOATEPSILON)
		return distance / border * deltaTime * speed;
	const float size = std::fabs(distance);
	return size > TMath::FLOATEPSILON ? distance / size * deltaTime * speed : 0.0f;
}

} // namespace

AScopeCamera::AScopeCamera()
    : m_oAimMin(0.0f, 0.0f), m_fYaw(0.0f), m_fPitchOffset(0.0f), m_oScrollBorder(SCROLL_BORDER, SCROLL_BORDER),
      m_oBasePosition(TVector3::VEC_ZERO), m_oBaseFacing(TVector3::VEC_POSX), m_fMaxYaw(-1.0f),
      m_fMaxPitchUp(TMath::PI / 180.0f * 30.0f), m_fMaxPitchDown(TMath::PI / 180.0f * 45.0f), m_iLocator(NO_LOCATOR),
      m_fRecoilPitch(0.0f), m_fRecoilDuration(0.0f), m_fRecoilTime(NO_RECOIL), m_oScrollSpeed(0.5f, 0.5f),
      m_oUnused(TVector2::VEC_ZERO), m_oUnusedScale(1.0f, 1.0f), m_fUnused(0.1f)
{
	GetGuiScreenSize(m_oAimMax);
	m_oAimMax.x = -(static_cast<float>(AGUISystem::SCREEN_MARGIN_RIGHT) + MARGIN_X) + m_oAimMax.x;
	m_oAimMax.y = -(static_cast<float>(AGUISystem::DIALOG_MARGIN_BOTTOM) + MARGIN_Y) + m_oAimMax.y;
	TMath::Clip(m_oAimMin.x, static_cast<float>(AGUISystem::SCREEN_MARGIN_LEFT) + MARGIN_X, m_oAimMax.x);
	TMath::Clip(m_oAimMin.y, static_cast<float>(AGUISystem::DIALOG_MARGIN_TOP) + MARGIN_Y, m_oAimMax.y);
	SetDistance(0.0f, false);
	SetAimToCentre();
}

AScopeCamera::~AScopeCamera() = default;

bool AScopeCamera::OnUpdate(float deltaTime)
{
	if (m_pUnit.Get() != nullptr)
		UpdateAttachPosition();
	m_fRecoilTime = -deltaTime + m_fRecoilTime;
	if (!(m_fRecoilTime >= 0.0f))
		m_fRecoilTime = NO_RECOIL;
	UpdateFacing();
	UpdatePosition();
	AWorldCamera::OnUpdate(deltaTime);
	return true;
}

void AScopeCamera::InputPushForwards(float amount)
{
	MoveAim(0.0f, amount, false);
}

void AScopeCamera::InputPushBackwards(float amount)
{
	MoveAim(0.0f, -amount, false);
}

void AScopeCamera::InputPushRight(float amount)
{
	MoveAim(amount, 0.0f, false);
}

void AScopeCamera::InputPushLeft(float amount)
{
	MoveAim(-amount, 0.0f, false);
}

float AScopeCamera::ConstMaxDistance() const
{
	return 100.0f;
}

float AScopeCamera::ConstMinDistance() const
{
	return -100.0f;
}

bool AScopeCamera::ConstClipToWorld() const
{
	return false;
}

// Quirk `scope-pitch`: of these only the pitch of the base is a sine, and the bounds are angles.
float AScopeCamera::ConstMinPitch() const
{
	return static_cast<float>(-m_fMaxPitchDown + GetSinPitch(m_oBaseFacing));
}

float AScopeCamera::ConstMaxPitch() const
{
	if (m_fRecoilTime > 0.0f)
		return const_cast<AScopeCamera*>(this)->GetPitch(); // which can work out the angles
	return static_cast<float>(GetSinPitch(m_oBaseFacing) + m_fMaxPitchUp);
}

float AScopeCamera::ConstDefaultDistance() const
{
	return 0.0f;
}

float AScopeCamera::ConstMinAltitude() const
{
	return -1.0f;
}

float AScopeCamera::ConstMaxAltitude() const
{
	return -100.0f;
}

const ACamera& AScopeCamera::operator=(const ACamera& other)
{
	AWorldCamera::operator=(other);
	SetDistance(0.0f, false);
	return *this;
}

int AScopeCamera::GetTargetSelectionType() const
{
	return 1;
}

void AScopeCamera::GetTargetRay(TVector3& origin, TVector3& direction) const
{
	TVector2 screen;
	ConvertGuiScreenToRenderScreen(m_oAimCursor, screen);
	jpog::ConvertScreenCoordsToWorldCoords(GetPosition(), GetOrientation(), screen, origin, direction);
}

const TVector2& AScopeCamera::GetAimCursorInScreenCoords() const
{
	return m_oAimCursor;
}

void AScopeCamera::SetCameraFlags()
{
	SetFlag(FLAG_LOCK_DEFAULT_PITCH, false);
	SetFlag(FLAG_12, false);
	SetFlag(FLAG_14, false);
	SetFlag(FLAG_ABOVE_TERRAIN, false);
	SetFlag(FLAG_7, false);
	SetFlag(FLAG_18, true);
	SetFlag(FLAG_MOVING, false);
	SetFlag(FLAG_ZOOMING, false);
	SetFlag(FLAG_COLLIDE, false);
}

void AScopeCamera::SetFacing(const TVector3& direction)
{
	const float pitch = TMath::ASin(-direction.y);
	const float yaw = GetYaw(direction);
	const float basePitch = TMath::ASin(-m_oBaseFacing.y);
	m_fYaw = TMath::GetAngleDifference(GetYaw(m_oBaseFacing), yaw);
	m_fPitchOffset = TMath::GetAngleDifference(basePitch, pitch);
	TMath::NormaliseAngle(m_fPitchOffset);
	ClampCameraFacingToBounds();
	UpdateFacing();
}

void AScopeCamera::GetBaseTargetRay(TVector3& origin, TVector3& direction) const
{
	TVector2 screen;
	ConvertGuiScreenToRenderScreen(m_oAimCursor, screen);
	TQuaternion orientation;
	orientation.SetFromEulerRollPitchYaw(m_fPitchOffset + TMath::ASin(-m_oBaseFacing.y), GetYaw(m_oBaseFacing) + m_fYaw,
	                                     0.0f);
	jpog::ConvertScreenCoordsToWorldCoords(GetPosition(), orientation, screen, origin, direction);
}

void AScopeCamera::SetVertBoundAngleDown(float angle)
{
	m_fMaxPitchDown = angle;
}

void AScopeCamera::SetVertBoundAngleUp(float angle)
{
	m_fMaxPitchUp = angle;
}

void AScopeCamera::SetHorizBoundAngle(float angle)
{
	m_fMaxYaw = angle;
}

void AScopeCamera::SnapFacingToAimCursor()
{
	TVector3 origin;
	TVector3 direction;
	GetBaseTargetRay(origin, direction);
	SetFacing(direction);
}

void AScopeCamera::SetAimToPos(const TVector3& position)
{
	TVector2 screen;
	jpog::ConvertToScreenCoords(*this, position, screen);
	ConvertRenderScreenToGuiScreen(screen, m_oAimCursor);
}

void AScopeCamera::SnapFacingToBaseFacing()
{
	m_fYaw = 0.0f;
	m_fPitchOffset = 0.0f;
}

void AScopeCamera::AttachToUnit(AUnit* unit, const Toshi::TCString& locatorName, bool isFollowed, bool isFacingReset)
{
	ALocator* locator =
	    static_cast<AVisibleUnit*>(unit)->GetAnimatableObject()->GetLocatorSet()->GetLocator(locatorName);
	AttachToUnit(unit, locator != nullptr ? locator->GetID() : NO_LOCATOR, isFollowed, isFacingReset);
}

void AScopeCamera::AttachToUnit(AUnit* unit, int locator, bool isFollowed, bool isFacingReset)
{
	m_pUnit = jpog::GetUnitProxy(*unit);
	m_iLocator = locator;
	UpdateAttachPosition();
	if (isFacingReset)
		SnapFacingToBaseFacing();
	if (!isFollowed)
		StopAttachToUnit();
	UpdateFacing();
	UpdatePosition();
}

void AScopeCamera::StopAttachToUnit()
{
	m_iLocator = NO_LOCATOR;
	m_pUnit = nullptr;
}

void AScopeCamera::SetBaseFacing(const TVector3& direction)
{
	m_oBaseFacing = direction;
}

void AScopeCamera::SetBasePosition(const TVector3& position)
{
	m_oBasePosition = position;
}

void AScopeCamera::MoveAim(float x, float y, bool isView)
{
	const float speedX = AConstants::GetFloatConstant(Types::MiniGameScopeLockXSpeed);
	const float speedY = AConstants::GetFloatConstant(Types::MiniGameScopeLockYSpeed);
	float yaw = 0.0f;
	float pitch = 0.0f;
	TVector2 size;
	GetGuiScreenSize(size);
	if (IsAimCursorLocked() || isView)
	{
		// Quirk `scope-speeds`: the speeds are mixed up, unlike below.
		pitch = speedX * y;
		yaw = speedY * x;
	}
	else if (std::fabs(x) > TMath::FLOATEPSILON || std::fabs(y) > TMath::FLOATEPSILON)
	{
		m_oAimCursor.x = AConstants::GetFloatConstant(Types::MiniGameScopeXMinSpeed) * x * size.x + m_oAimCursor.x;
		m_oAimCursor.y = -(AConstants::GetFloatConstant(Types::MiniGameScopeYMinSpeed) * y * size.y) + m_oAimCursor.y;
		size.y = -GetWideScreenMarginInGuiCoords() + size.y;
		if (m_oAimCursor.x < m_oAimMin.x || m_oAimCursor.x > m_oAimMax.x)
			yaw = speedX * x;
		if (m_oAimCursor.y < m_oAimMin.y || m_oAimCursor.y > m_oAimMax.y)
			pitch = speedY * y;
	}
	m_fYaw = yaw + m_fYaw;
	m_fPitchOffset = pitch + m_fPitchOffset;
	ClampCameraFacingToBounds();
	TMath::Clip(m_oAimCursor.x, m_oAimMin.x, m_oAimMax.x);
	TMath::Clip(m_oAimCursor.y, m_oAimMin.y, m_oAimMax.y);
	TMath::Clip(m_oAimCursor.x, static_cast<float>(AGUISystem::SCREEN_MARGIN_LEFT),
	            -static_cast<float>(AGUISystem::SCREEN_MARGIN_RIGHT) + size.x);
	TMath::Clip(m_oAimCursor.y, static_cast<float>(AGUISystem::SCREEN_MARGIN_TOP),
	            -static_cast<float>(AGUISystem::SCREEN_MARGIN_BOTTOM) + size.y);
}

void AScopeCamera::MoveViewFree(float x, float y)
{
	MoveAim(x, y, true);
}

void AScopeCamera::LockAimCursor(bool isLocked)
{
	SetFlag(FLAG_AIM_LOCKED, isLocked);
	if (isLocked)
	{
		SnapFacingToAimCursor();
		SetAimToCentre();
	}
}

bool AScopeCamera::IsAimCursorLocked() const
{
	return GetFlag(FLAG_AIM_LOCKED);
}

void AScopeCamera::Recoil(float pitch, float time)
{
	m_fRecoilPitch = pitch;
	m_fRecoilDuration = time < TMath::FLOATEPSILON ? TMath::FLOATEPSILON : time;
	m_fRecoilTime = time;
}

void AScopeCamera::SetZoomEffect(float zoom)
{
	SetFieldOfView(DEFAULT_FIELDOFVIEW / zoom);
	ClampCameraFacingToBounds();
}

void AScopeCamera::UpdateAttachPosition()
{
	AUnit* unit = AUnit::GetUnitFromProxy(m_pUnit);
	if (unit == nullptr)
	{
		m_pUnit = nullptr;
		return;
	}
	ALocator* locator =
	    static_cast<AVisibleUnit*>(unit)->GetAnimatableObject()->GetLocatorSet()->GetLocator(m_iLocator);
	if (locator != nullptr)
	{
		locator->GetTranslate(m_oBasePosition);
		locator->GetForwardX(m_oBaseFacing);
		return;
	}
	m_oBasePosition = unit->GetSteer().GetPosition();
	m_oBaseFacing = unit->GetSteer().GetFacingDir();
}

void AScopeCamera::UpdateFacing()
{
	const float recoil = m_fRecoilTime > 0.0f ? m_fRecoilTime / m_fRecoilDuration : 0.0f;
	ACamera::SetFacing(m_oBaseFacing);
	SetRotation(GetRotation() + m_fYaw, false, false);
	SetPitch(GetPitch() + m_fPitchOffset + recoil * m_fRecoilPitch, false);
}

void AScopeCamera::UpdatePosition()
{
	SetFocalPoint(m_oBasePosition, false);
}

void AScopeCamera::ClampCameraFacingToBounds(bool& isYawClamped, bool& isPitchClamped)
{
	TMath::NormaliseAngle(m_fYaw);
	TMath::NormaliseAngle(m_fPitchOffset);
	const float maxYaw = m_fMaxYaw > 0.0f ? m_fMaxYaw : TMath::TWO_PI;
	isYawClamped = true;
	if (m_fYaw < -maxYaw)
		m_fYaw = -maxYaw;
	else if (m_fYaw > maxYaw)
		m_fYaw = maxYaw;
	else
		isYawClamped = false;
	isPitchClamped = true;
	if (m_fPitchOffset < -m_fMaxPitchDown)
		m_fPitchOffset = -m_fMaxPitchDown;
	else if (m_fPitchOffset > m_fMaxPitchUp)
		m_fPitchOffset = m_fMaxPitchUp;
	else
		isPitchClamped = false;
}

void AScopeCamera::ClampCameraFacingToBounds()
{
	bool isYawClamped;
	bool isPitchClamped;
	ClampCameraFacingToBounds(isYawClamped, isPitchClamped);
}

void AScopeCamera::HandleAutoBorderScroll(float deltaTime)
{
	if (!(m_oScrollSpeed.x > TMath::FLOATEPSILON) && !(m_oScrollSpeed.y > TMath::FLOATEPSILON))
		return;
	float x = 0.0f;
	float y = 0.0f;
	if (m_oScrollSpeed.x > TMath::FLOATEPSILON)
	{
		float distance = -(-m_oScrollBorder.x + m_oAimMax.x) + m_oAimCursor.x;
		if (distance < 0.0f)
			distance = std::min(m_oAimCursor.x + -(m_oAimMin.x + m_oScrollBorder.x), 0.0f);
		x = GetScroll(distance, m_oScrollBorder.x, deltaTime, m_oScrollSpeed.x);
	}
	if (m_oScrollSpeed.y > TMath::FLOATEPSILON)
	{
		float distance = m_oScrollBorder.y + m_oAimMin.y + -m_oAimCursor.y;
		if (distance < 0.0f)
			distance = std::min(-m_oAimCursor.y + (-m_oScrollBorder.y + m_oAimMax.y), 0.0f);
		y = GetScroll(distance, m_oScrollBorder.y, deltaTime, m_oScrollSpeed.y);
	}
	if (std::fabs(y) > TMath::FLOATEPSILON || std::fabs(x) > TMath::FLOATEPSILON)
		MoveAim(x, y, true);
}

void AScopeCamera::SetAimToCentre()
{
	GetGuiScreenSize(m_oAimCursor);
	m_oAimCursor.Multiply(0.5f);
}
