#pragma once

#include "common/layout.h"
#include "game/AEQualities.h"
#include "game/ANamedAnimation.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorBehaviour.h"
#include "game/AVisitorData.h"
#include "game/AVisitorNameInfo.h"
#include "game/AVisitorTypeInfo.h"

namespace Toshi
{
class TVector2;
} // namespace Toshi

class AAttachmentObject;
class AExperienceModifiers;
class AMoveAnimationSet;
class AUnitDinosaur;
class AVisComponent;
class AVisitorAllTypes;

// What all visitors do (SimJP.exe): they walk on the roads, use the buildings, watch the dinosaurs and run away from
// them. What they need and feel are their drives.
class AVisitorInterface : public AVisibleUnit
{
public:
	enum VisitorDrive : int // our names, after m_szCodeDriveNames
	{
		DRIVE_HUNGER,
		DRIVE_WASTE,
		DRIVE_FATIGUE,
		DRIVE_DINO_EXPERIENCE,
		DRIVE_SATISFACTION,
		DRIVE_SECURITY,
		DRIVE_COUNT
	};

	enum VisitorAttractionTypes : int // our names; what a building offers
	{
		ATTRACTION_FOOD,
		ATTRACTION_WASTE,
		ATTRACTION_REST,
		ATTRACTION_DINOSAURS,
		ATTRACTION_SATISFACTION,
		ATTRACTION_SECURITY,
		ATTRACTION_SOUVENIRS,
		ATTRACTION_OTHER
	};

	enum SouvenirType : int // our names
	{
		SOUVENIR_NONE,
		SOUVENIR_BALLOON,
		SOUVENIR_TOY,
		SOUVENIR_BAG
	};

	enum VisitorFlags : int // our names
	{
		VISITOR_NO_ICONS = 0x1,
		VISITOR_WANDERS_RANDOMLY = 0x2,
		VISITOR_STOPS_ANIMATION = 0x4, // when it finds a road
		VISITOR_LEFT_BUILDING = 0x8,   // or has just gone into one: it doesn't look for the next at this point
		VISITOR_NO_DRIVES = 0x10,
		VISITOR_HAS_UMBRELLA = 0x20,
		VISITOR_HAS_BALLOON = 0x40,
		VISITOR_HAS_TOY = 0x80,
		VISITOR_HAS_BAG = 0x100,
		VISITOR_NEW_ICON = 0x200,
		VISITOR_NEEDS_RESCUE = 0x400,
		VISITOR_MUST_LEAVE = 0x800,
		VISITOR_IGNORES_BUILDINGS = 0x1000,
		VISITOR_ATTACHED = 0x2000 // to another unit
	};

	AVisitorInterface();
	~AVisitorInterface() override;

	Toshi::TClass& GetClass() const override;

	// With the units' lists of what the player can order.
	AUnitOrders* GetOrders() override;
	void GetStats(Statistic* statistics, float* values, unsigned int* flags, int max) const override;
	bool GetIconType(unsigned int& icon, Toshi::TVector3& position, int& x, int& y, AUnitIconNode& node) override;
	bool ShowDetailsIfInfoState() override;
	int GetNumTraits() const override;
	void SetTrait(unsigned int index, float value) override; // does nothing
	float GetTrait(unsigned int index) const override;
	bool IsUnitDead() const override;
	void UnitExitPark() override;
	void UnitHasEnteredBuilding(AUnit& building) override;
	void UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason) override;
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override;
	bool ChooseUnitToDie(AUnit* killer) override;
	void UndoChooseUnitToDie() override;
	bool IsUnitWaitingToDie() const override;
	bool IsUnitAttached() const override;
	void SetUnitIsAttached(bool isAttached) override;
	void MakePanic(AUnit* cause) override;
	void StopPanic() override;
	bool IsWaitingToBeRescued() override;
	bool SetBeingRescued() override;
	bool IsBeingRescued() override;
	bool SetRescued() override;
	bool HasBeenRescued() override;
	bool IsSerialiseable() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	bool CanCheckForSteerInteraction() override;
	void HaveAssignedSteerInteraction() override;
	void OnParkEmergencyModeChange(bool isEmergency) override;
	void OnParkClosingChange(bool isClosing) override;
	void RoadPointInvalidated(ARoadPoint* point) override;
	Toshi::TClass& GetSteerClass() const override;
	void LoadTraits() override;

	virtual bool CanBeRescued();
	// `isForced` is also for a visitor that is waiting already in another state. The rangers only come with a target.
	virtual void SetWaitToBeRescued(bool isWaiting, bool isForced, bool addTarget);
	virtual void MoveVisitorToTerrain(Toshi::TVector2& position, bool);

	static AUnitOrders* TSTDCALL StaticGetOrders();
	static AVisitorAllTypes* TSTDCALL GetVisitorAllTypes();
	// A random type if it is negative.
	static AVisitorInterface* TSTDCALL SpawnNewVisitor(unsigned int entryFee, int type);
	static void TSTDCALL StaticUpdate(float time);
	static void TSTDCALL LeaveInGameState();
	static void TSTDCALL DinoSlaughtered(AUnitDinosaur* dinosaur);
	static float TSTDCALL GetCrowdNoiseScore();
	static bool TSTDCALL MatchIsVisitor(AUnit* unit);
	static bool TSTDCALL MatchIsLiveVisitor(AUnit* unit);

	// What visitors do and think has an index, for the guestbook: first the thoughts, then the states.
	static const AVisitorCommentData& TSTDCALL GetCommentDataForIndex(int index);
	static float TSTDCALL GetGuestbookWeightForIndex(int index);
	static void TSTDCALL ConvertIndexToStateThought(int index, AVisitorData::VisitorStates& state,
	                                                AVisitorData::VisitorThoughts& thought);
	static int TSTDCALL ConvertStateThoughtToIndex(AVisitorData::VisitorStates state,
	                                               AVisitorData::VisitorThoughts thought);

	AVisitorTypeInfo& GetVisitorTypeInfo();
	bool IsVisitorMale() const;
	Toshi::TLString GetVisitorName() const;
	Toshi::TLString GetVisitorComment() const;
	const AExperienceModifiers* GetDinoExperienceModifiers() const;
	AVisitorData::VisitorStates GetCurrentState() const;
	AVisitorData::VisitorThoughts GetCurrentThought() const;
	unsigned int GetCurrentIcon() const;
	unsigned short GetFlags() const;
	bool GetVisitorFlag(VisitorFlags flag) const;
	void SetVisitorFlag(VisitorFlags flag, bool isSet);
	void SetDontRenderIcons(bool isSet);
	bool IsWanderingRandomly() const;
	void DecrementWanderRandomCount();
	AEQualities* GetDinoExperienceQualities();
	void IncrementDinoInterest(); // nothing uses it
	void DecrementDinoInterest();

	// States.
	bool IsInPanicState();
	bool IsOffRoad();
	bool DoesVisitorWantToLeavePark();
	bool DoesVisitorWantSafety();
	bool ConsiderLeavingPark(); // true if the visitor wants to
	void ForceLeavePark();
	void SnapToNearestRoad();

	// Drives, from 0 to 1.
	float GetVisitorDrive(VisitorDrive drive) const;
	float GetVisitorDriveThresholded(VisitorDrive drive, float threshold) const; // 0 if it is below
	void SetVisitorDrive(VisitorDrive drive, float value, AVisitorData::VisitorThoughts thought);
	void ChangeVisitorDrive(VisitorDrive drive, float change, AVisitorData::VisitorThoughts thought);
	bool IsAnyDriveVeryHigh() const;
	void ApplyAestheticBoost(float amount); // each one counts less
	void VisitorSeenNewDinoEffect();
	bool IsIgnoringDinoAttractions() const;
	float GetWantToVisitDinosaurWeight() const;
	float GetShortTimeInParkModifier(); // less than 1 if the visitor hasn't been there for long

	// Money.
	unsigned int GetCash() const;
	void SpendCash(int amount);
	void ApplyATMEffect();
	unsigned int GetVisitorEntryFee() const;
	unsigned int GetExpectedPayment();
	void SetExpectedPayment(unsigned int payment);

	// Buildings.
	float ConsiderBuildingAttraction(AVisComponent& component); // how much the visitor wants the best it offers
	void VisitorRejectsBuildingAttraction(AVisComponent& component);
	void VisitorAcceptsBuildingAttraction(AVisComponent& component, float effect);
	float VisitorAcceptsDriveBuildingAttraction(AVisComponent& component, VisitorDrive drive, float effect);
	void VisitorVisitedDinoAttractionBuilding(AVisComponent& component);

	// What the visitor carries.
	bool HasAttachment(); // in the hand
	bool DoesHaveUmbrella();
	void SetHasUmbrella(bool isSet);
	bool IsRainingAndNeedUmbrella();
	SouvenirType GetSouvenirType(); // a random one
	void BuySouvenirType(SouvenirType type, bool isShown);
	float GetVisitorSouvenirDesire();

	// Orders.
	bool IsOrderAllowed_Guestbook();
	bool ExecuteOrder_Guestbook();
	bool IsOrderAllowed_Passport();
	bool ExecuteOrder_Passport();
	bool IsOrderAllowed_Rescue();
	bool ExecuteOrder_Rescue();
	bool IsOrderAllowed_DinoCard();
	bool ExecuteOrder_DinoCard();
	bool IsOrderAllowed_DebugKill();
	bool ExecuteOrder_DebugKill();
	bool IsOrderAllowed_DebugScare();
	bool ExecuteOrder_DebugScare();
	bool IsOrderAllowed_DebugMakeHappy();
	bool ExecuteOrder_DebugMakeHappy();
	bool IsOrderAllowed_DebugMakeSad();
	bool ExecuteOrder_DebugMakeSad();
	bool IsOrderAllowed_DebugIncreaseDrives();
	bool ExecuteOrder_DebugIncreaseDrives();

	// For the accessors.
	void GetVisitorNameAux(PPropertyValue& value);
	void GetVisitorType(PPropertyValue& value);
	void GetVisitorMoney(PPropertyValue& value);
	void GetVisitorCommentAux(PPropertyValue& value);
	void GetNumDinoSpeciesSeen(PPropertyValue& value);
	void GetVisitorSecurity(PPropertyValue& value);
	void GetVisitorDinoExp(PPropertyValue& value);
	void GetVisitorStatusUmbrella(PPropertyValue& value);
	void GetVisitorStatusSouvenir(PPropertyValue& value);
	void GetVisitorStatusRescue(PPropertyValue& value);

	static const char* m_szCodeDriveNames[DRIVE_COUNT];
	static Toshi::TClass m_sClass;

protected:
	void OnDestroy() override;
	void Imp_UpdateControl(float time) override;
	Toshi::TLString Imp_GetScreenName() const override;
	AAccessorTable* GetAccessorTable() override;
	float GetAutoWalkSpeedModifier() override;
	float GetAutoRunSpeedModifier() override;
	void OnRenderChange(bool isRendered) override;
	void GetSceneGraphType(bool& hasShadow, int& kind) override;
	virtual void Initialise(unsigned char type, unsigned int entryFee);

	static void TSTDCALL InsertOrders();
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	void SetCash(unsigned int cash);
	void IncreaseWanderRandomCount(int amount);
	void SetVisitorAnimBreakpoints(); // does nothing

	static const Toshi::TClass& sm_rDinoSteerClass;
	static const Toshi::TClass& sm_rRoadSteerClass;
	static const int sm_ciMaxDinoSteeringCount;  // how many can walk off the roads
	static const int sm_ciHighDinoSteeringCount; // more only if they must
	static const AVisitorData::VisitorThoughts sm_caThoughtForExpQualityComment[AEQualities::COMMENT_COUNT];
	static const ANamedAnimation sm_oIdlePointAnim;
	static const ANamedAnimation sm_oFallBackAnim;
	static const ANamedAnimation sm_oHitBackAnim;
	static int sm_aiCrowdChannels[4]; // the sounds of the crowd; -1 for none
	static int sm_iCloseCrowdScore;   // the visitors near the camera
	static int sm_iFarCrowdScore;
	static int sm_iDinoSteeringCount;
	static AMoveAnimationSet* sm_poWaitRescueAnims;
	static float sm_fUmbrellaTimeCount;
	static int sm_iUmbrellaUpCount;
	static bool sm_bInitialisedTraits;
	static float sm_fDriveUpdateTime;
	static AVisitorAllTypes* sm_poAllTypes;
	static float sm_fOneSecondCount;
	static AUnitOrders* ms_poUnitOrders;
	static float sm_afStaticTraits[19];
	static AAccessorTable sm_oAccessorTable;
	static Toshi::TPCString sm_pAutoRescueFeature;

	signed char m_iThought; // AVisitorData::VisitorThoughts
	signed char m_iState;   // AVisitorData::VisitorStates
	unsigned char m_uiIcon;
	unsigned char m_uiWanderRandomCount;
	unsigned char m_uiType;
	unsigned char m_uiExperienceModifierIndex; // only saved
	unsigned char m_uiMessageStyle;            // a random number, changes with the thought
	unsigned char m_uiStateCount;              // seconds without looking for a road
	signed char m_iAttraction;                 // the best one of the last building
	unsigned char m_uiNumAestheticBoosts;
	unsigned char m_uiIgnoreDinoTime; // seconds since the last view of dinosaurs
	unsigned char m_uiDinoInterest;
	unsigned short m_uiVisitorFlags;
	float m_afDrives[DRIVE_COUNT];
	unsigned int m_uiEntryFee;
	float m_fEntryTime;
	unsigned int m_uiCash;
	unsigned int m_uiExpectedPayment;
	float m_fDinoCheckTime; // until the next one
	float m_fThoughtTime;   // when it began
	float m_fIconTime;
	float m_fStateTime;
	unsigned int m_uiLastAttractionBuilding; // the id of the unit
	float m_fSteerInteractionCheckTime;
	AEQualities m_oDinoExperience;
	AVisitorBehaviour m_oBehaviour;
	AVisitorNameInfo m_oName;
	AAttachmentObject* m_pAttachment;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void TryToFindRoad();
	void SwitchToOffRoadSteering(bool isWandering);
	void ChangeVisitorState(AVisitorData::VisitorStates state);
	void ChangeThought(AVisitorData::VisitorThoughts thought);
	void UpdateStateThoughtIcon(AVisitorData::VisitorThoughts thought); // if it is more important than the current one
	void UpdateDrives(float time);
	bool CheckForDinosaurs(); // true if the visitor sees one
	const AVisitorCommentData& GetCommentDataForStateThought() const;
	void PlayVisitorSound(int sound);
	AVisitorData::VisitorThoughts GetDriveStateThought(AVisitorData::VisitorThoughts thought);
	AVisitorData::VisitorThoughts GetPriorityThought(AVisitorData::VisitorThoughts first,
	                                                 AVisitorData::VisitorThoughts second);
	// The rating is -1 if the visitor can't or won't go in.
	void CalculateBuildingRatings(AVisComponent& component, float& rating, float& effect,
	                              AVisitorData::VisitorThoughts& thought, int attraction, bool checkFull);
	// Dinosaurs also change the quality.
	void CalculateNeedForAttractionType(AVisComponent& component, VisitorAttractionTypes type, float& need,
	                                    float& quality);
	float BuildingAffectVisitorSat(float dislike, float effect); // gives the change
	void BreakWaitRescue(bool isOver);
	void AddAttachment(int type, int animation);
	void AddUmbrellaAttachment();
	void AddSouvenirAttachment(SouvenirType type);
	void RemoveAttachment(int animation);
	void BreakOffAttachment();
	int GetCurrentAttachmentType(); // see AVisitorAllTypes::GetAttachmentTypeData; 7 for none
	bool HasUmbrellaAttachment();
	void MakeEmergencyPanic();
	void PlayWaitRescueWave();
	int GetDinoAttractionStartLevel();
	void DebugPrintStats(); // does nothing
};

JPOG_ASSERT_SIZE(AVisitorInterface, 0xF0);
