#pragma once

#include "game/ADirectivesList.h"
#include "game/AParam.h"
#include "game/AUnitTimer.h"
#include "game/AVisibleUnit.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TWString;
} // namespace Toshi

class ADriveManager;
class ALocator;
class AUnitBehaviour;
class AUnitTerritory;

// A unit that decides what to do (SimJP.exe): dinosaurs, the animals that they are fed with, and more. Its drives say
// what it needs, and a state machine for each drive says how to get it. Most functions here are for those machines, so
// they take and return AParams.
class AActiveUnit : public AVisibleUnit
{
public:
	enum EGENERIC_BEHAVIOUR_TYPES : int // our names
	{
		GENERIC_CARNIVORE,
		GENERIC_HERBIVORE,
		GENERIC_BEHAVIOUR_TYPE_COUNT
	};

	enum VarIndex : int // our names; see GetVarName
	{
		VAR_FOOD_ENERGY,
		VAR_WATER,
		VAR_WASTE,
		VAR_SLEEPYNESS,
		VAR_SEDATE,
		VAR_USABLE_ENERGY,
		VAR_SOCIALIZE,
		VAR_STRESS,
		VAR_SICKNESS,
		VAR_TERRITORY,
		VAR_AGE,
		VAR_HEALTH,
		VAR_HUNT,
		VAR_COUNT
	};

	// Whether a function finds `target`. The best one so far can be null; clears `isDone` to look for more.
	using UnitCompare = bool(TSTDCALL*)(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);

	AActiveUnit();
	~AActiveUnit() override;

	Toshi::TClass& GetClass() const override;

	bool GetIconType(unsigned int& icon, Toshi::TVector3& position, int& x, int& y, AUnitIconNode& node) override;
	void InitialiseUnit(const Toshi::TVector3& position, const Toshi::TVector3& facing) override;
	unsigned char GetCurrentDrive() const override;
	bool EatUnit(float amount) override;
	APerception* GetPerception() const override;
	float GetVisibility() const override;
	AFlock* GetFlock() const override;
	void SetFlock(AFlock* flock) override;
	bool WantFlockImpulse() const override;
	bool IsPlaymate(unsigned short flagId) const override;
	bool IsPreferredPrey(unsigned short flagId) const override;
	bool WantThreatScale() const override;
	bool LoadUnitVariables() override;
	JPOG_CONST_RESULT float GetVar(unsigned int index) const override;
	void SetVar(unsigned int index, float value) override;
	const char* GetVarName(unsigned int index) const override;
	int GetTraitIndex(const Toshi::TCString& name) override;
	int GetNumTraits() const override;
	bool IsUnitDead() const override;
	void UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason) override;
	bool IsSerialiseable() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	bool SerialiseTest() override;
	void SetUnitStuck(bool isStuck) override;
	void RipUnitAttach(const AAnimBreakpoint* breakpoint) override;
	void PlayAnimTargetCallback(const AAnimBreakpoint* breakpoint) override;

	virtual bool WantKilledEvent() const;
	virtual bool CanMusterAngryAttack() const;
	// Overloads in this order: the compiler puts them into the virtual table in reverse.
	virtual bool SetKillCause(unsigned int cause);
	virtual bool SetKillCause(const Toshi::TCString& cause);
	virtual bool LoadBaseDriveRates();
	virtual void ResetBehaviours();
	virtual void SetTargetPosition(const Toshi::TVector3& position);
	virtual void SetMass(float mass);     // these two do nothing
	virtual void SetRadius(float radius); // in dinosaurs neither
	virtual bool SquashUnit();
	virtual bool CanBeSquashed();
	virtual bool IsKnockRecoil(AUnit* unit);
	virtual bool IsEnraged() const;
	virtual bool SetFenceShot(const Toshi::TVector3& position);
	virtual bool CanRampage() const;
	virtual void InterpolatePos(Toshi::TVector3& result, const Toshi::TVector3& from, const Toshi::TVector3& to,
	                            const Toshi::TVector3& direction, float distance, float amount);
	virtual void InterpolateDir(Toshi::TVector3& result, const Toshi::TVector3& from, const Toshi::TVector3& to,
	                            float amount);
	// Tells the player, only for dinosaurs. False if it didn't.
	virtual bool SendParkEventInternal(const Toshi::TWString& name);
	virtual bool SendParkEventInternal(int event);
	virtual void SetStuckFlag(bool isStuck);
	virtual AParam ScaleDeathRadius(const AParams& params);
	virtual AParam AddKillExperience(const AParams& params);
	virtual AParam PlayPreHuntAnim(const AParams& params);
	virtual AParam PlayHungryAnim(const AParams& params);
	virtual AParam PlayRandomIdleAnim(const AParams& params);
	virtual AParam CanSneeze(const AParams& params);
	virtual AParam SetFatalityAnims(const AParams& params);
	virtual AParam CanPerformFatality(const AParams& params);
	virtual AParam AcquireFlockTarget(const AParams& params);
	virtual AParam CanGetUp(const AParams& params);
	virtual AParam CanRamTarget(const AParams& params);
	virtual AParam SetMusterSteering(const AParams& params);
	virtual AParam CanAmbush(const AParams& params);
	virtual AParam HasTickInfestation(const AParams& params);
	virtual AParam HasBumbleFoot(const AParams& params);

	void AddCommandInstruction(ADirectivesList::eDirectiveTypesEnum type);
	JPOG_CONST_RESULT bool IsCommandListEmpty() const;
	JPOG_CONST_RESULT float GetDriveRate(unsigned int index) const;
	int GetVarIndex(const Toshi::TCString& name); // these two: -1 if there is none
	int GetDriveRateIndex(const Toshi::TCString& name);
	AUnitBehaviour* GetBehaviour();
	AUnitTerritory* GetTerritory() const;
	void ForceDriveRefresh();
	void DrivesSwitched(); // starts the new behaviour afresh

	AUnit* GetTargetedUnit(); // or null
	bool HasTarget();
	const Toshi::TVector3& GetTargetPosition();
	// By the name of what the perception looks for, or anything. False, and no target, if there is none.
	bool AcquireTarget(const Toshi::TCString& name, UnitCompare compare, Toshi::TManagedPtr<AUnitProxy>& target);
	bool AcquireTarget(UnitCompare compare, Toshi::TManagedPtr<AUnitProxy>& target);
	bool IsUnitScaredOfMe(AUnit& unit);

	// A lure attracts it for a while.
	void SetIsNearLure(const Toshi::TManagedPtr<AUnitProxy>& lure);
	void SetNoLongerNearLure();
	bool IsNearLure();
	const Toshi::TManagedPtr<AUnitProxy>& GetNearbyLure();

	bool JoinFlock(AUnit& unit); // the herd of the unit, or a new one with it
	void LeaveFlock();
	bool IsAwayFromFlock(float radiusFactor);
	bool IsFlockAlpha() const;
	bool IsGroupHunt() const;

	bool SeekRandomPointInsideTerritory(float radiusFactor);
	bool IsUnitInsideTerritory(
	    float radiusFactor); // quirk `unit-territory-factor`: a factor of the square of the radius
	bool IsTerritoryAllowed() const;
	bool IsTerritoryScriptRunning() const;
	bool IsTerritorialLocked() const;
	bool IsTerritorialDefense() const;
	bool IsTerritorial() const;
	void SetDefendTerritory(bool isDefended);
	bool IsDefendTerritory() const;
	void SetTerritoryUpdateNeeded(bool isNeeded);
	bool IsTerritoryUpdateNeeded() const;

	bool HasMusterTarget() const;
	bool CreateKnockMusterZone(bool isCalm, AUnit* target); // null for its own target
	bool IsLatchedOn();
	bool HasSteerEffectInternal() const;
	bool LookAtPosition(const Toshi::TVector3& position, bool isInstant, float speed);
	bool IsRoad(const Toshi::TVector3& position, float radius);
	void SetCreatureSteerTraits();
	bool SetSpeedModifierInternal(float modifier); // the alpha of a herd is slower than the others
	bool SetSpeedModifierWalkInternal(float modifier);

	bool SetDefenseRoar(bool isOn);
	bool IsDefenseRoar() const;
	bool SetSick(bool isSick);
	bool IsHurt() const;
	bool IsRampaging() const;
	bool IsEdible() const;
	bool UpdateDecay(float amount); // true when nothing is left
	void SetNoAttackFlags(unsigned int flags);
	void SetNoAttackEnable(bool isEnabled);
	void SetDisplayPanic(bool isShown);
	void SetDisallowRestState(bool isDisallowed);
	void SetMachineLocked(bool isLocked);
	bool IsMachineLocked() const;
	bool PhotoFlashUnit();
	bool IsFenceElectrified(AUnit* unit);

	// Puts a new unit of the type onto a locator. Scaled by the size of the target if there is one.
	bool AttachActionUnit(const Toshi::TCString& type, const Toshi::TCString& locator, float size, bool isTargetScaled);
	bool DestroyUnit(AUnit* unit);

	// What the state machines call.
	// Commands.
	AParam IsCommandListEmpty(const AParams& params);
	AParam DeleteCurrentCommand(const AParams& params);

	// Herds.
	AParam IsInFlock(const AParams& params);
	AParam CanJoinTargetFlock(const AParams& params);
	AParam JoinTargetFlock(const AParams& params);
	AParam IsTargetFlockBetter(const AParams& params);
	AParam IsAwayFromFlock(const AParams& params);
	AParam SeekTowardsFlock(const AParams& params);
	AParam CanFlock(const AParams& params);
	AParam SetFlockImpulse(const AParams& params);
	AParam GetFlockTarget(const AParams& params);
	AParam SetFlockTarget(const AParams& params);
	AParam ClearFlockTarget(const AParams& params);
	AParam FlockHasTarget(const AParams& params);
	AParam SetFlockHungerNeed(const AParams& params);
	AParam GetFlockHungerNeed(const AParams& params);
	AParam InitFlockAway(const AParams& params);
	AParam UpdateFlockAway(const AParams& params);
	AParam CanAttackTarget(const AParams& params);

	// State of the machine.
	AParam Print(const AParams& params);
	AParam LockDeadPose(const AParams& params);
	AParam SetDeadTranslate(const AParams& params);
	AParam LockMachine(const AParams& params);
	AParam LockTargetMachine(const AParams& params);
	AParam IsNextDrive(const AParams& params);
	AParam SetTargetPoint(const AParams& params);
	AParam SetWander(const AParams& params);

	// Moving.
	AParam PushTarget(const AParams& params);
	AParam LatchOnTarget(const AParams& params);
	AParam IsAttached(const AParams& params);
	AParam UnLatchFromTarget(const AParams& params);
	AParam SetStandStill(const AParams& params);
	AParam SetStandStillTarget(const AParams& params);
	AParam HasArrived(const AParams& params);
	AParam SeekTarget(const AParams& params);
	AParam SeekTargetOffset(const AParams& params);
	AParam SeekTargetOffsetParam(const AParams& params);
	AParam SeekBehindTarget(const AParams& params);
	AParam SeekPosOffset(const AParams& params);
	AParam AcquireWaterPoint(const AParams& params);
	AParam SeekWaterPoint(const AParams& params);
	AParam FaceWaterPoint(const AParams& params);
	AParam AvoidTarget(const AParams& params);
	AParam SetSpeedDirect(const AParams& params);
	AParam SetSpeedModifier(const AParams& params);
	AParam SetSpeedModifierWalk(const AParams& params);
	AParam SetSpeedModifierRun(const AParams& params);
	AParam UpdateFleeSpeed(const AParams& params);
	AParam ClearTarget(const AParams& params);
	AParam SeekRandomPointInsideTerritory(const AParams& params);
	AParam FaceTarget(const AParams& params);
	AParam FaceTargetInstant(const AParams& params);
	AParam FaceTargetLocator(const AParams& params);
	AParam FaceTargetsFacing(const AParams& params);
	AParam FaceLand(const AParams& params);
	AParam FaceSetPosition(const AParams& params);
	AParam FenceLeapSnap(const AParams& params);
	AParam FenceLeapInterp(const AParams& params);
	AParam FenceShockFall(const AParams& params);
	AParam FaceSideOnToTarget(const AParams& params);
	AParam SetAvoidanceSteer(const AParams& params);
	AParam SetAvoidanceWorld(const AParams& params);
	AParam SetMass(const AParams& params);
	AParam StepBackFromTarget(const AParams& params);
	AParam StepBack(const AParams& params);
	AParam SetLockFacing(const AParams& params);
	AParam SetTransfromFromLocator(const AParams& params);
	AParam IsTargetStationary(const AParams& params);
	AParam IsSteerStuck(const AParams& params);
	AParam SetStuckFlag(const AParams& params);

	// Buildings.
	AParam EnterBuilding(const AParams& params);
	AParam SeekBuildingEntranceOffset(const AParams& params);
	AParam IsInBuilding(const AParams& params);

	// Sounds.
	AParam PlaySound(const AParams& params);
	AParam StopLoopingSound(const AParams& params);
	AParam PlayDistressedSound(const AParams& params);

	// Directions.
	AParam IsTargetOnLeft(const AParams& params);
	AParam IsFacingTarget(const AParams& params);
	AParam IsFacingTargetUnit(const AParams& params);
	AParam IsFacingTargetsFacing(const AParams& params);
	AParam IsFacingOppositeTargetsFacing(const AParams& params);

	// Timers.
	AParam SetRandomTimerBetween(const AParams& params);
	AParam IsTimerUp(const AParams& params);

	// Territory.
	AParam IsUnitInsideTerritory(const AParams& params);
	AParam AddTerritoryFactor(const AParams& params);
	AParam LockTargetTerritoryBhvr(const AParams& params);
	AParam LockTerritoryBhvr(const AParams& params);
	AParam SetTerritoryScriptRunning(const AParams& params);
	AParam IsTargetTerritoryScriptRunning(const AParams& params);
	AParam IsTargetTerritoryAllowed(const AParams& params);
	AParam SetTerritoryUpdateNeeded(const AParams& params);
	AParam SetDefendTerritory(const AParams& params);

	// The ground.
	AParam IsInGrazeArea(const AParams& params);
	AParam IsInWaterArea(const AParams& params);
	AParam IsAwayFromWater(const AParams& params);
	AParam AcquireTree(const AParams& params);
	AParam EatFromTree(const AParams& params);

	// Targets.
	AParam SetTargetsTargetToMe(const AParams& params);
	AParam SetTargetToFaceMe(const AParams& params);
	AParam SetVisibility(const AParams& params);
	AParam AcquireFence(const AParams& params);
	AParam AcquireBuilding(const AParams& params);
	AParam AcquireClosestAliveUnit(const AParams& params);
	AParam RemoveTargetFromPerception(const AParams& params);
	AParam IsTargetPosWaterArea(const AParams& params);
	AParam IsTargetHuman(const AParams& params);
	AParam IsTargetVehicle(const AParams& params);
	AParam IsTargetDinosaur(const AParams& params);
	AParam IsTargetHelicopter(const AParams& params);
	AParam ControlHuman(const AParams& params);
	AParam IsHumanWaitingToDie(const AParams& params);
	AParam IsHumanAttached(const AParams& params);
	AParam KillHuman(const AParams& params);
	AParam AcquireHuman(const AParams& params);
	AParam IsTargetInBuilding(const AParams& params);
	AParam IsTargetSameSpecies(const AParams& params);
	AParam SetKillCause(const AParams& params);
	AParam IsKillCause(const AParams& params);

	// Animations; parameters are the state, the rest of the name and whether to tell the end.
	AParam PlayAnimState(const AParams& params);
	AParam PlayAnimStateLooping(const AParams& params);
	AParam PlayAnimLooping(const AParams& params);
	AParam PlayAnim(const AParams& params);
	AParam PlayAnimInstant(const AParams& params);
	AParam PlayAnimInstantRandom(const AParams& params);
	AParam PlayAnimSpeed(const AParams& params);
	AParam PlayAnimLinked(const AParams& params);
	AParam AnimStateFinished(const AParams& params);
	AParam AddRandomAnimation(const AParams& params);
	AParam IsAnimStatePlaying(const AParams& params);
	AParam IsAnimPlaying(const AParams& params);
	AParam IsAnimPlayingTarget(const AParams& params);
	AParam IsAnimLoaded(const AParams& params);
	AParam IsRandomAnimLoaded(const AParams& params);
	AParam StopAnimState(const AParams& params);
	AParam StopAnim(const AParams& params);
	AParam StopAnimInstant(const AParams& params);
	AParam StopAnimLinked(const AParams& params);
	AParam IsIdleLocked(const AParams& params);
	AParam SetRunMode(const AParams& params);
	AParam SetWalkBackMode(const AParams& params);
	AParam SetSick(const AParams& params);
	AParam SetAutoMovementBlend(const AParams& params);
	AParam StopAllUserAnimations(const AParams& params);
	AParam SetAutoLinkAnimOff(const AParams& params);
	AParam SetAutoLinkAnimOffTarget(const AParams& params);
	AParam SetLockLastPose(const AParams& params);
	AParam SetLockLastPoseTarget(const AParams& params);
	AParam PlayAnimParam(const AParams& params);
	AParam PlayAnimParamTarget(const AParams& params);
	AParam SetLockLastPoseParam(const AParams& params);
	AParam IsAnimPlayingParam(const AParams& params);
	AParam IsAnimLoadedParam(const AParams& params);
	AParam StopAnimInstantParam(const AParams& params);
	AParam PlayAnimTarget(const AParams& params);
	AParam PlayAnimLoopingTarget(const AParams& params);
	AParam PlayAnimLinkedTarget(const AParams& params);
	AParam StopAnimTarget(const AParams& params);
	AParam StopAnimStateTarget(const AParams& params);
	AParam StopAnimLinkedTarget(const AParams& params);
	AParam SetAutoMovementBlendTarget(const AParams& params);
	AParam StopAllUserAnimationsTarget(const AParams& params);

	// Fights and vehicles.
	AParam CanWinFatality(const AParams& params);
	AParam SetInterpolation(const AParams& params);
	AParam SetInterpolationTarget(const AParams& params);
	AParam StopVehicleTarget(const AParams& params);
	AParam SetVehicleInterpolation(const AParams& params);
	AParam InterpolateVehicleDir(const AParams& params);

	// Looking.
	AParam StartLook(const AParams& params);
	AParam StopLook(const AParams& params);
	AParam StopLookTarget(const AParams& params);
	AParam SetLookSpeed(const AParams& params);
	AParam SetRandomLookTimer(const AParams& params);
	AParam DestroyActionUnit(const AParams& params);
	AParam LookAtTargetPosition(const AParams& params);
	AParam LookAtLookTargetPosition(const AParams& params);
	AParam LookAtRandomPosition(const AParams& params);
	AParam LookAtRandomPositionExtent(const AParams& params);
	AParam LookAt(const AParams& params);
	AParam SetSeekAnim(const AParams& params);

	// Variables, by name.
	AParam GetVariable(const AParams& params);
	AParam SetVariable(const AParams& params);
	AParam UpdateVariable(const AParams& params);
	AParam UpdateDeltaVariable(const AParams& params);
	AParam UpdateDeltaTraitVariable(const AParams& params);
	AParam UpdateDeltaVariableTarget(const AParams& params);

	// Damage.
	AParam HurtTargetUnit(const AParams& params);
	AParam TargetHurtMe(const AParams& params);
	AParam SetHurt(const AParams& params);
	AParam SetTargetHurt(const AParams& params);
	AParam UpdateTargetKills(const AParams& params);
	AParam SetUpdateTargetKillsFlag(const AParams& params);

	// Finding targets.
	AParam AcquireTarget(const AParams& params);
	AParam AcquireLatchTarget(const AParams& params);
	AParam AcquireCannibalFoodTarget(const AParams& params);
	AParam AcquirePrefPrey(const AParams& params);
	AParam AcquireDinoTargetInProximity(const AParams& params);

	// Distances.
	AParam WithinTargetDistance(const AParams& params);
	AParam WithinTargetDistanceParam(const AParams& params);
	AParam InTargetProximity(const AParams& params);
	AParam InTargetProximityRadius(const AParams& params);
	AParam InSetPosProximity(const AParams& params);
	AParam InSetPosProximityRadius(const AParams& params);
	AParam InSetNuzzleProximity(const AParams& params);

	// Attacks.
	AParam CanKnockTarget(const AParams& params);
	AParam CanLatchTarget(const AParams& params);
	AParam CanNuzzleTarget(const AParams& params);
	AParam SetNuzzleTargetPos(const AParams& params);
	AParam CheckTailHittingTarget(const AParams& params);
	AParam CreateKnockMusterZone(const AParams& params);
	AParam CreateKnockMusterZoneTarget(const AParams& params);
	AParam SetMusterAngry(const AParams& params);
	AParam SetMusterAngryAttack(const AParams& params);
	AParam IsKnockRecoil(const AParams& params);
	AParam IsTargetLatchedOn(const AParams& params);
	AParam IsTargetDead(const AParams& params);
	AParam CanGrabTarget(const AParams& params);
	AParam GrabTarget(const AParams& params);
	AParam PreGrabTarget(const AParams& params);
	AParam ReleaseTarget(const AParams& params);
	AParam AttachTarget(const AParams& params);
	AParam DetachTarget(const AParams& params);
	AParam SwallowScaleTarget(const AParams& params);
	AParam SetDispInjured(const AParams& params);

	// Mustering.
	AParam GetMusterTarget(const AParams& params);
	AParam FleeMusterTarget(const AParams& params);
	AParam InMusterTargetRange(const AParams& params);

	// Waste.
	AParam DefecateStart(const AParams& params);
	AParam DefecateUpdate(const AParams& params);
	AParam DestroyTargetUnit(const AParams& params);

	// Fences.
	AParam RamFence(const AParams& params);
	AParam DetermineFenceSide(const AParams& params);
	AParam SetFenceExclusion(const AParams& params);
	AParam SeekFenceOffset(const AParams& params);
	AParam FaceFence(const AParams& params);
	AParam LeaveFence(const AParams& params);
	AParam IsTargetMedFence(const AParams& params);
	AParam IsFenceElectrified(const AParams& params);
	AParam CanBreakFence(const AParams& params);
	AParam DamageFence(const AParams& params);
	AParam AlertFenceJumpBreakout(const AParams& params);
	AParam ShockDamage(const AParams& params);
	AParam CanLandOnOtherFenceSide(const AParams& params);

	// Dead units and food.
	AParam StartDecay(const AParams& params);
	AParam UpdateDecay(const AParams& params);
	AParam IsTargetEdible(const AParams& params);
	AParam CarnEatTarget(const AParams& params);
	AParam HerbEatTarget(const AParams& params);
	AParam UpdateSleep(const AParams& params);

	// The machine of the target, and values passed between machines.
	AParam SetTargetToSlave(const AParams& params);
	AParam SetTargetFSM(const AParams& params);
	AParam IsTargetFSMRunning(const AParams& params);
	AParam SetNumPassedParam(const AParams& params);
	AParam SetNumPassedParamTarget(const AParams& params);
	AParam GetNumPassedParamTarget(const AParams& params);
	AParam SetPassedParam(const AParams& params);
	AParam GetPassedParam(const AParams& params);
	AParam GetPassedParamTarget(const AParams& params);
	AParam SetPassedParamTarget(const AParams& params);
	AParam SetPassedParamTargetKnockDir(const AParams& params);
	AParam SetRand(const AParams& params);

	// Others.
	AParam IsTargetSmall(const AParams& params);
	AParam IAmLarge(const AParams& params);
	AParam IAmSmall(const AParams& params);
	AParam SetCommandDrive(const AParams& params);
	AParam SetDeathDrive(const AParams& params);

	// Messages.
	AParam SendParkEvent(const AParams& params);
	AParam SendParkEventTarget(const AParams& params);
	AParam SendEnclosureEvent(const AParams& params);

	// Rampages.
	AParam SetRageIcon(const AParams& params);
	AParam SetRampageTime(const AParams& params);
	AParam SetRampageSleepTimer(const AParams& params);
	AParam GetRampageTime(const AParams& params);
	AParam InitStressHealthDecr(const AParams& params);
	AParam UpdateRampageHealth(const AParams& params);
	AParam SendComataseEvent(const AParams& params);

	// Defence.
	AParam SetDefenseRoar(const AParams& params);
	AParam SetDefenseRoarTarget(const AParams& params);
	AParam GetDefenseTarget(const AParams& params);
	AParam SetIconType(const AParams& params);
	AParam DeleteAllCommands(const AParams& params);
	AParam GetRand(const AParams& params);
	AParam StopDecay(const AParams& params);
	AParam DestroyMyself(const AParams& params);
	AParam ClearMusterTarget(const AParams& params);
	AParam HasMusterTarget(const AParams& params);
	AParam IsDead(const AParams& params);
	AParam IsMusterAngryAttack(const AParams& params);
	AParam IsMusterAngry(const AParams& params);
	AParam HasTarget(const AParams& params);
	AParam LookEnd(const AParams& params);
	AParam IsRandomLookTimerUp(const AParams& params);
	AParam AcquireClosestLookTarget(const AParams& params);
	AParam IsAutoMovementBlendOn(const AParams& params);
	AParam StopAllRandomAnimations(const AParams& params);
	AParam AcquireClosestUnit(const AParams& params);
	AParam IsTerritorial(const AParams& params);
	AParam UpdateTerritoryAesthetics(const AParams& params);
	AParam IsDefendTerritory(const AParams& params);
	AParam IsTerritoryUpdateNeeded(const AParams& params);
	AParam IsTargetTerritoryBhvrLocked(const AParams& params);
	AParam StopAllLoopingSounds(const AParams& params);
	AParam HasSteerEffect(const AParams& params);
	AParam IsFenceShot(const AParams& params);
	AParam SeekSetDirection(const AParams& params);
	AParam SeekSetPosition(const AParams& params);
	AParam DisallowRestState(const AParams& params);
	AParam WantDeadCollision(const AParams& params);
	AParam IsDeadPoseLocked(const AParams& params);
	AParam Assert(const AParams& params);
	AParam LeaveFlock(const AParams& params);
	AParam SendEnclosureEvent(const char* event);

	static AUnitOrders* TSTDCALL StaticGetOrders();
	static void TSTDCALL PreCacheGenericBehaviours();
	static void TSTDCALL PreCacheSpecificBehaviours();

	static bool TSTDCALL LatchUnitCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);
	static bool TSTDCALL AnyAliveUnitCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);
	static bool TSTDCALL DiffNoAttackTypeUnitCompare(const AUnit& unit, const AUnit& target, const AUnit* best,
	                                                 bool& isDone);
	static bool TSTDCALL IsPlaymateCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);
	static bool TSTDCALL IsFlockPlaymateCompare(const AUnit& unit, const AUnit& target, const AUnit* best,
	                                            bool& isDone);
	static bool TSTDCALL FoodPreferredCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);
	static bool TSTDCALL IsCannibalFoodTargetCompare(const AUnit& unit, const AUnit& target, const AUnit* best,
	                                                 bool& isDone);
	static bool TSTDCALL IsNonCannibalFoodTargetCompare(const AUnit& unit, const AUnit& target, const AUnit* best,
	                                                    bool& isDone);
	static bool TSTDCALL KnockMusterCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);
	static bool TSTDCALL EdibleDinosCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);
	static bool TSTDCALL IsAttackableBuilding(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);
	static bool TSTDCALL AnyUnitCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);
	static bool TSTDCALL IsHumanUnitCompare(const AUnit& unit, const AUnit& target, const AUnit* best, bool& isDone);

	static Toshi::TClass m_sClass;

protected:
	enum StateFlags : unsigned int // our names
	{
		STATE_DEAD_POSE = 0x1,
		STATE_MACHINE_LOCKED = 0x2,
		STATE_TERRITORIAL = 0x4,
		STATE_TERRITORY_LOCKED = 0x8,
		STATE_TERRITORY_SCRIPT = 0x10,
		STATE_ENRAGED = 0x20,
		STATE_NO_ATTACK = 0x40,
		STATE_NO_FLOCK_IMPULSE = 0x80,
		STATE_HURT = 0x100,
		STATE_TERRITORY_UPDATE = 0x200,
		STATE_DEFEND_TERRITORY = 0x400,
		STATE_FENCE_EXCLUDED = 0x800,
		STATE_TERRITORIAL_DEFENSE = 0x1000,
		STATE_GROUP_HUNT = 0x2000,
		STATE_FLOCK_HUNGER = 0x4000,
		STATE_FENCE_SHOT = 0x8000,
		STATE_THREAT_SCALE = 0x10000,
		STATE_DECAYED = 0x20000,
		STATE_DECAYING = 0x40000,
		STATE_DISPLAY_INJURED = 0x80000,
		STATE_NEAR_LURE = 0x100000,
		STATE_DISALLOW_REST = 0x200000,
		STATE_MUSTER_ANGRY = 0x400000,
		STATE_MUSTER_ANGRY_ATTACK = 0x800000,
		STATE_RAMPAGING = 0x1000000,
		STATE_FORCE_STRESS = 0x2000000,
		STATE_DEFENSE_ROAR = 0x4000000,
		STATE_FAR_AWAY = 0x8000000,
		STATE_NO_CANNIBAL = 0x10000000,
		STATE_RAGE_ICON = 0x20000000,
		STATE_PANIC = 0x40000000,
		STATE_UPDATE_TARGET_KILLS = 0x80000000
	};

	enum AttachState : int // our names: how it moves without its steering
	{
		ATTACH_NONE,
		ATTACH_LATCHING,
		ATTACH_LATCHED,
		ATTACH_FALLING,
		ATTACH_GRABBED,
		ATTACH_HELD,
		ATTACH_TO_POSITION,
		ATTACH_VEHICLE,
		ATTACH_FENCE_LEAP,
		ATTACH_FENCE_FALL
	};

	bool OnCreate() override;
	void OnDestroy() override;
	void Imp_UpdateControl(float time) override;
	bool Imp_UpdateMovement(float time) override;
	void Imp_UpdateAesthetics(float time) override;
	void Imp_GetSteeringEffect(float time, Toshi::TVector3& velocity, Toshi::TVector3& force) override;
	void GetSceneGraphType(bool& hasShadow, int& kind) override;
	virtual bool SetCommandMode();
	virtual void OnLoadBehaviour();

	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	static void TSTDCALL LoadGenericBehaviours(EGENERIC_BEHAVIOUR_TYPES type, const Toshi::TCString& unit);
	static void TSTDCALL RegisterBehaviourFunctions();

	bool HasFlags(unsigned int flags) const { return (m_uiState & flags) != 0; } // our name
	void SetFlags(unsigned int flags, bool isSet)                                // our name
	{
		m_uiState = isSet ? m_uiState | flags : m_uiState & ~flags;
	}

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AParam DeleteAll(ADirectivesList& list, const AParams& params);
	AParam IsListEmpty(ADirectivesList& list, const AParams& params);
	AParam DeleteCurrent(ADirectivesList& list, const AParams& params);

	static const char* m_szHerbFoodTypes[3];
	static const char* m_szVarNames[VAR_COUNT];
	static const float scm_HackGracePeriod;
	static const float scm_fLureTimeout;

protected:
	static constexpr int DRIVE_RATE_COUNT = 7; // our name

	ADirectivesList m_oCommands;
	ADriveManager* m_pDriveManager;
	unsigned char m_uiPrimaryDrive; // the strongest one
	unsigned char m_uiCurrentDrive; // whose behaviour runs
	bool m_bIsDriveChanging;
	AUnitBehaviour* m_pBehaviour;
	AUnitTerritory* m_pTerritory;
	AFlock* m_pFlock;
	float m_fDeltaTime;
	float m_fUpdatePhase;
	Toshi::TVector3 m_vTargetPosition;
	Toshi::TManagedPtr<AUnitProxy> m_pTarget;
	ALocator* m_pLatchLocator; // of the target
	Toshi::TManagedPtr<AUnitProxy> m_pLookTarget;
	Toshi::TManagedPtr<AUnitProxy> m_pMusterTarget;
	Toshi::TManagedPtr<AUnitProxy> m_pDefenseTarget;
	AUnitTimer m_oLookTimer;
	int m_iRandom;
	float m_fFleeSpeed;
	Toshi::TManagedPtr<AUnitProxy> m_pActionUnit; // see AttachActionUnit
	APerception* m_pActivePerception;
	float m_afDriveRates[DRIVE_RATE_COUNT];
	float m_afVars[VAR_COUNT];
	Toshi::TVector3 m_vAttachOffset;   // depends on the state below
	Toshi::TVector3 m_vEffectVelocity; // depends on the state below
	int m_iAttachState;
	unsigned int m_uiState;
	int m_iUnknown168;
	float m_fVisibility;
	int m_iUnknown170;
	float m_fFlockAwayTime;
	Toshi::TVector3 m_vMusterDirection;
	float m_fLureTime;
	Toshi::TManagedPtr<AUnitProxy> m_pLure;
	unsigned int m_uiNoAttackFlags;
	AUnitTimers m_oTimers;
	float m_fHackCountDownTime;
};

JPOG_ASSERT_SIZE(AActiveUnit, 0x210);
