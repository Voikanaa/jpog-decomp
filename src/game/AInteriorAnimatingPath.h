#pragma once

#include "game/AInteriorAnimatingPathData.h"
#include "game/AInteriorSpecialPath.h"
#include "game/AUnitComponent.h"

// A path in one building whose users stop and play animations (SimJP.exe); see AInteriorAnimatingPathData.
class AInteriorAnimatingPath : public AInteriorSpecialPath
{
public:
	AInteriorAnimatingPath();
	AInteriorAnimatingPath(const AInteriorAnimatingPath&) = delete;
	AInteriorAnimatingPath& operator=(const AInteriorAnimatingPath&) = delete;
	~AInteriorAnimatingPath() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Create(AUnitBuilding& building, AInteriorPathData* data) override;

protected:
	bool IsPathExitUnlocked(AUnit& unit, AUserData& user) override; // not before the animation is over
	void UnitEnteredPath(AUnit& unit, AUserData& user) override;
	void UnitExitedPath(AUnit& unit, AUserData& user) override;
	void UnitEnqueue(AUnit& unit, AUserData& user) override; // unlike for other special paths, these do nothing
	void UnitDequeue(AUnit& unit, AUserData& user) override;
	void GetUserPosition(AUnitBuilding& building, AUnit& unit, AUserData& user, Toshi::TVector3& position,
	                     Toshi::TVector3& direction) override;

private:
	enum UserState : int // our names
	{
		USER_WALKS,
		USER_TURNS, // to the direction of the animation
		USER_ANIMATES,
		USER_FINISHES, // the end of the animation
		USER_TURNS_BACK,
		USER_IS_READY // to go on
	};

	class AAnimationItemRef : public Toshi::TQList<AAnimationItemRef>::TNode // what a unit plays
	{
	public:
		AInteriorAnimatingPathData::AAnimationItem* m_pItem = nullptr; // our names
		Toshi::TManagedPtr<AUnitProxy> m_pUnit;
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	// Starts one of the animations with this chance.
	void CheckForPlayingAnimation(AUnit& unit, AUserData& user,
	                              Toshi::TQList<AInteriorAnimatingPathData::AAnimationItem>& animations, float chance);
	bool StopAnimPlaying(AUnit& unit, AAnimationItemRef* animation); // null for the unit's; false if there is none
	bool CheckIfAnimPlaying(AUnit& unit);                            // forgets it when it is over
	AAnimationItemRef* FindAnimationItemRef(AUnit& unit);
	AInteriorAnimatingPathData::AAnimationItem* ChooseAnimationItem(
	    Toshi::TQList<AInteriorAnimatingPathData::AAnimationItem>& animations,
	    AUnitComponent::AUserAestheticState state);
	void SetTurnTranslate(bool isStart, bool isHead, AUnitBuilding& building, float time, float stateTime,
	                      Toshi::TVector3& position, Toshi::TVector3& direction);
	void SetUserState(AUserData& user, UserState state);
	bool UpdateUserState(AUnit& unit, AUserData& user); // whether it changed
	UserState GetUserState(AUserData& user);

	AInteriorAnimatingPathData& GetAnimatingData() const // our names
	{
		return static_cast<AInteriorAnimatingPathData&>(*m_pData);
	}
	AUnitComponent::AUserAestheticState GetAestheticState(AUnit& unit);

	Toshi::TQList<AAnimationItemRef> m_oAnimations;
	UserState m_eHeadState = USER_WALKS; // of the first in the queue
	int m_iFacing = 0;                   // of the building
};

JPOG_ASSERT_SIZE(AInteriorAnimatingPath, 0x30);
