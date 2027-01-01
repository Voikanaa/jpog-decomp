#pragma once

#include "game/AConstants.h"
#include "game/ASound.h"
#include "game/AUnit.h"
#include "game/AUnitComponent.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"

#include <memory>

class AAnimatableObject;
class AVisibleUnit;

// What a unit shoots with (SimJP.exe). It aims at its target, which takes longer and succeeds less often if the target
// is far away, small or fast, and has done so when IsTargetShot. The weapon is in the hand of another unit if
// that is its owner.
class AShootingUnitComponent : public AUnitComponent
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum Weapon : int // our names, after the constants
	{
		WEAPON_NONE,
		WEAPON_SNIPER_RIFLE,
		WEAPON_HUNTING_RIFLE,
		WEAPON_TAZER,
		WEAPON_MISSILE,
		WEAPON_TRANQUILISER,
		WEAPON_COUNT
	};
	enum ShootType : int // our names; the others are hits without a consequence
	{
		SHOOT_HURT,
		SHOOT_SUBDUE // a dinosaur, until it is comatose
	};

	AShootingUnitComponent();
	~AShootingUnitComponent() override;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;

	void SetWeaponOwner(AUnit& unit, Toshi::TPCString& locator); // of the hand; an empty name keeps the last one
	void SetWeaponOwner(AUnit& unit);
	void RemoveWeaponOwner();
	void SetWeapon(Weapon weapon); // with its model, a full magazine and its range
	void CmdShootUnit(AUnit* target, Weapon weapon, ShootType type);
	float GetRangeScore(AUnit* target); // 1 if it is straight ahead, 0 at the limits or if it can't be shot

	static ASound::SFXID TSTDCALL GetEmptyChamberSound(Weapon weapon);
	static ASound::SFXID TSTDCALL GetReloadClipSound(Weapon weapon);
	static ASound::SFXID TSTDCALL GetLoadRoundSound(Weapon weapon);
	static ASound::SFXID TSTDCALL GetFireRoundSound(Weapon weapon);
	static float TSTDCALL GetMaxRange(Weapon weapon);
	static float TSTDCALL GetMinRange(Weapon weapon);
	static float TSTDCALL GetRecoilTime(Weapon weapon);
	static float TSTDCALL GetRecoilMagnitude(Weapon weapon);
	static float TSTDCALL GetTimeToLoadRound(Weapon weapon);
	static float TSTDCALL GetReloadWait(Weapon weapon);
	static int TSTDCALL GetShotsPerClip(Weapon weapon);

	void SetAttackType(AUnit::UnitHurtType type);
	void ResetTargetShot(); // also forgets the target
	void SetShootDistance(float min, float max);
	void SetShootRange(float left, float base, float right); // angles to the unit's direction
	void SetTurnToAim(bool isTurning);                       // nothing uses it
	void SetPlayRecoilAnimation(bool isPlayed);
	void SetPlayAnimations(bool isPlayed);
	bool IsPlayingRecoilAnim() const;
	bool HasTarget() const;
	bool IsTargetShot() const;
	AUnit* GetTarget() const;
	Weapon GetWeapon() const;

protected:
	void Imp_UpdateControl(float time) override;
	void SetAnimName(const Toshi::TCString& name); // the start of the names of the animations

	static const float m_scfMaxRecoilAngle;
	static const Toshi::TCString m_scoShooterBaseAnim;
	static const Toshi::TCString m_scoShooterLeftAnim;
	static const Toshi::TCString m_scoShooterRightAnim;
	static const Toshi::TCString m_scoShooterRelaxAnim;
	static const Toshi::TCString m_scoShooterRecoilAnim;
	static const Toshi::TCString m_scoSniperRifleModelName;
	static const Toshi::TCString m_scoTazerModelName;
	static const Toshi::TCString m_scoShooterHandLocatorName;
	static const float m_scfReloadTime; // these three aren't used
	static const float m_scfMaxShootSampleTime;
	static const float m_scfMaxAimWait;
	static const float m_scfRecoilRecoveryTime;
	// For each weapon. The values for none are any constant.
	static const AConstantTypes::eFloatConstants s_caAimWaitBase[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caAimWaitLongRange[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caAimWaitSmallTarget[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caAimWaitNotMoving[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caAimWaitFastMoving[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caHitChanceBase[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caHitChanceLongRange[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caHitChanceSmallTarget[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caHitChanceNotMoving[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caHitChanceFastMoving[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caMinRange[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caMaxRange[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caLongRange[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caTimeToLoadRound[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caRecoilMagnitude[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caRecoilTime[WEAPON_COUNT];
	static const AConstantTypes::eFloatConstants s_caReloadWait[WEAPON_COUNT];
	static const AConstantTypes::eIntConstants s_caShotsPerClip[WEAPON_COUNT];

private:
	void Update(float time);
	// Also gives the distance and the angle to the unit's direction, though only as far as it gets.
	bool CanShootUnit(AUnit* target, float& distance, float& angle);
	bool ShootUnit(AUnit* target, float distance, float angle); // whether the target has had enough
	void ShooterAim(bool isAiming, float angle);
	void ReloadWeapon();
	float CalcAimWait(AUnit* target, float distance, float angle);
	float CalcHitProbability(AUnit* target, float distance, float angle);
	void AttachWeaponToUnit();
	void PlaySound(ASound::SFXID sound);
	void SetTargetShot(bool isShot);
	AVisibleUnit* GetShooterUnit();                                            // null without an owner
	float GetWeaponDamage(float hitProbability, AUnit& target, Weapon weapon); // negative kills
	float GetWeaponConstant(const AConstantTypes::eFloatConstants* const constants);
	int GetWeaponConstant(const AConstantTypes::eIntConstants* const constants);
	static float TSTDCALL GetWeaponConstant(Weapon weapon, const AConstantTypes::eFloatConstants* const constants);
	static int TSTDCALL GetWeaponConstant(Weapon weapon, const AConstantTypes::eIntConstants* const constants);

	// Our names, after those in the saves.
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
	Toshi::TManagedPtr<AUnitProxy> m_pWeaponOwner;
	std::unique_ptr<AAnimatableObject> m_pWeaponModel;
	Weapon m_eWeapon = WEAPON_NONE;
	AUnit::UnitHurtType m_eAttackType = static_cast<AUnit::UnitHurtType>(3);
	bool m_bPlayingRecoilAnim = false;
	float m_fRecoilAnimAngle = 0.0f;
	float m_fRecoilAnimTime = 0.0f;
	float m_fShootDistMin = 5.0f;
	float m_fShootDistMax = 20.0f;
	float m_fShootAngleLeft = 0.0f;
	float m_fShootAngleRight = 0.0f;
	float m_fShootAngleBase = 0.0f;
	int m_iBulletsLeftInMag = 0;
	float m_fReloadWait = 0.0f;
	bool m_bAiming = false;
	float m_fAimWait = 0.0f;
	bool m_bHitTarget = false;
	ShootType m_eShootType = SHOOT_HURT;
	bool m_bTargetShot = false;
	bool m_bTargetInvalid = false; // only saved; the original leaves it undefined
	bool m_bPlayAnimations = true;
	bool m_bPlayRecoilAnimation = false;
	bool m_bTurnToFaceAim = false;
	Toshi::TCString m_oShootAnimName;
	float m_fAimBlend = 0.0f; // the angle that the animation shows
	Toshi::TCString m_oBaseAnim;
	Toshi::TCString m_oLeftAnim;
	Toshi::TCString m_oRightAnim;
	Toshi::TCString m_oRelaxAnim;
	Toshi::TCString m_oRecoilAnim;
	Toshi::TPCString m_oShooterHandLocatorName;
};

JPOG_ASSERT_SIZE(AShootingUnitComponent, 0x9C);
