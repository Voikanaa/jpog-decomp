#include "game/AUnitArtifact.h"

#include "game/AAnimParticleLibrary.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimationRef.h"
#include "game/AAnimationStates.h"
#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/ASplashParticles.h"
#include "game/AStationarySteer.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/Ground.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AUnitArtifact, AVisibleUnit)

namespace
{

constexpr float TURN_SPEED_RATIO = 0.08f;
constexpr float CHECK_TIME = 7.0f;
constexpr float GAS_RADIUS = 100.0f;
constexpr unsigned int MAX_UNITS = 500;
constexpr int GAS_SOUND = 0x2CA;
constexpr float GAS_PITCH = 0.5f;

} // namespace

AUnitArtifact::AUnitArtifact() = default;

AUnitArtifact::~AUnitArtifact()
{
	if (m_pGas != nullptr)
		jpog::StopParticles(m_pGas);
}

bool AUnitArtifact::OnCreate()
{
	AVisibleUnit::OnCreate();
	m_oDynamics.Initialise();
	m_oDynamics.SetBounceFactor(AConstants::GetFloatConstant(AConstantTypes::LureBounceFactor));
	m_oDynamics.SetFriction(AConstants::GetFloatConstant(AConstantTypes::LureRollFriction));
	m_oDynamics.SetCollisionRadius(AConstants::GetFloatConstant(AConstantTypes::LureCollisionRadius));
	m_oDynamics.SetRollSpeedToVelocityRatio(TURN_SPEED_RATIO);
	m_oDynamics.SetYawSpeedToVelocityRatio(TURN_SPEED_RATIO);
	m_oDynamics.SetEuler(0.0f, 0.0f);
	m_oDynamics.TumbleEffect_EmitDust(true);
	m_oDynamics.UseIntegration_Euler();
	m_oDynamics.StartTumbleEffect(TVector3(3.0f, 0.0f, 1.0f));
	return true;
}

void AUnitArtifact::InitialiseUnit(const TVector3& position, const TVector3& facing)
{
	AUnit::InitialiseUnit(position, facing);
	m_oDynamics.SetCurrentPosition(position);
}

bool AUnitArtifact::IsSerialiseable()
{
	return true;
}

// Only its movement: not what other units save.
bool AUnitArtifact::Serialise(ASaveData& data)
{
	m_oDynamics.Serialise(data);
	return true;
}

bool AUnitArtifact::Deserialise(ASaveData& data)
{
	m_oDynamics.Deserialise(data);
	return true;
}

TClass& AUnitArtifact::GetSteerClass() const
{
	return AStationarySteer::m_sClass;
}

void AUnitArtifact::Imp_UpdateAesthetics(float time)
{
	AVisibleUnit::Imp_UpdateAesthetics(time);
	m_oDynamics.OnUpdate(time);
	SetPosition(m_oDynamics.CurrentPosition());
	AAnimatableObject& object = *GetAnimatableObject();
	object.SetQuatDirect(m_oDynamics.CurrentOrientation());
	object.SetTranslateDirect(m_oDynamics.CurrentPosition());
	m_fTimeUntilCheck -= time;
}

void AUnitArtifact::SetVelocity(const TVector3& velocity)
{
	m_oDynamics.SetCurrentVelocity(velocity);
}

bool AUnitArtifact::IsAtRest()
{
	return m_oDynamics.IsAtRest();
}

void AUnitArtifact::EmitLureGas()
{
	GetAnimatableObject()->PlayAnimExplicit(
	    OBJECT_ANIM_BLD, TCString("door_up"), AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED,
	    AAnimationRef::DEFAULT_ANIM_LOOP, AAnimationRef::DEFAULT_NOTIFY_MODE, AAnimationRef::DEFAULT_ANIM_PRIORITY,
	    AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION, AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION,
	    AAnimationRef::DEFAULT_ANIM_START, AAnimationRef::DEFAULT_ANIM_END);
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int channel = sounds.PlaySound3D(GAS_SOUND, m_oDynamics.CurrentPosition());
	if (channel != -1)
		sounds.SetPitch(channel, GAS_PITCH);

	const auto* setting = jpog::FindParticleSetting(TCString(IsCarnivoreLure() ? "Lure_Carn" : "Lure_Herb"));
	if (setting == nullptr) // the original crashes
		return;
	m_pGas = jpog::CreateSplash(m_oDynamics.CurrentPosition(), TVector3::VEC_NEGY, *setting, 1.0f);
	if (m_pGas == nullptr)
		return;
	m_pGas->SetMaterial(AParticleSystem::MATERIAL_SMOKE);
	m_pGas->SetNumParticles(setting->m_iNumParticles);
	m_pGas->SetColours(setting->m_vStartColour, setting->m_vEndColour);
	m_pGas->SetLifeLostPerSecond(setting->m_fLifeLostPerSecond);
	m_pGas->SetEmission(setting->m_eEmitSpeed, setting->m_fEmitTime);
	m_pGas->SetForceRandoms(setting->m_fDirectionRandom, setting->m_fForceRandom, setting->m_fWeightRandom);
	m_pGas->SetLifeLostRandom(setting->m_fLifeLostPerSecond); // not the setting's random value
	m_pGas->SetLooping(true);
	m_pGas->SetConstant(true);
}

void AUnitArtifact::RefreshObject()
{
	if (!m_oDynamics.IsAtRest())
		return;
	m_oDynamics.SetCurrentVelocity(TVector3(0.0f, 0.0f, 0.0f));
	TVector3 position = m_oDynamics.CurrentPosition();
	AParkManager::GetTerrain()->SafeGetHeight(position);
	m_oDynamics.SetCurrentPosition(position);
	if (m_pGas != nullptr)
		m_pGas->SetPosition(position);
}

void AUnitArtifact::CheckForNearbyDinos()
{
	if (m_fTimeUntilCheck > 0.0f)
		return;
	m_fTimeUntilCheck = CHECK_TIME;
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    GetSteer().GetPosition(), GAS_RADIUS, count, false, MAX_UNITS, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		if (!units[i].m_pUnit->IsDinosaur())
			continue;
		auto& dinosaur = static_cast<AUnitDinosaur&>(*units[i].m_pUnit);
		if (dinosaur.IsCarnivore() ? IsCarnivoreLure() : IsHerbivoreLure())
			dinosaur.SetIsNearLure(jpog::GetUnitProxy(*this));
	}
}
