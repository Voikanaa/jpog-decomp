// The weapon and the photos of a small game, and what the player is told (AMiniGameState).

#include "game/ACamera.h"
#include "game/AConstants.h"
#include "game/ADinoAnalyserComponent.h"
#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/AMiniGameState.h"
#include "game/AParkManager.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAnalyser.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/AScopeCamera.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <algorithm>

using Toshi::TGUIScreen;
using Toshi::TInputInterface;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;
using Weapon = AShootingUnitComponent::Weapon;

namespace
{

constexpr int SOUND_CAMERA = 0x2c9;
constexpr int SOUND_HIT = 0x279;
constexpr int SOUND_MISSED = 0x27d;
constexpr int SOUNDS_GREAT_PHOTO[] = {631, 632, 628};
constexpr int SOUNDS_GOOD_PHOTO[] = {629, 627, 626};

constexpr int TEXT_MONEY_PAID = 0x1417;
constexpr int TEXT_DINO_SCORE = 0x141b; // how many, the name and the money

constexpr int PHOTO_SIZE = 128;
constexpr int LINES_PER_HUD = 4;
constexpr int NUM_USED_MONEY_HUDS = 3; // of four
constexpr int HUD_GAP_X = 16;
constexpr int HUD_GAP_Y = 8;
constexpr float MONEY_DELAY = 5.0f;
constexpr float HINT_TIME = 4.0f;

// Our names.
enum Doodad : int
{
	BUTTON_Y = 0x10010,
	LEFT_STICK = 0x10019,
	RIGHT_STICK = 0x1001A,
	VIRTUAL_STICK = 0x20001,
	MOUSE_MOVE = 0x3000B
};

// Moves an element out of the screen, and hides it there.
void SlideOut(AHudElement& hud, int distance)
{
	int x = 0;
	int y = 0;
	hud.GetPosition(x, y);
	if (x < AGUISystem::GetGUISystem()->GetScreen()->GetWidth())
		hud.SetPosition(x + distance, y);
	else
		hud.SetVisible(false);
}

TVector2 GetPlanar(const TVector3& vector)
{
	return {vector.x, vector.z};
}

} // namespace

void AMiniGameState::SetWeapon(Weapon weapon)
{
	m_eWeapon = weapon;
}

Weapon AMiniGameState::GetWeapon() const
{
	return m_eWeapon;
}

void AMiniGameState::EnableWeaponSelection(Weapon, bool)
{
}

bool AMiniGameState::ShootWeapon()
{
	if (!m_abLoaded[m_eWeapon])
	{
		ASoundManager::GetInstance()->PlaySound(AShootingUnitComponent::GetEmptyChamberSound(m_eWeapon), 0, 1.0f);
		return false;
	}

	AUnit* unit = GetShootAimUnit();
	UnitShotPosition part = SHOT_NOTHING;
	bool isHit = false;
	if (unit && CanShootUnit(unit))
	{
		TVector3 position;
		part = GetShotInfo(position);
		isHit = ShotTarget(unit, position, part);
	}
	CountShot(isHit);
	PlayShootingVoiceOver(unit, part);

	m_abLoaded[m_eWeapon] = false;
	const int sound = AShootingUnitComponent::GetFireRoundSound(m_eWeapon);
	if (AScopeCamera* camera = GetScopeCamera())
		camera->Recoil(AShootingUnitComponent::GetRecoilMagnitude(m_eWeapon),
		               AShootingUnitComponent::GetRecoilTime(m_eWeapon));
	m_fShotTime = GetCurTime();
	m_fRecoilEnd = m_fShotTime + AShootingUnitComponent::GetRecoilTime(m_eWeapon);
	ASoundManager::GetInstance()->PlaySound(sound, 0, 1.0f);
	return true;
}

void AMiniGameState::CountShot(bool isHit)
{
	if (isHit)
	{
		m_iMisses = 0;
		++m_iHits;
		m_fTimeSinceHit = 0.0f;
	}
	else
	{
		m_iHits = 0;
		++m_iMisses;
		m_fTimeSinceMiss = 0.0f;
	}
}

// Only dinosaurs can be hurt.
bool AMiniGameState::ShotTarget(AUnit* unit, const TVector3&, UnitShotPosition)
{
	constexpr float DAMAGE = 200.0f;
	constexpr float DAMAGE_ZOOMED = 500.0f;
	if (!unit->IsDinosaur())
		return false;
	unit->HurtUnit(IsScopeZoomedIn() ? DAMAGE_ZOOMED : DAMAGE, static_cast<AUnit::UnitHurtType>(4), GetOwner());
	return true;
}

void AMiniGameState::LoadNextRound()
{
	if (m_abLoaded[m_eWeapon])
		return;
	if (m_aiBulletsInMag[m_eWeapon] == 0)
	{
		ReloadWeapon();
		return;
	}
	--m_aiBulletsInMag[m_eWeapon];
	m_abLoaded[m_eWeapon] = true;
	SetWaitToShoot(AShootingUnitComponent::GetTimeToLoadRound(m_eWeapon));
	ASoundManager::GetInstance()->PlaySound(AShootingUnitComponent::GetLoadRoundSound(m_eWeapon), 0, 1.0f);
}

void AMiniGameState::ReloadWeapon()
{
	int& inMagazine = m_aiBulletsInMag[m_eWeapon];
	int& extra = m_aiExtraBullets[m_eWeapon];
	int count = m_aiBulletsPerMag[m_eWeapon] - inMagazine;
	if (!m_abLoaded[m_eWeapon])
		++count;
	if (extra >= 0)
		count = std::min(count, extra);
	if (count <= 0)
		return;
	if (extra > 0)
		extra -= count;
	if (m_abLoaded[m_eWeapon])
	{
		inMagazine += count;
	}
	else
	{
		inMagazine += count - 1;
		m_abLoaded[m_eWeapon] = true;
		ASoundManager::GetInstance()->PlaySound(AShootingUnitComponent::GetLoadRoundSound(m_eWeapon), 0, 1.0f);
	}
	const float wait = AShootingUnitComponent::GetReloadWait(m_eWeapon);
	SetWaitToShoot(wait);
	m_fReloadStart = GetCurTime();
	m_fReloadEnd = m_fReloadStart + wait;
}

void AMiniGameState::SetWaitToShoot(float seconds)
{
	m_fWaitToShoot = std::max(m_fWaitToShoot, GetCurTime() + seconds);
}

// What somebody says about the shot.
void AMiniGameState::PlayShootingVoiceOver(AUnit*, UnitShotPosition part)
{
	if (m_iMisses > 0)
	{
		const float often = m_fTimeSinceHit / static_cast<float>(m_iMisses);
		if (often > AConstants::GetFloatConstant(AConstantTypes::MiniGameShotMissedFreqVO) &&
		    jpog::GetGameRandom().GetFloat() < AConstants::GetFloatConstant(AConstantTypes::MiniGameShotMissedRandVO))
			ASoundManager::GetInstance()->PlaySound(SOUND_MISSED);
	}
	else if (m_iHits > 0 && part != SHOT_OTHER &&
	         jpog::GetGameRandom().GetFloat() < AConstants::GetFloatConstant(AConstantTypes::MiniGameShotHitRandVO))
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_HIT);
	}
}

bool AMiniGameState::ShowShootAimHud(AUnit* unit)
{
	return unit->IsDinosaur();
}

bool AMiniGameState::CanShootUnit(AUnit* unit) const
{
	return IsValidTarget(unit);
}

AMiniGameState::UnitShotPosition AMiniGameState::GetShotInfo(TVector3& position) const
{
	if (m_eAimPart != SHOT_NOTHING)
		position = m_oAimPosition;
	return m_eAimPart;
}

AUnit* AMiniGameState::GetShootAimUnit()
{
	return m_pAimUnit ? m_pAimUnit->GetUnit() : nullptr;
}

// For half a second.
void AMiniGameState::SetShootAimHudVisible(bool isVisible)
{
	constexpr auto AIM = static_cast<AGUIGameHUD::HUDComponents>(0x100);
	constexpr auto AIM_TOO = static_cast<AGUIGameHUD::HUDComponents>(0x400);
	AGUIGameHUD& hud = GetHUDState();
	if (isVisible)
	{
		m_fShootAimHudTime = 0.5f;
		hud.AddToHUD(AIM);
		hud.AddToHUD(AIM_TOO);
	}
	else
	{
		m_fShootAimHudTime = -1.0f;
		hud.RemoveFromHUD(AIM);
		hud.RemoveFromHUD(AIM_TOO);
	}
}

void AMiniGameState::SetExtraBulletsLeft(int count)
{
	SetExtraBulletsLeft(m_eWeapon, count);
}

void AMiniGameState::SetExtraBulletsLeft(Weapon weapon, int count)
{
	m_aiExtraBullets[weapon] = count;
}

int AMiniGameState::GetBulletsPerMag() const
{
	return GetBulletsPerMag(m_eWeapon);
}

int AMiniGameState::GetBulletsPerMag(Weapon weapon) const
{
	return m_aiBulletsPerMag[weapon];
}

// Quirk `game-bullets-left`: one too few if the extra ones have no end.
int AMiniGameState::GetTotalBulletsLeft() const
{
	return GetTotalBulletsLeft(m_eWeapon);
}

int AMiniGameState::GetTotalBulletsLeft(Weapon weapon) const
{
	return m_aiBulletsInMag[weapon] + m_aiExtraBullets[weapon] + (m_abLoaded[weapon] ? 1 : 0);
}

int AMiniGameState::GetExtraBulletsLeft() const
{
	return GetExtraBulletsLeft(m_eWeapon);
}

int AMiniGameState::GetExtraBulletsLeft(Weapon weapon) const
{
	return m_aiExtraBullets[weapon];
}

int AMiniGameState::GetBulletsLeftInMag() const
{
	return GetBulletsLeftInMag(m_eWeapon);
}

int AMiniGameState::GetBulletsLeftInMag(Weapon weapon) const
{
	return m_aiBulletsInMag[weapon];
}

void AMiniGameState::SetBulletsLeftInMag(int count)
{
	SetBulletsLeftInMag(m_eWeapon, count);
}

void AMiniGameState::SetBulletsLeftInMag(Weapon weapon, int count)
{
	m_aiBulletsInMag[weapon] = std::min(count, m_aiBulletsPerMag[weapon]);
}

bool AMiniGameState::IsBulletLoaded() const
{
	return IsBulletLoaded(m_eWeapon);
}

bool AMiniGameState::IsBulletLoaded(Weapon weapon) const
{
	return m_abLoaded[weapon];
}

void AMiniGameState::ClearChamber(Weapon weapon)
{
	if (!m_abLoaded[weapon])
		return;
	++m_aiExtraBullets[weapon];
	m_abLoaded[weapon] = false;
}

void AMiniGameState::SetState_TakePhoto()
{
	SetCameraType(CAMERA_SCOPE);
	m_bMessageShown = false;
	m_bMoneyPaidShown = false;
	ResetMoneyPaidHUD();
	m_eState = STATE_TAKE_PHOTO;
	m_fFlashTime = 0.0f;
	for (AMiniGameMsgHudElement& hud : m_aMoneyHuds)
		hud.SetVisible(false);
}

void AMiniGameState::ClearState_TakePhoto()
{
	m_bMessageShown = false;
	m_bMoneyPaidShown = false;
	for (AMiniGameMsgHudElement& hud : m_aMoneyHuds)
		hud.SetVisible(false);
}

// Nothing moves during the flash.
bool AMiniGameState::ProcessInput_TakePhoto(const TInputInterface::InputEvent* event, AInputMap* map)
{
	AScopeCamera* camera = GetScopeCamera();
	if (!camera)
		return false;
	const int doodad = event->GetDoodad();
	switch (event->GetEventType())
	{
	case TInputInterface::EVENT_BUTTON_DOWN:
	case TInputInterface::EVENT_BUTTON_UP: // quirk `game-zoom-twice`: instead of a repeated one, so a key zooms twice
		if (m_eState != STATE_TAKE_PHOTO)
			return false;
		if (doodad == BUTTON_Y)
			return ProcessMoreInfo(event->GetEventType());
		return ProcessZoomButton(*event, *camera);
	case TInputInterface::EVENT_AXIS_ABSOLUTE:
		if (doodad == RIGHT_STICK)
		{
			if (!IsCapturingPhoto() && m_eState == STATE_TAKE_PHOTO)
				DoScopeCameraZoom(-event->GetMagnitudeFloat(1), *camera);
			return true;
		}
		if (doodad != LEFT_STICK && doodad != VIRTUAL_STICK)
			return false;
		if (!IsCapturingPhoto())
			DoScopeCameraMove(TransformStickInput_MoveScopeCamera(event, map), *camera, true);
		return true;
	case TInputInterface::EVENT_AXIS_RELATIVE:
		if (doodad != MOUSE_MOVE || IsCapturingPhoto())
			return false;
		DoScopeCameraMove(TransformMouseInput_MoveScopeCamera(event, map), *camera, true);
		return true;
	default:
		return false;
	}
}

bool AMiniGameState::IsCapturingPhoto()
{
	return m_fFlashTime > 0.0f;
}

void AMiniGameState::TakePhoto()
{
	constexpr float GREAT_SCORE = 60.0f;
	constexpr float GOOD_SCORE = 30.0f;
	if (IsCapturingPhoto() || m_pPhotoAlbum->PhotoCount() >= m_pPhotoAlbum->MaxPhotoCount())
		return;

	AScopeCamera& camera = *GetScopeCamera();
	TVector3 facing;
	camera.GetFacing(facing);
	int photo = 0;
	m_pPhotoAlbum->CreateNewPhoto(photo);
	m_pPhotoAlbum->AnalyseTakenPhoto(GetPlanar(GetOwner()->GetSteer().GetPosition()), GetPlanar(facing),
	                                 camera.GetFieldOfView());
	const float score = m_pPhotoAlbum->GetPhotoScore(photo);
	const auto play = [](const int (&sounds)[3])
	{ ASoundManager::GetInstance()->PlaySound(sounds[jpog::GetGameRandom().GetInt(0, 3)]); };
	if (score > GREAT_SCORE)
		play(SOUNDS_GREAT_PHOTO);
	else if (score > GOOD_SCORE)
		play(SOUNDS_GOOD_PHOTO);
	m_fFlashTime = sm_fFlashDuration;

	const int money = TMath::RoundToInt(score);
	m_pPhotoAlbum->AddPlayerRewardScore(money);
	const TLString text = ALocale::FormatTags(TEXT_MONEY_PAID, PPropertyValue(money));
	AParkManager::GetPlayerInfo()->EarnProfit(money, APlayerInfo::MONEY_VISITORS);
	GetMessageHUD()->SetLocalisedMessage(text, LINES_PER_HUD - 1);
	m_pPhotoAlbum->SetPhotoPrice(photo, money);
	m_bMessageShown = m_bDinoPhotoScores;
	m_bMoneyPaidShown = m_bDinoPhotoScores;
	ResetMoneyPaidHUD();
	if (m_pPhotoAlbum->IsPhotoAlbumDialogEnabled())
	{
		jpog::RequestScreenCapture(PHOTO_SIZE, PHOTO_SIZE);
		m_bCapturing = true;
	}

	for (int i = 0; i < NUM_USED_MONEY_HUDS; ++i)
	{
		for (int line = 0; line < LINES_PER_HUD; ++line)
			m_aMoneyHuds[i].SetLocalisedMessage(TLString(), line);
	}
	if (m_bDinoPhotoScores)
		ShowPhotoScores();
}

// What each dinosaur in the photo is worth, from the bottom to the top.
void AMiniGameState::ShowPhotoScores()
{
	const auto& scores = AParkManager::GetPhotoAlbum()->GetPhotoAnalyser()->GetDinoAnalyser().GetDinoScoreArray();
	// Quirk `game-photo-kinds`: the original writes behind the elements if there are more than 16 kinds.
	const int count = std::min(scores.GetNumElements(), NUM_MONEY_HUDS * LINES_PER_HUD);
	for (int i = 0; i < count; ++i)
	{
		const ADinoAnalyserComponent::DinoInfo& info = scores[i];
		m_aMoneyHuds[i / LINES_PER_HUD].SetLocalisedMessage(
		    ALocale::FormatTags(TEXT_DINO_SCORE, PPropertyValue(info.iCount), PPropertyValue(info.sName),
		                        PPropertyValue(info.iScore)),
		    i % LINES_PER_HUD);
	}

	const int numFull = count / LINES_PER_HUD;
	const bool isLastPartial = count % LINES_PER_HUD > 0;
	const TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
	int y = screen.GetHeight() - AGUISystem::SCREEN_MARGIN_TOP - m_aMoneyHuds[0].GetHeight() - HUD_GAP_Y;
	for (int i = 0; i < NUM_USED_MONEY_HUDS; ++i)
	{
		// Quirk `game-photo-four`: with a number that can be divided by four none is shown.
		const bool isShown = isLastPartial && i <= numFull;
		AMiniGameMsgHudElement& hud = m_aMoneyHuds[i];
		if (isShown)
		{
			hud.SetPosition(
			    screen.GetWidth() - AGUISystem::SCREEN_MARGIN_RIGHT - m_aMoneyHuds[0].GetWidth() - HUD_GAP_X, y);
			y -= hud.GetHeight();
		}
		hud.SetVisible(isShown);
	}
	m_fMoneyTime = 0.0f;
	m_fMoneySlide = 0.0f;
}

// The picture is ready a frame later.
void AMiniGameState::UpdatePhotoCapture()
{
	switch (jpog::GetScreenCaptureState())
	{
	case jpog::ScreenCapture::Ready:
		AParkManager::GetPhotoAlbum()->GetCurrentPhoto()->CreateTexture(jpog::GetScreenCaptureBuffer());
		m_bCapturing = false;
		jpog::FreeScreenCaptureBuffer();
		ASoundManager::GetInstance()->PlaySound(SOUND_CAMERA);
		break;
	case jpog::ScreenCapture::Failed:
		jpog::FreeScreenCaptureBuffer();
		m_pPhotoAlbum->SetEnablePhotoAlbumDialog(false);
		m_bCapturing = false;
		break;
	default:
		break;
	}
}

void AMiniGameState::UpdateFlash(float deltaTime)
{
	m_fFlashTime = std::max(m_fFlashTime - deltaTime, 0.0f);
}

// A while after the photo the texts go away to the right.
void AMiniGameState::UpdateMoneySlide(float deltaTime)
{
	constexpr float MAX_SPEED = 18.0f;
	constexpr float ACCELERATION = 6.0f;
	if (m_fMoneyTime <= MONEY_DELAY)
		return;
	if (m_fMoneySlide < MAX_SPEED)
		m_fMoneySlide += ACCELERATION * deltaTime;
	for (AMiniGameMsgHudElement& hud : m_aMoneyHuds)
	{
		if (hud.IsVisible())
			SlideOut(hud, TMath::RoundToInt(m_fMoneySlide));
	}
}

void AMiniGameState::ResetMoneyPaidHUD()
{
	AMiniGameMsgHudElement& hud = *GetMessageHUD();
	hud.SetPosition(AGUISystem::GetGUISystem()->GetScreen()->GetWidth() - AGUISystem::SCREEN_MARGIN_RIGHT -
	                    hud.GetWidth() - HUD_GAP_X,
	                AGUISystem::SCREEN_MARGIN_TOP + HUD_GAP_Y);
	hud.SetVisible(m_bMessageShown);
}

void AMiniGameState::UpdateMoneyPaidHUD(float)
{
	if (m_fMoneyTime > MONEY_DELAY && GetMessageHUD()->IsVisible())
		SlideOut(*GetMessageHUD(), TMath::RoundToInt(m_fMoneySlide));
}

// In the element for the time.
void AMiniGameState::UpdatePhotosLeftMessage()
{
	m_oTimeLeftHud.SetTime(static_cast<float>(m_pPhotoAlbum->MaxPhotoCount() - m_pPhotoAlbum->PhotoCount()));
}

void AMiniGameState::EnableDinoPhotoScores(bool isOn)
{
	m_bDinoPhotoScores = isOn;
}

void AMiniGameState::ShowHintMessage(const TLString& text, float seconds)
{
	m_sHint = text;
	m_fHintTime = seconds >= 0.0f ? seconds : HINT_TIME;
}

void AMiniGameState::UpdateHintMessage(float deltaTime)
{
	if (m_fHintTime <= 0.0f)
		return;
	m_fHintTime -= deltaTime;
	if (m_fHintTime < 0.0f)
		HideHintMessage();
	else
		jpog::GetRootStateController().GetCurrentGameState().GetHUDState().SetHintMessage(m_sHint, 0.0f);
}

void AMiniGameState::HideHintMessage()
{
	jpog::GetRootStateController().GetCurrentGameState().GetHUDState().SetHintMessage(TLString(), 0.0f);
	m_fHintTime = -1.0f;
}

bool AMiniGameState::IsHintMessageShowing() const
{
	return m_fHintTime > 0.0f;
}

AMiniGameStatsHudElement* AMiniGameState::GetMiniGameStatsHud()
{
	return &m_oStatsHud;
}

AMiniGameMouseHudElement* AMiniGameState::GetMouseContextHud()
{
	return &m_oMouseHud;
}

ARadarHudElement* AMiniGameState::GetRadarHud()
{
	return &m_oRadarHud;
}

ATimeLeftHudElement* AMiniGameState::GetTimeLeftHud()
{
	return &m_oTimeLeftHud;
}

AScoreHudElement* AMiniGameState::GetScoreHud()
{
	return &m_oScoreHud;
}

AMiniGameMsgHudElement* AMiniGameState::GetMessageHUD()
{
	return &m_oMessageHud;
}
