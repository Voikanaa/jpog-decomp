#include "game/units/Dinosaurs.h"

#include "game/AAnimBreakpoint.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/ACreatureSteer.h"
#include "game/ASoundManager.h"
#include "game/AUnitBehaviour.h"
#include "game/AUnitBehaviourMgr.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

#include <limits>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TRandom;
using Toshi::TVector3;

namespace
{

void AddBreakpoint(AAnimatableObject& object, OBJECT_ANIM_STATES state, const char* animation, int frame,
                   const AParams& data, AAnimFnPtrWrapper::Method method)
{
	constexpr unsigned char BREAKPOINT_GENERIC = 0;
	constexpr float FRAMES_PER_SECOND = 30.0f;

	AAnimFnPtrWrapper callback;
	callback.m_pMethod = method;
	AAnimBreakpoint breakpoint;
	breakpoint.SetBPData(BREAKPOINT_GENERIC, static_cast<float>(frame) / FRAMES_PER_SECOND, data, callback);
	object.AddAnimBreakpoint(state, animation, &breakpoint);
}

void SetFatalityParams(AActiveUnit& unit, const char* state, const char* attack, const char* death, float hitTime,
                       float endTime)
{
	AParams& params = unit.GetBehaviour()->GetPassedParams();
	params.SetParam(3, state);
	params.SetParam(4, attack);
	params.SetParam(5, state);
	params.SetParam(6, death);
	params.SetParam(7, hitTime);
	params.SetParam(8, endTime);
}

} // namespace

namespace jpog
{

void LoadBehaviours(const AUnit& unit, std::span<const BehaviourFile> files)
{
	AUnitBehaviourMgr& behaviours = *AUnitManager::GetUnitManager()->GetBehaviourManager();
	const TCString type(unit.GetTypeInfo()->GetName());
	for (const BehaviourFile& file : files)
	{
		const TCString path = TCString("Data/Units/Win/") + file.file;
		if (file.drive == BehaviourFile::CALLABLE)
			behaviours.LoadBehaviourCallable(path, file.name);
		else
			behaviours.LoadBehaviour(type, path, file.name, file.drive);
	}
}

void DinosaurSpecies::LoadSpeciesBehaviours(EGENERIC_BEHAVIOUR_TYPES type, std::span<const BehaviourFile> files)
{
	LoadGenericBehaviours(type, GetTypeInfo()->GetName());
	LoadBehaviours(*this, files);
	m_pBehaviour = new AUnitBehaviour;
	m_pBehaviour->Create(this);
}

void DinosaurSpecies::AddEatingBreakpoints(const char* prefix, const char* animation, int frame, float size,
                                           bool isBloody)
{
	AAnimatableObject* object = GetAnimatableObject();
	if (!object)
		return;
	AParams data;
	data.SetNumParams(5);
	data.SetParam(0, true); // rips it off
	data.SetParam(1, TCString(prefix) + "st");
	data.SetParam(2, "meatpce");
	data.SetParam(3, size);
	data.SetParam(4, isBloody);
	AddBreakpoint(*object, OBJECT_ANIM_EAT, animation, frame, data, &AVisibleUnit::RipUnitAttach);
	data.SetParam(0, false);
	data.SetParam(1, TCString(prefix) + "swld");
	AddBreakpoint(*object, OBJECT_ANIM_IDLE, "chew_lp", 1, data, &AVisibleUnit::RipUnitAttach);
}

void DinosaurSpecies::PlayHuntAnimation()
{
	GetAnimatableObject()->PlayAnimExplicit(
	    OBJECT_ANIM_SPCL, "gen_lp", AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
	    AAnimationRef::DEFAULT_ANIM_LOOP, AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY,
	    AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION, AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION,
	    AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
}

AUnit* DinosaurSpecies::GetFoe()
{
	return GetUnitFromProxy(m_pTarget);
}

bool DinosaurSpecies::IsFoeOf(const TClass& species)
{
	return GetFoe()->IsDinosaur() && GetFoe()->GetTypeInfo()->GetTClass()->IsA(species);
}

bool DinosaurSpecies::IsFoeOfOwnSpecies()
{
	return GetFoe()->IsDinosaur() && GetFoe()->GetTypeInfo() == GetTypeInfo();
}

void DinosaurSpecies::SetFatality(const Fatality& fatality)
{
	SetFatalityParams(*this, fatality.state, fatality.attack, fatality.death, fatality.hitTime, fatality.endTime);
	SetFatalityParams(static_cast<AActiveUnit&>(*GetFoe()), fatality.state, fatality.targetAttack, fatality.targetDeath,
	                  fatality.hitTime, fatality.endTime);
}

AParam DinosaurSpecies::IsTargetRammable(float maxSize, bool includesVehicles)
{
	AUnit* target = GetTargetedUnit();
	if (!target)
		return false;
	if (includesVehicles && target->IsVehicle())
		return true;
	return target->IsDinosaur() && target->GetTrait(TRAIT_SIZE) <= maxSize;
}

// Acro

JPOG_DEFINE_CLASS(AUnitAcro, AUnitDinosaur)

bool AUnitAcro::OnCreate()
{
	SetFlags(STATE_ENRAGED, true);
	return AUnitDinosaur::OnCreate();
}

AParam AUnitAcro::PlayPreHuntAnim(const AParams&)
{
	PlayHuntAnimation();
	return {};
}

void AUnitAcro::SetAnimBreakpoints()
{
	AddEatingBreakpoints("ac_", "lo_lp", 34, 1.0f, true);
}

void AUnitAcro::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},
	    {"GenFSM/KnockOvr.fsm", "KnockOver"},
	    {"GenFSM/CarnGrab.fsm", "CarnGrab"},
	    {"GenFSM/GrabPpl.fsm", "CarnGrabHuman"},
	    {"GrabOnly.fsm", "GrabOnly"},
	    {"GenFSM/AtkVehcl.fsm", "AttackVehicle"},
	    {"SpnoEat.fsm", "SpinoEat"},
	    {"SpnoHngr.fsm", "SpinoHunger", 5},
	    {"SpnoTrty.fsm", "SpinoTerritory", 10},
	    {"SpnoFlee.fsm", "SpinoFlee", 11},
	    {"SpnoStrs.fsm", "SpinoStress", 16},
	};
	LoadSpeciesBehaviours(GENERIC_CARNIVORE, FILES);
}

// Allo

JPOG_DEFINE_CLASS(AUnitAllo, AUnitDinosaur)

bool AUnitAllo::OnCreate()
{
	SetFlags(STATE_ENRAGED, true);
	return AUnitDinosaur::OnCreate();
}

AParam AUnitAllo::PlayPreHuntAnim(const AParams&)
{
	PlayHuntAnimation();
	return {};
}

void AUnitAllo::SetAnimBreakpoints()
{
	AddEatingBreakpoints("as_", "lo_lp", 55, 1.0f, true);
}

void AUnitAllo::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},           {"GenFSM/KnockOvr.fsm", "KnockOver"},
	    {"GenFSM/CarnGrab.fsm", "CarnGrab"}, {"GenFSM/GrabPpl.fsm", "CarnGrabHuman"},
	    {"GrabOnly.fsm", "GrabOnly"},        {"GenFSM/AtkVehcl.fsm", "AttackVehicle"},
	    {"SpnoEat.fsm", "SpinoEat"},         {"SpnoHngr.fsm", "SpinoHunger", 5},
	    {"SpnoFlee.fsm", "SpinoFlee", 11},   {"SpnoStrs.fsm", "SpinoStress", 16},
	};
	LoadSpeciesBehaviours(GENERIC_CARNIVORE, FILES);
}

// Anky

JPOG_DEFINE_CLASS(AUnitAnky, AUnitDinosaur)

AParam AUnitAnky::SetFatalityAnims(const AParams&)
{
	if (IsFoeOf(AUnitTRex::m_sClass))
		SetFatality({"lcarn", "attk01", "dth01", "anatk01", "andth01", 11.0f, 11.5f});
	return true;
}

AParam AUnitAnky::CanPerformFatality(const AParams&)
{
	return IsFoeOf(AUnitTRex::m_sClass);
}

bool AUnitAnky::OnCreate()
{
	const bool isCreated = AUnitDinosaur::OnCreate();
	if (m_pSteer->IsA(ACreatureSteer::m_sClass))
	{
		// Turns slower while it stands.
		static_cast<ACreatureSteer*>(m_pSteer)->SetNHRMin(m_pSteer->GetTraits().m_fMaxTurnRate * 0.5f);
	}
	return isCreated;
}

void AUnitAnky::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"StegFlee.fsm", "StegFlee", 11},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Brach

JPOG_DEFINE_CLASS(AUnitBrach, AUnitDinosaur)

AParam AUnitBrach::ScaleDeathRadius(const AParams&)
{
	SetRadius(m_pSteer->GetCollisionRadius() * 0.07f);
	return true;
}

AParam AUnitBrach::CanSneeze(const AParams&)
{
	return false;
}

void AUnitBrach::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	    {"BracFlee.fsm", "BrachFlee", 11},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Camara

JPOG_DEFINE_CLASS(AUnitCamara, AUnitDinosaur)

void AUnitCamara::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Carcha

JPOG_DEFINE_CLASS(AUnitCarcha, AUnitDinosaur)

bool AUnitCarcha::OnCreate()
{
	SetFlags(STATE_ENRAGED, true);
	return AUnitDinosaur::OnCreate();
}

void AUnitCarcha::SetAnimBreakpoints()
{
	AddEatingBreakpoints("ca_", "lo_lp", 58, 1.0f, true);
}

void AUnitCarcha::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},
	    {"GenFSM/KnockOvr.fsm", "KnockOver"},
	    {"GenFSM/CarnGrab.fsm", "CarnGrab"},
	    {"GenFSM/GrabPpl.fsm", "CarnGrabHuman"},
	    {"GrabOnly.fsm", "GrabOnly"},
	    {"GenFSM/AtkVehcl.fsm", "AttackVehicle"},
	    {"SpnoEat.fsm", "SpinoEat"},
	    {"SpnoHngr.fsm", "SpinoHunger", 5},
	    {"SpnoFlee.fsm", "SpinoFlee", 11},
	    {"SpnoStrs.fsm", "SpinoStress", 16},
	    {"SpnoTrty.fsm", "SpinoTerritory", 10},
	};
	LoadSpeciesBehaviours(GENERIC_CARNIVORE, FILES);
}

// Cory

JPOG_DEFINE_CLASS(AUnitCory, AUnitDinosaur)

void AUnitCory::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"JoinFlck.fsm", "JoinFlock"},
	    {"ParaFlee.fsm", "ParaFlee", 11},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	    {"EdGraze.fsm", "EdmontGraze", 5},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Dilopho

JPOG_DEFINE_CLASS(AUnitDilopho, AUnitDinosaur)

bool AUnitDilopho::OnCreate()
{
	SetFlags(STATE_GROUP_HUNT, true);
	return AUnitDinosaur::OnCreate();
}

void AUnitDilopho::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"DiloEat.fsm", "DilophoEat"},          {"DiloVis.fsm", "DilophoVis"},
	    {"DiloHngr.fsm", "DilophoHunger", 5},   {"GaliFlck.fsm", "GalliFlock", 20},
	    {"DinoFSM/C_Idle.fsm", "CGenIdle", 1},  {"DinoFSM/C_Slp.fsm", "CGenSleep", 8},
	    {"DinoFSM/C_Sed.fsm", "CGenSedate", 4}, {"DinoFSM/C_Strs.fsm", "CGenStress", 16},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Dryo

JPOG_DEFINE_CLASS(AUnitDryo, AUnitDinosaur)

void AUnitDryo::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"JoinFlck.fsm", "JoinFlock"},
	    {"GaliPlay.fsm", "GalliPlay", 13},
	    {"GaliFlck.fsm", "GalliFlock", 20},
	    {"GaliHngr.fsm", "GalliHunger", 5},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Edmont

JPOG_DEFINE_CLASS(AUnitEdmont, AUnitDinosaur)

void AUnitEdmont::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},        {"EdThrow.fsm", "EdmontThrowOff"},
	    {"JoinFlck.fsm", "JoinFlock"},    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	    {"EdDfnd.fsm", "EdmontFlee", 11}, {"EdGraze.fsm", "EdmontGraze", 5},
	    {"EdPlay.fsm", "EdmontPlay", 13},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Galli

JPOG_DEFINE_CLASS(AUnitGalli, AUnitDinosaur)

void AUnitGalli::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"JoinFlck.fsm", "JoinFlock"},
	    {"GaliPlay.fsm", "GalliPlay", 13},
	    {"GaliFlck.fsm", "GalliFlock", 20},
	    {"GaliHngr.fsm", "GalliHunger", 5},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Homalo

JPOG_DEFINE_CLASS(AUnitHomalo, AUnitDinosaur)

void AUnitHomalo::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},
	    {"TricVhcl.fsm", "TriceraAttackVehicle"},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Kentro

JPOG_DEFINE_CLASS(AUnitKentro, AUnitDinosaur)

void AUnitKentro::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"EdThrow.fsm", "EdmontThrowOff"},
	    {"StegFlee.fsm", "StegFlee", 11},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Ourano

JPOG_DEFINE_CLASS(AUnitOurano, AUnitDinosaur)

void AUnitOurano::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"JoinFlck.fsm", "JoinFlock"},
	    {"ParaFlee.fsm", "ParaFlee", 11},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	    {"EdGraze.fsm", "EdmontGraze", 5},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Pachy

JPOG_DEFINE_CLASS(AUnitPachy, AUnitDinosaur)

bool AUnitPachy::OnCreate()
{
	SetFlags(STATE_TERRITORIAL, true);
	return AUnitDinosaur::OnCreate();
}

AParam AUnitPachy::SetFatalityAnims(const AParams&)
{
	if (IsFoeOfOwnSpecies())
		SetFatality({"lherb", "atk01", "atk02", "atk01", "atk02", 6.8f, 7.3f});
	return true;
}

AParam AUnitPachy::CanPerformFatality(const AParams&)
{
	return IsFoeOfOwnSpecies();
}

AParam AUnitPachy::CanRamTarget(const AParams&)
{
	return IsTargetRammable(6.0f, false);
}

void AUnitPachy::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},
	    {"TricVhcl.fsm", "TriceraAttackVehicle"},
	    {"GenFSM/RamFence.fsm", "RamFence"},
	    {"EdThrow.fsm", "EdmontThrowOff"},
	    {"TricDfnd.fsm", "TriceraFlee", 11},
	    {"PchyTrty.fsm", "PachyTerritory", 10},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Para

JPOG_DEFINE_CLASS(AUnitPara, AUnitDinosaur)

void AUnitPara::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"JoinFlck.fsm", "JoinFlock"},     {"ParaFlee.fsm", "ParaFlee", 11}, {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	    {"EdGraze.fsm", "EdmontGraze", 5}, {"EdPlay.fsm", "EdmontPlay", 13},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Raptor

JPOG_DEFINE_CLASS(AUnitRaptor, AUnitDinosaur)

bool AUnitRaptor::OnCreate()
{
	SetFlags(STATE_ENRAGED | STATE_GROUP_HUNT | STATE_THREAT_SCALE, true);
	return AUnitDinosaur::OnCreate();
}

void AUnitRaptor::SetAnimBreakpoints()
{
	AddEatingBreakpoints("rp_", "md_lp", 30, 0.4f, false);
}

void AUnitRaptor::GenSoundCallback(const AAnimBreakpoint* breakpoint)
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const AParams& data = breakpoint->GetUserData();
	const int sound = data.GetParam(0).GetInt32();
	const int channel = sounds.PlaySound3D(sound, m_pSteer->GetPosition(), 1, 1.0f);
	sounds.SetVolume(channel, data.GetParam(1).GetFloat());
	sounds.SetPitch(channel, GetGameRandom().GetFloat2() * 0.1f + 1.0f);
	sounds.SetPaused(channel, false);
	if (ASoundManager::IsLoopingSample(sound))
		AddLoopSound(channel);
}

bool AUnitRaptor::SetFenceShot(const TVector3& position)
{
	constexpr float FRAMES_PER_SECOND = 30.0f;
	constexpr float LAST_FRAME_MEDIUM = 109.0f; // before it is over the fence
	constexpr float LAST_FRAME_LOW = 84.0f;

	if (m_iAttachState != ATTACH_FENCE_LEAP)
		return false;
	SetFlags(STATE_FENCE_SHOT, true);
	m_vEffectVelocity = position;
	const bool isMedium = IsTargetMedFence(AParams()).GetBool();
	const float time = GetAnimatableObject()->GetAnimTime(OBJECT_ANIM_CLIMB, isMedium ? "jmp_med" : "jmp_low");
	// The side that it falls down on.
	m_vAttachOffset.y = time * FRAMES_PER_SECOND > (isMedium ? LAST_FRAME_MEDIUM : LAST_FRAME_LOW) ? 1.0f : -1.0f;
	return true;
}

void AUnitRaptor::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},           {"RaptHunt.fsm", "RaptorHunt"},
	    {"RaptEat.fsm", "RaptorEat"},        {"RaptVis.fsm", "RaptorVistorAttack"},
	    {"RaptAtk.fsm", "RaptorAttack"},     {"RaptFenc.fsm", "RaptorFence"},
	    {"RaptBld.fsm", "RaptorBuilding"},   {"RaptFlee.fsm", "RaptorFlee", 11},
	    {"RaptHngr.fsm", "RaptorHunger", 5}, {"RaptStrs.fsm", "RaptorStress", 16},
	    {"GaliFlck.fsm", "GalliFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_CARNIVORE, FILES);
}

// Spino

JPOG_DEFINE_CLASS(AUnitSpino, AUnitDinosaur)

bool AUnitSpino::OnCreate()
{
	SetFlags(STATE_TERRITORIAL | STATE_ENRAGED | STATE_TERRITORIAL_DEFENSE, true);
	return AUnitDinosaur::OnCreate();
}

void AUnitSpino::OnAgeChange(EDINOAGECATEGORY from, EDINOAGECATEGORY to)
{
	if (to == AGE_OLD_ADULT)
		SetFlags(STATE_TERRITORIAL, true);
	AUnitDinosaur::OnAgeChange(from, to);
}

AParam AUnitSpino::PlayPreHuntAnim(const AParams&)
{
	PlayHuntAnimation();
	return {};
}

void AUnitSpino::SetAnimBreakpoints()
{
	AddEatingBreakpoints("sp_", "lo_lp", 18, 1.0f, true);
}

AParam AUnitSpino::SetFatalityAnims(const AParams&)
{
	if (IsFoeOf(AUnitTRex::m_sClass))
		SetFatality({"lcarn", "txatk01", "txdth01", "spatk01", "spdth01", 13.8f, 14.376f});
	return true;
}

AParam AUnitSpino::CanPerformFatality(const AParams&)
{
	return IsFoeOf(AUnitTRex::m_sClass);
}

AParam AUnitSpino::CanAmbush(const AParams&)
{
	return true;
}

void AUnitSpino::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},
	    {"GenFSM/KnockOvr.fsm", "KnockOver"},
	    {"GenFSM/CarnGrab.fsm", "CarnGrab"},
	    {"GenFSM/GrabPpl.fsm", "CarnGrabHuman"},
	    {"GenFSM/ChasePpl.fsm", "CarnChaseHuman"},
	    {"GrabOnly.fsm", "GrabOnly"},
	    {"GenFSM/AtkVehcl.fsm", "AttackVehicle"},
	    {"GenFSM/SpecAttk.fsm", "SpecialAttack"},
	    {"SpnAmbsh.fsm", "SpinoAmbush"},
	    {"SpnoEat.fsm", "SpinoEat"},
	    {"SpnoHngr.fsm", "SpinoHunger", 5},
	    {"SpnoTrty.fsm", "SpinoTerritory", 10},
	    {"SpnoStrs.fsm", "SpinoStress", 16},
	    {"SpnoFlee.fsm", "SpinoFlee", 11},
	};
	LoadSpeciesBehaviours(GENERIC_CARNIVORE, FILES);
}

// Steg

JPOG_DEFINE_CLASS(AUnitSteg, AUnitDinosaur)

AParam AUnitSteg::SetFatalityAnims(const AParams&)
{
	if (IsFoeOf(AUnitTRex::m_sClass))
		SetFatality({"lcarn", "statk01", "stdth01", "anatk01", "andth01", 11.0f, 11.65f});
	return true;
}

AParam AUnitSteg::CanPerformFatality(const AParams&)
{
	return IsFoeOf(AUnitTRex::m_sClass);
}

void AUnitSteg::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"EdThrow.fsm", "EdmontThrowOff"},
	    {"StegFlee.fsm", "StegFlee", 11},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Styrac

JPOG_DEFINE_CLASS(AUnitStyrac, AUnitDinosaur)

AParam AUnitStyrac::CanRamTarget(const AParams&)
{
	return IsTargetRammable(6.0f, false);
}

void AUnitStyrac::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},
	    {"TricVhcl.fsm", "TriceraAttackVehicle"},
	    {"JoinFlck.fsm", "JoinFlock"},
	    {"TricDfnd.fsm", "TriceraFlee", 11},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	    {"DinoFSM/H_ThrsW.fsm", "HGenThirstW", 6},
	    {"DinoFSM/H_PlayW.fsm", "HGenPlayW", 13},
	    {"EdGraze.fsm", "EdmontGraze", 5},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// Toro

JPOG_DEFINE_CLASS(AUnitToro, AUnitDinosaur)

AParam AUnitToro::SetFatalityAnims(const AParams&)
{
	if (IsFoeOfOwnSpecies())
		SetFatality({"lherb", "atk01", "atk02", "atk01", "atk02", 10.5f, 11.0f});
	return true;
}

AParam AUnitToro::CanPerformFatality(const AParams&)
{
	return IsFoeOfOwnSpecies();
}

AParam AUnitToro::CanRamTarget(const AParams&)
{
	return IsTargetRammable(8.0f, true);
}

void AUnitToro::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},
	    {"TricVhcl.fsm", "TriceraAttackVehicle"},
	    {"GenFSM/RamFence.fsm", "RamFence"},
	    {"ToroTrty.fsm", "ToroTerritory"},
	    {"TricDfnd.fsm", "TriceraFlee", 11},
	    {"DinoFSM/H_ThrsW.fsm", "HGenThirstW", 6},
	    {"ToroPlay.fsm", "ToroPlay", 13},
	    {"EdGraze.fsm", "EdmontGraze", 5},
	    {"ToroTrty.fsm", "ToroTerritory", 10},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

// TRex

JPOG_DEFINE_CLASS(AUnitTRex, AUnitDinosaur)

bool AUnitTRex::OnCreate()
{
	SetFlags(STATE_TERRITORIAL | STATE_ENRAGED | STATE_TERRITORIAL_DEFENSE, true);
	return AUnitDinosaur::OnCreate();
}

void AUnitTRex::OnAgeChange(EDINOAGECATEGORY from, EDINOAGECATEGORY to)
{
	if (to == AGE_OLD_ADULT)
		SetFlags(STATE_TERRITORIAL, true);
	AUnitDinosaur::OnAgeChange(from, to);
}

void AUnitTRex::SetAnimBreakpoints()
{
	AddEatingBreakpoints("tx_", "lo_lp", 39, 1.0f, true);
	if (!GetAnimatableObject())
		return;
	AParams data;
	data.SetNumParams(2);
	data.SetParam(0, static_cast<int>(OBJECT_ANIM_VHC));
	data.SetParam(1, "destroy");
	AddBreakpoint(*GetAnimatableObject(), OBJECT_ANIM_LCARN, "jpatk01", 171, data,
	              &AVisibleUnit::PlayAnimTargetCallback);
}

AParam AUnitTRex::SetFatalityAnims(const AParams&)
{
	if (IsFoeOf(AUnitSpino::m_sClass))
		SetFatality({"lcarn", "spatk01", "spdth01", "txatk01", "txdth01", 13.8f, 14.376f});
	else if (IsFoeOf(AUnitAnky::m_sClass))
		SetFatality({"lcarn", "anatk01", "andth01", "attk01", "dth01", 11.0f, 11.5f});
	else if (IsFoeOf(AUnitTricera::m_sClass))
		SetFatality({"lcarn", "tratk01", "trdth01", "tratk01", "trdth01", 11.0f, 11.65f});
	else if (IsFoeOf(AUnitSteg::m_sClass))
		SetFatality({"lcarn", "anatk01", "andth01", "statk01", "stdth01", 11.0f, 11.65f});
	return true;
}

AParam AUnitTRex::CanPerformFatality(const AParams&)
{
	constexpr float HITS_TO_DIE = 1.5f; // that a weak dinosaur can take

	if (IsFoeOf(AUnitSpino::m_sClass))
		return true;
	if (!IsFoeOf(AUnitAnky::m_sClass) && !IsFoeOf(AUnitTricera::m_sClass) && !IsFoeOf(AUnitSteg::m_sClass))
		return false;
	AUnit& foe = *GetFoe();
	const bool isFoeWeak = foe.GetVar(VAR_HEALTH) < GetTrait(TRAIT_DAMAGE) * HITS_TO_DIE;
	const bool isWeak = GetVar(VAR_HEALTH) < foe.GetTrait(TRAIT_DAMAGE) * HITS_TO_DIE;
	if (isFoeWeak && isWeak)
		return true;
	return (isFoeWeak || isWeak) && TRandom().GetInt(100) >= 90;
}

void AUnitTRex::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},           {"GenFSM/KnockOvr.fsm", "KnockOver"},
	    {"GenFSM/CarnGrab.fsm", "CarnGrab"}, {"GenFSM/GrabPpl.fsm", "CarnGrabHuman"},
	    {"GrabOnly.fsm", "GrabOnly"},        {"GenFSM/AtkVehcl.fsm", "AttackVehicle"},
	    {"SpnoHngr.fsm", "SpinoHunger", 5},  {"SpnoTrty.fsm", "SpinoTerritory", 10},
	    {"SpnoStrs.fsm", "SpinoStress", 16}, {"SpnoFlee.fsm", "SpinoFlee", 11},
	};
	LoadSpeciesBehaviours(GENERIC_CARNIVORE, FILES);
}

// Tricera

JPOG_DEFINE_CLASS(AUnitTricera, AUnitDinosaur)

bool AUnitTricera::OnCreate()
{
	SetFlags(STATE_ENRAGED, true);
	return AUnitDinosaur::OnCreate();
}

AParam AUnitTricera::SetFatalityAnims(const AParams&)
{
	if (IsFoeOf(AUnitTRex::m_sClass))
		SetFatality({"lcarn", "tratk01", "trdth01", "tratk01", "trdth01", 11.0f, 11.65f});
	return true;
}

AParam AUnitTricera::CanPerformFatality(const AParams&)
{
	return IsFoeOf(AUnitTRex::m_sClass);
}

AParam AUnitTricera::CanRamTarget(const AParams&)
{
	return IsTargetRammable(std::numeric_limits<float>::infinity(), true);
}

void AUnitTricera::OnLoadBehaviour()
{
	static constexpr BehaviourFile FILES[] = {
	    {"GenFSM/Ram.fsm", "Ram"},
	    {"TricVhcl.fsm", "TriceraAttackVehicle"},
	    {"GenFSM/RamFence.fsm", "RamFence"},
	    {"JoinFlck.fsm", "JoinFlock"},
	    {"GenFSM/WalkFlck.fsm", "WalkFlock", 20},
	    {"TricDfnd.fsm", "TriceraFlee", 11},
	    {"DinoFSM/H_ThrsW.fsm", "HGenThirstW", 6},
	    {"DinoFSM/H_PlayW.fsm", "HGenPlayW", 13},
	    {"TricStrs.fsm", "TriceraStress", 16},
	    {"EdGraze.fsm", "EdmontGraze", 5},
	};
	LoadSpeciesBehaviours(GENERIC_HERBIVORE, FILES);
}

} // namespace jpog

// Alberto

JPOG_DEFINE_CLASS(AUnitAlberto, AUnitDinosaur)

AUnitAlberto::AUnitAlberto() = default;
AUnitAlberto::~AUnitAlberto() = default;

bool AUnitAlberto::OnCreate()
{
	SetFlags(STATE_GROUP_HUNT | STATE_NO_CANNIBAL, true);
	return AUnitDinosaur::OnCreate();
}

void AUnitAlberto::SetAnimBreakpoints()
{
	AddEatingBreakpoints("al_", "lo_lp", 36, 0.9f, true);
}

void AUnitAlberto::OnLoadBehaviour()
{
	static constexpr jpog::BehaviourFile FILES[] = {
	    {"CeraEat.fsm", "CeratoEat"},        {"CeraFenc.fsm", "CeratoFence"},    {"DinoFSM/H_Flee.fsm", "HGenFlee", 11},
	    {"CeraHngr.fsm", "CeratoHunger", 5}, {"GaliFlck.fsm", "GalliFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_CARNIVORE, FILES);
}

// Cerato

JPOG_DEFINE_CLASS(AUnitCerato, AUnitDinosaur)

AUnitCerato::AUnitCerato() = default;
AUnitCerato::~AUnitCerato() = default;

bool AUnitCerato::OnCreate()
{
	SetFlags(STATE_GROUP_HUNT, true);
	return AUnitDinosaur::OnCreate();
}

void AUnitCerato::SetAnimBreakpoints()
{
	AddEatingBreakpoints("ce_", "lo_lp", 31, 0.5f, true);
}

void AUnitCerato::OnLoadBehaviour()
{
	static constexpr jpog::BehaviourFile FILES[] = {
	    {"CeraEat.fsm", "CeratoEat"},        {"CeraFenc.fsm", "CeratoFence"},    {"DinoFSM/H_Flee.fsm", "HGenFlee", 11},
	    {"CeraHngr.fsm", "CeratoHunger", 5}, {"GaliFlck.fsm", "GalliFlock", 20},
	};
	LoadSpeciesBehaviours(GENERIC_CARNIVORE, FILES);
}
