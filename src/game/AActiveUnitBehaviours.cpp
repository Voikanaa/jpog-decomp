// The state machines of the units and the functions that they can call.

#include "game/AActiveUnit.h"
#include "game/ADrivesEnumeration.h"
#include "game/AFSM.h"
#include "game/ASoundManager.h"
#include "game/AUnitBehaviourMgr.h"
#include "game/AUnitIcons.h"
#include "game/AUnitManager.h"
#include "toshi/kernel/strings/TCString.h"

using Toshi::TCString;

namespace
{

constexpr int CALLABLE = -1; // for other machines, not for a behaviour

struct BehaviourFile
{
	const char* file; // in Data/Units/Win
	const char* name;
	int behaviour;
};

constexpr BehaviourFile LOOK_FILES[] = {
    {"GenFSM/LookProx.fsm", "LookProximity", CALLABLE},
    {"GenFSM/LookTrgt.fsm", "LookTarget", CALLABLE},
    {"GenFSM/LookRand.fsm", "LookRandom", CALLABLE},
};

// For some types of dinosaurs.
constexpr BehaviourFile SPECIFIC_FILES[] = {
    {"JoinFlck.fsm", "JoinFlock", CALLABLE},
    {"GaliPlay.fsm", "GalliPlay", 13},
    {"EdThrow.fsm", "EdmontThrowOff", CALLABLE},
    {"EdDfnd.fsm", "EdmontFlee", 11},
    {"EdGraze.fsm", "EdmontGraze", 5},
    {"TricVhcl.fsm", "TriceraAttackVehicle", CALLABLE},
    {"TricDfnd.fsm", "TriceraFlee", 11},
    {"RaptFenc.fsm", "RaptorFence", CALLABLE},
    {"RaptBld.fsm", "RaptorBuilding", CALLABLE},
    {"RaptVis.fsm", "RaptorVistorAttack", CALLABLE},
    {"RaptHunt.fsm", "RaptorHunt", CALLABLE},
    {"RaptEat.fsm", "RaptorEat", CALLABLE},
    {"RaptAtk.fsm", "RaptorAttack", CALLABLE},
    {"RaptHngr.fsm", "RaptorHunger", 5},
    {"RaptStrs.fsm", "RaptorStress", 16},
    {"GenFSM/CarnGrab.fsm", "CarnGrab", CALLABLE},
    {"GenFSM/GrabPpl.fsm", "CarnGrabHuman", CALLABLE},
    {"GenFSM/ChasePpl.fsm", "CarnChaseHuman", CALLABLE},
    {"GenFSM/AtkVehcl.fsm", "AttackVehicle", CALLABLE},
    {"GrabOnly.fsm", "GrabOnly", CALLABLE},
    {"GenFSM/SpecAttk.fsm", "SpecialAttack", CALLABLE},
    {"SpnAmbsh.fsm", "SpinoAmbush", CALLABLE},
    {"SpnoEat.fsm", "SpinoEat", CALLABLE},
    {"SpnoHngr.fsm", "SpinoHunger", 5},
    {"SpnoTrty.fsm", "SpinoTerritory", 10},
    {"SpnoStrs.fsm", "SpinoStress", 16},
    {"SpnoFlee.fsm", "SpinoFlee", 11},
    {"PchyTrty.fsm", "PachyTerritory", 10},
};

// For all carnivores.
constexpr BehaviourFile CARNIVORE_FILES[] = {
    {"GenFSM/FallOvr.fsm", "FallOver", CALLABLE},
    {"GenFSM/ThrowOff.fsm", "ThrowOff", CALLABLE},
    {"GenFSM/KnockOvr.fsm", "KnockOver", CALLABLE},
    {"GenFSM/SpitRecl.fsm", "SpitRecoil", CALLABLE},
    {"GenFSM/Ram.fsm", "Ram", CALLABLE},
    {"GenFSM/AtkVehcl.fsm", "AttackVehicle", CALLABLE},
    {"JoinFlck.fsm", "JoinFlock", CALLABLE},
    {"GenFSM/Recoil.fsm", "Recoil", CALLABLE},
    {"GenFSM/DefTerr.fsm", "GenDefendTerritory", CALLABLE},
    {"GenFSM/EstTerr.fsm", "GenUpdateTerritory", CALLABLE},
    {"GenFSM/Nuzzle.fsm", "Nuzzle", CALLABLE},
    {"DinoFSM/C_Idle.fsm", "CGenIdle", 1},
    {"DinoFSM/C_Defc.fsm", "CGenDefecate", 7},
    {"DinoFSM/C_Defd.fsm", "CGenDefend", 12},
    {"DinoFSM/C_Exhn.fsm", "CGenExhaustion", 9},
    {"DinoFSM/C_Flee.fsm", "CGenFlee", 11},
    {"DinoFSM/C_Hngr.fsm", "CGenHunger", 5},
    {"DinoFSM/C_Mate.fsm", "CGenMate", 15},
    {"DinoFSM/C_Idle.fsm", "CGenPlay", 13},
    {"DinoFSM/C_Slp.fsm", "CGenSleep", 8},
    {"DinoFSM/C_Trty.fsm", "CGenTerritory", 10},
    {"DinoFSM/C_Thrs.fsm", "CGenThirst", 6},
    {"DinoFSM/C_Drct.fsm", "CGenCommand", 19},
    {"DinoFSM/C_Dead.fsm", "CGenDead", 2},
    {"DinoFSM/C_Idle.fsm", "CGenIdle", 20},
    {"DinoFSM/C_Sed.fsm", "CGenSedate", 4},
    {"DinoFSM/C_Strs.fsm", "CGenStress", 16},
    {"DinoFSM/H_Sick.fsm", "CGenSick", 17},
    {"DinoFSM/H_Lure.fsm", "CGenLure", 21},
    {"DinoFSM/H_Hurt.fsm", "CGenHurt", 22},
    {"DinoFSM/C_DefTer.fsm", "CGenDefTerritory", 23},
    {"GenFSM/Muster.fsm", "Muster", 24},
};

// For all herbivores.
constexpr BehaviourFile HERBIVORE_FILES[] = {
    {"GenFSM/FallOvr.fsm", "FallOver", CALLABLE},
    {"GenFSM/ThrowOff.fsm", "ThrowOff", CALLABLE},
    {"GenFSM/KnockOvr.fsm", "KnockOver", CALLABLE},
    {"GenFSM/Ram.fsm", "Ram", CALLABLE},
    {"JoinFlck.fsm", "JoinFlock", CALLABLE},
    {"GenFSM/Recoil.fsm", "Recoil", CALLABLE},
    {"GenFSM/Nuzzle.fsm", "Nuzzle", CALLABLE},
    {"DinoFSM/H_Idle.fsm", "HGenIdle", 1},
    {"DinoFSM/H_Defc.fsm", "HGenDefecate", 7},
    {"DinoFSM/H_Defd.fsm", "HGenDefend", 12},
    {"DinoFSM/H_Exhn.fsm", "HGenExhaustion", 9},
    {"DinoFSM/H_Flee.fsm", "HGenFlee", 11},
    {"DinoFSM/H_Hngr.fsm", "HGenHunger", 5},
    {"DinoFSM/H_Mate.fsm", "HGenMate", 15},
    {"DinoFSM/H_PlayW.fsm", "HGenPlayW", 13},
    {"DinoFSM/H_Slp.fsm", "HGenSleep", 8},
    {"DinoFSM/H_Trty.fsm", "HGenTerritory", 10},
    {"DinoFSM/H_Thrs.fsm", "HGenThirst", 6},
    {"DinoFSM/H_Drct.fsm", "HGenCommand", 19},
    {"DinoFSM/H_Dead.fsm", "HGenDead", 2},
    {"DinoFSM/H_Sick.fsm", "HGenSick", 17},
    {"DinoFSM/H_Idle.fsm", "HGenIdle", 20},
    {"DinoFSM/H_Sed.fsm", "HGenSedate", 4},
    {"DinoFSM/H_Strs.fsm", "HGenStress", 16},
    {"DinoFSM/H_Lure.fsm", "HGenLure", 21},
    {"DinoFSM/H_Hurt.fsm", "HGenHurt", 22},
    {"GenFSM/Muster.fsm", "Muster", 24},
};

template <int COUNT> void Load(const BehaviourFile (&files)[COUNT], const TCString& unit)
{
	AUnitBehaviourMgr& behaviours = *AUnitManager::GetUnitManager()->GetBehaviourManager();
	for (const BehaviourFile& file : files)
	{
		const TCString path = TCString("Data/Units/Win/") + file.file;
		if (file.behaviour == CALLABLE)
			behaviours.LoadBehaviourCallable(path, file.name);
		else
			behaviours.LoadBehaviour(unit, path, file.name, file.behaviour);
	}
}

} // namespace

bool AActiveUnit::OnCreate()
{
	RegisterBehaviourFunctions();
	Load(LOOK_FILES, "");
	OnLoadBehaviour();
	LoadBaseDriveRates();
	m_pUnitManager->GetUnitIcons()->AddIcon(GetUID(), true);
	return AVisibleUnit::OnCreate();
}

void AActiveUnit::PreCacheGenericBehaviours()
{
	RegisterBehaviourFunctions();
	Load(LOOK_FILES, "");
	for (int type = 0; type < GENERIC_BEHAVIOUR_TYPE_COUNT; ++type)
		LoadGenericBehaviours(static_cast<EGENERIC_BEHAVIOUR_TYPES>(type), "");
}

void AActiveUnit::PreCacheSpecificBehaviours()
{
	Load(SPECIFIC_FILES, "");
}

void AActiveUnit::LoadGenericBehaviours(EGENERIC_BEHAVIOUR_TYPES type, const TCString& unit)
{
	if (type == GENERIC_CARNIVORE)
		Load(CARNIVORE_FILES, unit);
	else
		Load(HERBIVORE_FILES, unit);
}

void AActiveUnit::RegisterBehaviourFunctions()
{
	struct ScriptFunction
	{
		const char* name;
		AFnPtrWrapper::Function function;
		AFunctionMap::GetConstant getConstant; // for a parameter that is a name in the files
	};
	static const ScriptFunction s_aFunctions[] = {
	    {"Assert", &AActiveUnit::Assert, nullptr},
	    {"Print", &AActiveUnit::Print, nullptr},
	    {"IsDeadPoseLocked", &AActiveUnit::IsDeadPoseLocked, nullptr},
	    {"LockDeadPose", &AActiveUnit::LockDeadPose, nullptr},
	    {"SetDeadTranslate", &AActiveUnit::SetDeadTranslate, nullptr},
	    {"WantDeadCollision", &AActiveUnit::WantDeadCollision, nullptr},
	    {"LockMachine", &AActiveUnit::LockMachine, nullptr},
	    {"LockTargetMachine", &AActiveUnit::LockTargetMachine, nullptr},
	    {"IsNextDrive", &AActiveUnit::IsNextDrive, ADrivesEnumeration::GetDriveEnum},
	    {"DisallowRestState", &AActiveUnit::DisallowRestState, nullptr},
	    {"SetTargetPoint", &AActiveUnit::SetTargetPoint, nullptr},
	    {"SetWander", &AActiveUnit::SetWander, nullptr},
	    {"PushTarget", &AActiveUnit::PushTarget, nullptr},
	    {"LatchOnTarget", &AActiveUnit::LatchOnTarget, nullptr},
	    {"IsAttached", &AActiveUnit::IsAttached, nullptr},
	    {"UnLatchFromTarget", &AActiveUnit::UnLatchFromTarget, nullptr},
	    {"SetStandStill", &AActiveUnit::SetStandStill, nullptr},
	    {"SetStandStillTarget", &AActiveUnit::SetStandStillTarget, nullptr},
	    {"HasArrived", &AActiveUnit::HasArrived, nullptr},
	    {"AvoidTarget", &AActiveUnit::AvoidTarget, nullptr},
	    {"SetSpeedDirect", &AActiveUnit::SetSpeedDirect, nullptr},
	    {"SetSpeedModifier", &AActiveUnit::SetSpeedModifier, nullptr},
	    {"SetSpeedModifierWalk", &AActiveUnit::SetSpeedModifierWalk, nullptr},
	    {"SetSpeedModifierRun", &AActiveUnit::SetSpeedModifierRun, nullptr},
	    {"UpdateFleeSpeed", &AActiveUnit::UpdateFleeSpeed, nullptr},
	    {"ClearTarget", &AActiveUnit::ClearTarget, nullptr},
	    {"SeekRandomPointInsideTerritory", &AActiveUnit::SeekRandomPointInsideTerritory, nullptr},
	    {"FaceTarget", &AActiveUnit::FaceTarget, nullptr},
	    {"FaceTargetInstant", &AActiveUnit::FaceTargetInstant, nullptr},
	    {"FaceTargetLocator", &AActiveUnit::FaceTargetLocator, nullptr},
	    {"FaceTargetsFacing", &AActiveUnit::FaceTargetsFacing, nullptr},
	    {"FaceLand", &AActiveUnit::FaceLand, nullptr},
	    {"FaceSetPosition", &AActiveUnit::FaceSetPosition, nullptr},
	    {"FaceSideOnToTarget", &AActiveUnit::FaceSideOnToTarget, nullptr},
	    {"HasSteerEffect", &AActiveUnit::HasSteerEffect, nullptr},
	    {"SetAvoidanceSteer", &AActiveUnit::SetAvoidanceSteer, nullptr},
	    {"SetAvoidanceWorld", &AActiveUnit::SetAvoidanceWorld, nullptr},
	    {"SetMass", &AActiveUnit::SetMass, nullptr},
	    {"ScaleDeathRadius", &AActiveUnit::ScaleDeathRadius, nullptr},
	    {"StepBackFromTarget", &AActiveUnit::StepBackFromTarget, nullptr},
	    {"StepBack", &AActiveUnit::StepBack, nullptr},
	    {"SetLockFacing", &AActiveUnit::SetLockFacing, nullptr},
	    {"SetTransfromFromLocator", &AActiveUnit::SetTransfromFromLocator, nullptr},
	    {"IsTargetStationary", &AActiveUnit::IsTargetStationary, nullptr},
	    {"IsSteerStuck", &AActiveUnit::IsSteerStuck, nullptr},
	    {"SetStuckFlag", &AActiveUnit::SetStuckFlag, nullptr},
	    {"EnterBuilding", &AActiveUnit::EnterBuilding, nullptr},
	    {"SeekBuildingEntranceOffset", &AActiveUnit::SeekBuildingEntranceOffset, nullptr},
	    {"IsInBuilding", &AActiveUnit::IsInBuilding, nullptr},
	    {"SetRandomTimerBetween", &AActiveUnit::SetRandomTimerBetween, nullptr},
	    {"IsTimerUp", &AActiveUnit::IsTimerUp, nullptr},
	    {"IsUnitInsideTerritory", &AActiveUnit::IsUnitInsideTerritory, nullptr},
	    {"AddTerritoryFactor", &AActiveUnit::AddTerritoryFactor, nullptr},
	    {"IsTargetTerritoryBhvrLocked", &AActiveUnit::IsTargetTerritoryBhvrLocked, nullptr},
	    {"LockTargetTerritoryBhvr", &AActiveUnit::LockTargetTerritoryBhvr, nullptr},
	    {"LockTerritoryBhvr", &AActiveUnit::LockTerritoryBhvr, nullptr},
	    {"SetTerritoryScriptRunning", &AActiveUnit::SetTerritoryScriptRunning, nullptr},
	    {"IsTargetTerritoryScriptRunning", &AActiveUnit::IsTargetTerritoryScriptRunning, nullptr},
	    {"IsTargetTerritoryAllowed", &AActiveUnit::IsTargetTerritoryAllowed, nullptr},
	    {"IsTerritoryUpdateNeeded", &AActiveUnit::IsTerritoryUpdateNeeded, nullptr},
	    {"SetTerritoryUpdateNeeded", &AActiveUnit::SetTerritoryUpdateNeeded, nullptr},
	    {"IsDefendTerritory", &AActiveUnit::IsDefendTerritory, nullptr},
	    {"SetDefendTerritory", &AActiveUnit::SetDefendTerritory, nullptr},
	    {"UpdateTerritoryAesthetics", &AActiveUnit::UpdateTerritoryAesthetics, nullptr},
	    {"IsTerritorial", &AActiveUnit::IsTerritorial, nullptr},
	    {"IsInGrazeArea", &AActiveUnit::IsInGrazeArea, nullptr},
	    {"IsInWaterArea", &AActiveUnit::IsInWaterArea, nullptr},
	    {"IsAwayFromWater", &AActiveUnit::IsAwayFromWater, nullptr},
	    {"AcquireTree", &AActiveUnit::AcquireTree, nullptr},
	    {"EatFromTree", &AActiveUnit::EatFromTree, nullptr},
	    {"SetTargetsTargetToMe", &AActiveUnit::SetTargetsTargetToMe, nullptr},
	    {"SetTargetToFaceMe", &AActiveUnit::SetTargetToFaceMe, nullptr},
	    {"SetVisibility", &AActiveUnit::SetVisibility, nullptr},
	    {"AcquireFence", &AActiveUnit::AcquireFence, nullptr},
	    {"AcquireBuilding", &AActiveUnit::AcquireBuilding, nullptr},
	    {"AcquireClosestUnit", &AActiveUnit::AcquireClosestUnit, nullptr},
	    {"AcquireClosestAliveUnit", &AActiveUnit::AcquireClosestAliveUnit, nullptr},
	    {"IsTargetPosWaterArea", &AActiveUnit::IsTargetPosWaterArea, nullptr},
	    {"IsTargetHuman", &AActiveUnit::IsTargetHuman, nullptr},
	    {"IsTargetVehicle", &AActiveUnit::IsTargetVehicle, nullptr},
	    {"IsTargetDinosaur", &AActiveUnit::IsTargetDinosaur, nullptr},
	    {"IsTargetHelicopter", &AActiveUnit::IsTargetHelicopter, nullptr},
	    {"ControlHuman", &AActiveUnit::ControlHuman, nullptr},
	    {"IsHumanWaitingToDie", &AActiveUnit::IsHumanWaitingToDie, nullptr},
	    {"IsHumanAttached", &AActiveUnit::IsHumanAttached, nullptr},
	    {"KillHuman", &AActiveUnit::KillHuman, nullptr},
	    {"AcquireHuman", &AActiveUnit::AcquireHuman, nullptr},
	    {"IsTargetInBuilding", &AActiveUnit::IsTargetInBuilding, nullptr},
	    {"IsTargetSameSpecies", &AActiveUnit::IsTargetSameSpecies, nullptr},
	    {"AddKillExperience", &AActiveUnit::AddKillExperience, nullptr},
	    {"SetKillCause", &AActiveUnit::SetKillCause, nullptr},
	    {"IsKillCause", &AActiveUnit::IsKillCause, nullptr},
	    {"PlayAnimState", &AActiveUnit::PlayAnimState, nullptr},
	    {"PlayAnimStateLooping", &AActiveUnit::PlayAnimStateLooping, nullptr},
	    {"PlayAnimLooping", &AActiveUnit::PlayAnimLooping, nullptr},
	    {"PlayAnim", &AActiveUnit::PlayAnim, nullptr},
	    {"PlayAnimInstant", &AActiveUnit::PlayAnimInstant, nullptr},
	    {"PlayAnimInstantRandom", &AActiveUnit::PlayAnimInstantRandom, nullptr},
	    {"PlayAnimSpeed", &AActiveUnit::PlayAnimSpeed, nullptr},
	    {"PlayAnimLinked", &AActiveUnit::PlayAnimLinked, nullptr},
	    {"PlayPreHuntAnim", &AActiveUnit::PlayPreHuntAnim, nullptr},
	    {"PlayHungryAnim", &AActiveUnit::PlayHungryAnim, nullptr},
	    {"PlayRandomIdleAnim", &AActiveUnit::PlayRandomIdleAnim, nullptr},
	    {"StopAnimState", &AActiveUnit::StopAnimState, nullptr},
	    {"StopAnim", &AActiveUnit::StopAnim, nullptr},
	    {"StopAnimInstant", &AActiveUnit::StopAnimInstant, nullptr},
	    {"StopAnimLinked", &AActiveUnit::StopAnimLinked, nullptr},
	    {"SetAutoMovementBlend", &AActiveUnit::SetAutoMovementBlend, nullptr},
	    {"IsAutoMovementBlendOn", &AActiveUnit::IsAutoMovementBlendOn, nullptr},
	    {"StopAllUserAnimations", &AActiveUnit::StopAllUserAnimations, nullptr},
	    {"SetAutoMovementBlendTarget", &AActiveUnit::SetAutoMovementBlendTarget, nullptr},
	    {"StopAllUserAnimationsTarget", &AActiveUnit::StopAllUserAnimationsTarget, nullptr},
	    {"SetAutoLinkAnimOff", &AActiveUnit::SetAutoLinkAnimOff, nullptr},
	    {"SetAutoLinkAnimOffTarget", &AActiveUnit::SetAutoLinkAnimOffTarget, nullptr},
	    {"SetLockLastPose", &AActiveUnit::SetLockLastPose, nullptr},
	    {"SetLockLastPoseTarget", &AActiveUnit::SetLockLastPoseTarget, nullptr},
	    {"PlayAnimParam", &AActiveUnit::PlayAnimParam, nullptr},
	    {"PlayAnimParamTarget", &AActiveUnit::PlayAnimParamTarget, nullptr},
	    {"SetLockLastPoseParam", &AActiveUnit::SetLockLastPoseParam, nullptr},
	    {"IsAnimPlayingParam", &AActiveUnit::IsAnimPlayingParam, nullptr},
	    {"IsAnimLoadedParam", &AActiveUnit::IsAnimLoadedParam, nullptr},
	    {"StopAnimInstantParam", &AActiveUnit::StopAnimInstantParam, nullptr},
	    {"StartLook", &AActiveUnit::StartLook, nullptr},
	    {"StopLook", &AActiveUnit::StopLook, nullptr},
	    {"StopLookTarget", &AActiveUnit::StopLookTarget, nullptr},
	    {"SetLookSpeed", &AActiveUnit::SetLookSpeed, nullptr},
	    {"AcquireClosestLookTarget", &AActiveUnit::AcquireClosestLookTarget, nullptr},
	    {"SetRandomLookTimer", &AActiveUnit::SetRandomLookTimer, nullptr},
	    {"IsRandomLookTimerUp", &AActiveUnit::IsRandomLookTimerUp, nullptr},
	    {"DestroyActionUnit", &AActiveUnit::DestroyActionUnit, nullptr},
	    {"PlayAnimTarget", &AActiveUnit::PlayAnimTarget, nullptr},
	    {"PlayAnimLoopingTarget", &AActiveUnit::PlayAnimLoopingTarget, nullptr},
	    {"PlayAnimLinkedTarget", &AActiveUnit::PlayAnimLinkedTarget, nullptr},
	    {"StopAnimTarget", &AActiveUnit::StopAnimTarget, nullptr},
	    {"StopAnimStateTarget", &AActiveUnit::StopAnimStateTarget, nullptr},
	    {"StopAnimLinkedTarget", &AActiveUnit::StopAnimLinkedTarget, nullptr},
	    {"CanWinFatality", &AActiveUnit::CanWinFatality, nullptr},
	    {"SetFatalityAnims", &AActiveUnit::SetFatalityAnims, nullptr},
	    {"CanPerformFatality", &AActiveUnit::CanPerformFatality, nullptr},
	    {"SetInterpolation", &AActiveUnit::SetInterpolation, nullptr},
	    {"SetInterpolationTarget", &AActiveUnit::SetInterpolationTarget, nullptr},
	    {"StopVehicleTarget", &AActiveUnit::StopVehicleTarget, nullptr},
	    {"SetVehicleInterpolation", &AActiveUnit::SetVehicleInterpolation, nullptr},
	    {"InterpolateVehicleDir", &AActiveUnit::InterpolateVehicleDir, nullptr},
	    {"AnimStateFinished", &AActiveUnit::AnimStateFinished, nullptr},
	    {"AddRandomAnimation", &AActiveUnit::AddRandomAnimation, nullptr},
	    {"StopAllRandomAnimations", &AActiveUnit::StopAllRandomAnimations, nullptr},
	    {"IsAnimStatePlaying", &AActiveUnit::IsAnimStatePlaying, nullptr},
	    {"IsAnimPlaying", &AActiveUnit::IsAnimPlaying, nullptr},
	    {"IsAnimPlayingTarget", &AActiveUnit::IsAnimPlayingTarget, nullptr},
	    {"IsAnimLoaded", &AActiveUnit::IsAnimLoaded, nullptr},
	    {"IsRandomAnimLoaded", &AActiveUnit::IsRandomAnimLoaded, nullptr},
	    {"IsIdleLocked", &AActiveUnit::IsIdleLocked, nullptr},
	    {"SetRunMode", &AActiveUnit::SetRunMode, nullptr},
	    {"SetWalkBackMode", &AActiveUnit::SetWalkBackMode, nullptr},
	    {"SetSick", &AActiveUnit::SetSick, nullptr},
	    {"CanSneeze", &AActiveUnit::CanSneeze, nullptr},
	    {"LookAtTargetPosition", &AActiveUnit::LookAtTargetPosition, nullptr},
	    {"LookAtLookTargetPosition", &AActiveUnit::LookAtLookTargetPosition, nullptr},
	    {"LookEnd", &AActiveUnit::LookEnd, nullptr},
	    {"LookAt", &AActiveUnit::LookAt, nullptr},
	    {"LookAtRandomPosition", &AActiveUnit::LookAtRandomPosition, nullptr},
	    {"LookAtRandomPositionExtent", &AActiveUnit::LookAtRandomPositionExtent, nullptr},
	    {"SetSeekAnim", &AActiveUnit::SetSeekAnim, nullptr},
	    {"GetVariable", &AActiveUnit::GetVariable, nullptr},
	    {"SetVariable", &AActiveUnit::SetVariable, nullptr},
	    {"UpdateVariable", &AActiveUnit::UpdateVariable, nullptr},
	    {"UpdateDeltaVariable", &AActiveUnit::UpdateDeltaVariable, nullptr},
	    {"UpdateDeltaTraitVariable", &AActiveUnit::UpdateDeltaTraitVariable, nullptr},
	    {"UpdateDeltaVariableTarget", &AActiveUnit::UpdateDeltaVariableTarget, nullptr},
	    {"HurtTargetUnit", &AActiveUnit::HurtTargetUnit, nullptr},
	    {"TargetHurtMe", &AActiveUnit::TargetHurtMe, nullptr},
	    {"SetHurt", &AActiveUnit::SetHurt, nullptr},
	    {"SetTargetHurt", &AActiveUnit::SetTargetHurt, nullptr},
	    {"UpdateTargetKills", &AActiveUnit::UpdateTargetKills, nullptr},
	    {"SetUpdateTargetKillsFlag", &AActiveUnit::SetUpdateTargetKillsFlag, nullptr},
	    {"DefecateStart", &AActiveUnit::DefecateStart, nullptr},
	    {"DefecateUpdate", &AActiveUnit::DefecateUpdate, nullptr},
	    {"DestroyTargetUnit", &AActiveUnit::DestroyTargetUnit, nullptr},
	    {"DestroyMyself", &AActiveUnit::DestroyMyself, nullptr},
	    {"RamFence", &AActiveUnit::RamFence, nullptr},
	    {"SetFenceExclusion", &AActiveUnit::SetFenceExclusion, nullptr},
	    {"SeekFenceOffset", &AActiveUnit::SeekFenceOffset, nullptr},
	    {"DetermineFenceSide", &AActiveUnit::DetermineFenceSide, nullptr},
	    {"FaceFence", &AActiveUnit::FaceFence, nullptr},
	    {"LeaveFence", &AActiveUnit::LeaveFence, nullptr},
	    {"FenceLeapSnap", &AActiveUnit::FenceLeapSnap, nullptr},
	    {"FenceLeapInterp", &AActiveUnit::FenceLeapInterp, nullptr},
	    {"FenceShockFall", &AActiveUnit::FenceShockFall, nullptr},
	    {"IsFenceShot", &AActiveUnit::IsFenceShot, nullptr},
	    {"IsTargetMedFence", &AActiveUnit::IsTargetMedFence, nullptr},
	    {"IsFenceElectrified", &AActiveUnit::IsFenceElectrified, nullptr},
	    {"CanBreakFence", &AActiveUnit::CanBreakFence, nullptr},
	    {"DamageFence", &AActiveUnit::DamageFence, nullptr},
	    {"CanAmbush", &AActiveUnit::CanAmbush, nullptr},
	    {"AlertFenceJumpBreakout", &AActiveUnit::AlertFenceJumpBreakout, nullptr},
	    {"ShockDamage", &AActiveUnit::ShockDamage, nullptr},
	    {"CanLandOnOtherFenceSide", &AActiveUnit::CanLandOnOtherFenceSide, nullptr},
	    {"StartDecay", &AActiveUnit::StartDecay, nullptr},
	    {"UpdateDecay", &AActiveUnit::UpdateDecay, nullptr},
	    {"StopDecay", &AActiveUnit::StopDecay, nullptr},
	    {"IsTargetEdible", &AActiveUnit::IsTargetEdible, nullptr},
	    {"CarnEatTarget", &AActiveUnit::CarnEatTarget, nullptr},
	    {"HerbEatTarget", &AActiveUnit::HerbEatTarget, nullptr},
	    {"UpdateSleep", &AActiveUnit::UpdateSleep, nullptr},
	    {"HasTarget", &AActiveUnit::HasTarget, nullptr},
	    {"AcquireTarget", &AActiveUnit::AcquireTarget, nullptr},
	    {"AcquireFlockTarget", &AActiveUnit::AcquireFlockTarget, nullptr},
	    {"AcquireLatchTarget", &AActiveUnit::AcquireLatchTarget, nullptr},
	    {"AcquireCannibalFoodTarget", &AActiveUnit::AcquireCannibalFoodTarget, nullptr},
	    {"AcquirePrefPrey", &AActiveUnit::AcquirePrefPrey, nullptr},
	    {"AcquireDinoTargetInProximity", &AActiveUnit::AcquireDinoTargetInProximity, nullptr},
	    {"SeekTarget", &AActiveUnit::SeekTarget, nullptr},
	    {"SeekTargetOffset", &AActiveUnit::SeekTargetOffset, nullptr},
	    {"SeekTargetOffsetParam", &AActiveUnit::SeekTargetOffsetParam, nullptr},
	    {"SeekBehindTarget", &AActiveUnit::SeekBehindTarget, nullptr},
	    {"SeekSetPosition", &AActiveUnit::SeekSetPosition, nullptr},
	    {"SeekSetDirection", &AActiveUnit::SeekSetDirection, nullptr},
	    {"SeekPosOffset", &AActiveUnit::SeekPosOffset, nullptr},
	    {"AcquireWaterPoint", &AActiveUnit::AcquireWaterPoint, nullptr},
	    {"SeekWaterPoint", &AActiveUnit::SeekWaterPoint, nullptr},
	    {"FaceWaterPoint", &AActiveUnit::FaceWaterPoint, nullptr},
	    {"WithinTargetDistance", &AActiveUnit::WithinTargetDistance, nullptr},
	    {"WithinTargetDistanceParam", &AActiveUnit::WithinTargetDistanceParam, nullptr},
	    {"InTargetProximity", &AActiveUnit::InTargetProximity, nullptr},
	    {"InTargetProximityRadius", &AActiveUnit::InTargetProximityRadius, nullptr},
	    {"InSetPosProximity", &AActiveUnit::InSetPosProximity, nullptr},
	    {"InSetPosProximityRadius", &AActiveUnit::InSetPosProximityRadius, nullptr},
	    {"InSetNuzzleProximity", &AActiveUnit::InSetNuzzleProximity, nullptr},
	    {"CanKnockTarget", &AActiveUnit::CanKnockTarget, nullptr},
	    {"CanGetUp", &AActiveUnit::CanGetUp, nullptr},
	    {"CanRamTarget", &AActiveUnit::CanRamTarget, nullptr},
	    {"CanLatchTarget", &AActiveUnit::CanLatchTarget, nullptr},
	    {"CanNuzzleTarget", &AActiveUnit::CanNuzzleTarget, nullptr},
	    {"SetNuzzleTargetPos", &AActiveUnit::SetNuzzleTargetPos, nullptr},
	    {"CreateKnockMusterZone", &AActiveUnit::CreateKnockMusterZone, nullptr},
	    {"CreateKnockMusterZoneTarget", &AActiveUnit::CreateKnockMusterZoneTarget, nullptr},
	    {"SetMusterAngry", &AActiveUnit::SetMusterAngry, nullptr},
	    {"SetMusterAngryAttack", &AActiveUnit::SetMusterAngryAttack, nullptr},
	    {"IsMusterAngry", &AActiveUnit::IsMusterAngry, nullptr},
	    {"IsMusterAngryAttack", &AActiveUnit::IsMusterAngryAttack, nullptr},
	    {"IsKnockRecoil", &AActiveUnit::IsKnockRecoil, nullptr},
	    {"CheckTailHittingTarget", &AActiveUnit::CheckTailHittingTarget, nullptr},
	    {"IsTargetLatchedOn", &AActiveUnit::IsTargetLatchedOn, nullptr},
	    {"IsTargetDead", &AActiveUnit::IsTargetDead, nullptr},
	    {"IsDead", &AActiveUnit::IsDead, nullptr},
	    {"CanGrabTarget", &AActiveUnit::CanGrabTarget, nullptr},
	    {"GrabTarget", &AActiveUnit::GrabTarget, nullptr},
	    {"PreGrabTarget", &AActiveUnit::PreGrabTarget, nullptr},
	    {"AttachTarget", &AActiveUnit::AttachTarget, nullptr},
	    {"DetachTarget", &AActiveUnit::DetachTarget, nullptr},
	    {"ReleaseTarget", &AActiveUnit::ReleaseTarget, nullptr},
	    {"SwallowScaleTarget", &AActiveUnit::SwallowScaleTarget, nullptr},
	    {"SetDispInjured", &AActiveUnit::SetDispInjured, nullptr},
	    {"SetMusterSteering", &AActiveUnit::SetMusterSteering, nullptr},
	    {"HasMusterTarget", &AActiveUnit::HasMusterTarget, nullptr},
	    {"GetMusterTarget", &AActiveUnit::GetMusterTarget, nullptr},
	    {"ClearMusterTarget", &AActiveUnit::ClearMusterTarget, nullptr},
	    {"FleeMusterTarget", &AActiveUnit::FleeMusterTarget, nullptr},
	    {"InMusterTargetRange", &AActiveUnit::InMusterTargetRange, nullptr},
	    {"IsTargetSmall", &AActiveUnit::IsTargetSmall, nullptr},
	    {"IAmLarge", &AActiveUnit::IAmLarge, nullptr},
	    {"IAmSmall", &AActiveUnit::IAmSmall, nullptr},
	    {"HasTickInfestation", &AActiveUnit::HasTickInfestation, nullptr},
	    {"HasBumbleFoot", &AActiveUnit::HasBumbleFoot, nullptr},
	    {"RemoveTargetFromPerception", &AActiveUnit::RemoveTargetFromPerception, nullptr},
	    {"DeleteAllCommands", &AActiveUnit::DeleteAllCommands, nullptr},
	    {"SetCommandDrive", &AActiveUnit::SetCommandDrive, nullptr},
	    {"SetDeathDrive", &AActiveUnit::SetDeathDrive, nullptr},
	    {"IsTargetOnLeft", &AActiveUnit::IsTargetOnLeft, nullptr},
	    {"IsInFlock", &AActiveUnit::IsInFlock, nullptr},
	    {"CanJoinTargetFlock", &AActiveUnit::CanJoinTargetFlock, nullptr},
	    {"JoinTargetFlock", &AActiveUnit::JoinTargetFlock, nullptr},
	    {"LeaveFlock", &AActiveUnit::LeaveFlock, nullptr},
	    {"IsTargetFlockBetter", &AActiveUnit::IsTargetFlockBetter, nullptr},
	    {"IsAwayFromFlock", &AActiveUnit::IsAwayFromFlock, nullptr},
	    {"SeekTowardsFlock", &AActiveUnit::SeekTowardsFlock, nullptr},
	    {"CanFlock", &AActiveUnit::CanFlock, nullptr},
	    {"SetFlockImpulse", &AActiveUnit::SetFlockImpulse, nullptr},
	    {"GetFlockTarget", &AActiveUnit::GetFlockTarget, nullptr},
	    {"SetFlockTarget", &AActiveUnit::SetFlockTarget, nullptr},
	    {"ClearFlockTarget", &AActiveUnit::ClearFlockTarget, nullptr},
	    {"FlockHasTarget", &AActiveUnit::FlockHasTarget, nullptr},
	    {"SetFlockHungerNeed", &AActiveUnit::SetFlockHungerNeed, nullptr},
	    {"GetFlockHungerNeed", &AActiveUnit::GetFlockHungerNeed, nullptr},
	    {"InitFlockAway", &AActiveUnit::InitFlockAway, nullptr},
	    {"UpdateFlockAway", &AActiveUnit::UpdateFlockAway, nullptr},
	    {"CanAttackTarget", &AActiveUnit::CanAttackTarget, nullptr},
	    {"IsFacingTarget", &AActiveUnit::IsFacingTarget, nullptr},
	    {"IsFacingTargetUnit", &AActiveUnit::IsFacingTargetUnit, nullptr},
	    {"IsFacingTargetsFacing", &AActiveUnit::IsFacingTargetsFacing, nullptr},
	    {"IsFacingOppositeTargetsFacing", &AActiveUnit::IsFacingOppositeTargetsFacing, nullptr},
	    {"SetTargetToSlave", &AActiveUnit::SetTargetToSlave, nullptr},
	    {"SetTargetFSM", &AActiveUnit::SetTargetFSM, nullptr},
	    {"IsTargetFSMRunning", &AActiveUnit::IsTargetFSMRunning, nullptr},
	    {"SetNumPassedParam", &AActiveUnit::SetNumPassedParam, nullptr},
	    {"SetNumPassedParamTarget", &AActiveUnit::SetNumPassedParamTarget, nullptr},
	    {"GetNumPassedParamTarget", &AActiveUnit::GetNumPassedParamTarget, nullptr},
	    {"SetPassedParam", &AActiveUnit::SetPassedParam, nullptr},
	    {"GetPassedParam", &AActiveUnit::GetPassedParam, nullptr},
	    {"GetPassedParamTarget", &AActiveUnit::GetPassedParamTarget, nullptr},
	    {"SetPassedParamTarget", &AActiveUnit::SetPassedParamTarget, nullptr},
	    {"SetPassedParamTargetKnockDir", &AActiveUnit::SetPassedParamTargetKnockDir, nullptr},
	    {"SetRand", &AActiveUnit::SetRand, nullptr},
	    {"GetRand", &AActiveUnit::GetRand, nullptr},
	    {"SendParkEvent", &AActiveUnit::SendParkEvent, nullptr},
	    {"SendParkEventTarget", &AActiveUnit::SendParkEventTarget, nullptr},
	    {"SendEnclosureEvent", &AActiveUnit::SendEnclosureEvent, nullptr},
	    {"SetIconType", &AActiveUnit::SetIconType, nullptr},
	    {"SetRageIcon", &AActiveUnit::SetRageIcon, nullptr},
	    {"SetRampageTime", &AActiveUnit::SetRampageTime, nullptr},
	    {"SetRampageSleepTimer", &AActiveUnit::SetRampageSleepTimer, nullptr},
	    {"GetRampageTime", &AActiveUnit::GetRampageTime, nullptr},
	    {"InitStressHealthDecr", &AActiveUnit::InitStressHealthDecr, nullptr},
	    {"UpdateRampageHealth", &AActiveUnit::UpdateRampageHealth, nullptr},
	    {"SendComataseEvent", &AActiveUnit::SendComataseEvent, nullptr},
	    {"SetDefenseRoar", &AActiveUnit::SetDefenseRoar, nullptr},
	    {"SetDefenseRoarTarget", &AActiveUnit::SetDefenseRoarTarget, nullptr},
	    {"GetDefenseTarget", &AActiveUnit::GetDefenseTarget, nullptr},
	    {"StopAllLoopingSounds", &AActiveUnit::StopAllLoopingSounds, nullptr},
	    {"PlayDistressedSound", &AActiveUnit::PlayDistressedSound, nullptr},
	    {"PlaySound", &AActiveUnit::PlaySound, ASoundManager::FindSampleByEnumName},
	    {"StopLoopingSound", &AActiveUnit::StopLoopingSound, ASoundManager::FindSampleByEnumName},
	};
	AUnitBehaviourMgr& behaviours = *AUnitManager::GetUnitManager()->GetBehaviourManager();
	for (const ScriptFunction& function : s_aFunctions)
	{
		AFnPtrWrapper wrapper;
		wrapper.m_pFunction = function.function;
		behaviours.RegisterBehaviourFn(function.name, wrapper, function.getConstant);
	}
}
