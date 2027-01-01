#include "game/AAvoidBeaconComponent.h"

#include "game/AAnimatableObject.h"
#include "game/AAvoidanceBeconParticles.h"
#include "game/ABuildingParticles.h"
#include "game/AConstants.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AUnitProxy.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AAvoidBeaconComponent, AUnitComponent, 0x20000)
JPOG_DEFINE_CREATE_FUNCTIONS(AAvoidBeaconComponent)

AAccessorTable AAvoidBeaconComponent::sm_oAccessorTable;
const Toshi::TCString AAvoidBeaconComponent::sm_sAnimationName("radar_lp");
const float AAvoidBeaconComponent::scm_fCacheUpdateDelta = 7.0f;

namespace
{

constexpr float CHECK_TIME = 3.0f;
constexpr float DAMAGED_HEALTH = 0.4f;
constexpr unsigned int MAX_UNITS = 500;
constexpr int UPKEEP = 300;

float GetEmitTime()
{
	return AConstants::GetFloatConstant(AConstantTypes::AvoidanceBeaconEmitTime);
}

float GetRechargeTime()
{
	return AConstants::GetFloatConstant(AConstantTypes::AvoidanceBeaconRechargeTime);
}

} // namespace

void AAvoidBeaconComponent::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	sm_oAccessorTable.AddAccessor(
	    "AvoidResponseState", static_cast<AAccessor::GetMethod>(&AAvoidBeaconComponent::GetResponseState), nullptr,
	    static_cast<AAccessor::CanModifyMethod>(&AAvoidBeaconComponent::CanChangeResponseState),
	    static_cast<AAccessor::SetMethod>(&AAvoidBeaconComponent::ModifyResponseState));
	sm_oAccessorTable.AddAccessor("BeaconPowerLeft",
	                              static_cast<AAccessor::GetMethod>(&AAvoidBeaconComponent::GetPowerLeft), nullptr,
	                              nullptr, nullptr);
}

void AAvoidBeaconComponent::DeinitialiseStatic()
{
}

AAvoidBeaconComponent::AAvoidBeaconComponent() = default;

AAvoidBeaconComponent::~AAvoidBeaconComponent() = default;

void AAvoidBeaconComponent::OnPostCreate()
{
	StopEmitAnimation();
	if (AAvoidanceBeconParticles* particles = FindBeconParticles())
		particles->StopNow();
}

bool AAvoidBeaconComponent::Serialise(ASaveData& data)
{
	data.PutValue("m_eBeaconState", static_cast<int>(m_eBeaconState));
	data.PutValue("m_eEmitState", static_cast<int>(m_eEmitState));
	data.PutValue("m_bInstRecharge", m_bInstRecharge);
	data.PutValue("m_fAvoidCheckTime", m_fAvoidCheckTime);
	data.PutValue("m_fTimer", m_fTimer);
	data.PutValue("m_bAnimationPlaying", m_bAnimationPlaying);
	return true;
}

bool AAvoidBeaconComponent::Deserialise(ASaveData& data)
{
	int state = 0;
	data.GetValue("m_eBeaconState", state);
	m_eBeaconState = static_cast<BeaconResponseState>(state);
	data.GetValue("m_eEmitState", state);
	m_eEmitState = static_cast<BeaconEmitState>(state);
	if (!data.IsASCII() || data.IsLabelValid("m_bInstRecharge"))
		data.GetValue("m_bInstRecharge", m_bInstRecharge);
	data.GetValue("m_fAvoidCheckTime", m_fAvoidCheckTime);
	data.GetValue("m_fTimer", m_fTimer);
	data.GetValue("m_bAnimationPlaying", m_bAnimationPlaying);
	return true;
}

void AAvoidBeaconComponent::PostDeserialiseLink()
{
	if (m_bAnimationPlaying)
		PlayEmitAnimation();
	else
		OnPostCreate();
}

AAccessorTable* AAvoidBeaconComponent::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

AAccessorTable* AAvoidBeaconComponent::StaticGetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AAvoidBeaconComponent::GetResponseState(PPropertyValue& value)
{
	value = IsDamaged() ? static_cast<int>(BEACON_OFF) : static_cast<int>(m_eBeaconState);
}

// Switches it on or off; the value isn't used.
void AAvoidBeaconComponent::ModifyResponseState(const PPropertyValue&)
{
	if (m_eBeaconState == BEACON_ON)
	{
		m_eBeaconState = BEACON_OFF;
		if (m_eEmitState == EMIT_READY)
			StopEmitting();
		return;
	}
	RefreshUnitCache();
	m_eBeaconState = BEACON_ON;
	if (m_eEmitState == EMIT_RECHARGING && IsDinosInRange())
	{
		m_eEmitState = EMIT_READY;
		m_fTimer = GetPowerLevel(EMIT_RECHARGING, m_fTimer);
	}
}

void AAvoidBeaconComponent::CanChangeResponseState(bool& isVisible, bool& isEnabled)
{
	isVisible = !IsDamaged();
	isEnabled = !IsDamaged();
}

void AAvoidBeaconComponent::GetPowerLeft(PPropertyValue& value)
{
	if (m_eEmitState == EMIT_RECHARGING)
		value = 1.0f - 1.0f / GetRechargeTime() * m_fTimer;
	else
		value = 1.0f / GetEmitTime() * m_fTimer;
}

void AAvoidBeaconComponent::GetUpkeepPerMonth(PPropertyValue& value)
{
	value = UPKEEP;
}

void AAvoidBeaconComponent::SetInstantRecharge(bool isInstant)
{
	m_bInstRecharge = isInstant;
}

// Quirk `beacon-repaired`: a repaired beacon is off.
void AAvoidBeaconComponent::SetDamageLevel(float health)
{
	if (health < DAMAGED_HEALTH)
	{
		m_eBeaconState = BEACON_DAMAGED;
		StopEmitAnimation();
	}
	else if (m_eBeaconState == BEACON_DAMAGED)
	{
		m_eBeaconState = BEACON_OFF;
	}
}

bool AAvoidBeaconComponent::IsDamaged() const
{
	return m_eBeaconState == BEACON_DAMAGED;
}

void AAvoidBeaconComponent::Imp_UpdateControl(float time)
{
	AUnit& owner = *GetOwner();
	SetDamageLevel(static_cast<AUnitBuilding&>(owner).GetHealthRatio());
	m_fCacheUpdateTime += time;
	m_fAvoidCheckTime += time;
	if (IsDamaged())
		return;
	if (IsEmitState(EMIT_RECHARGING) && m_fTimer > 0.0f)
		m_fTimer = m_bInstRecharge ? -1.0f : m_fTimer - time;
	if (m_eBeaconState == BEACON_OFF)
		return;
	if (m_fTimer <= 0.0f && IsEmitState(EMIT_RECHARGING))
	{
		m_eEmitState = EMIT_READY;
		m_fTimer = GetEmitTime();
	}
	if (m_bAnimationPlaying)
		m_fTimer -= time;
	if (m_fAvoidCheckTime < CHECK_TIME || IsEmitState(EMIT_RECHARGING))
		return;

	m_fAvoidCheckTime = 0.0f;
	if (m_fTimer <= 0.0f)
	{
		m_eEmitState = EMIT_RECHARGING;
		m_fTimer = GetRechargeTime();
		StopEmitAnimation();
		return;
	}
	if (m_fCacheUpdateTime >= scm_fCacheUpdateDelta)
	{
		m_fCacheUpdateTime = 0.0f;
		RefreshUnitCache();
	}
	if (!IsDinosInRange())
	{
		if (m_bAnimationPlaying)
			StopEmitting();
		return;
	}
	for (const Toshi::TManagedPtr<AUnitProxy>& proxy : m_aDinosaurs)
	{
		auto* dinosaur = static_cast<AUnitDinosaur*>(proxy ? proxy->GetUnit() : nullptr);
		if (dinosaur == nullptr)
			continue;
		TVector3 away = dinosaur->GetSteer().GetPosition() - owner.GetSteer().GetPosition();
		away.Normalise();
		dinosaur->MusterUnit(away, owner, static_cast<AUnitDinosaur::EMUSTERPRIORITY>(1));
	}
	if (!m_bAnimationPlaying)
		PlayEmitAnimation();
	else if (AAvoidanceBeconParticles* particles = FindBeconParticles())
		particles->StartPulsing();
}

void AAvoidBeaconComponent::PlayEmitAnimation()
{
	if (m_eBeaconState == BEACON_OFF)
		return;
	static_cast<AUnitBuilding*>(GetOwner())
	    ->GetAnimatableObject()
	    ->PlayAnim(OBJECT_ANIM_BLD, sm_sAnimationName, true, false);
	m_bAnimationPlaying = true;
	if (AAvoidanceBeconParticles* particles = FindBeconParticles())
		particles->StartPulsing();
}

void AAvoidBeaconComponent::StopEmitAnimation()
{
	static_cast<AUnitBuilding*>(GetOwner())
	    ->GetAnimatableObject()
	    ->StopAnimExplicit(OBJECT_ANIM_BLD, sm_sAnimationName);
	m_bAnimationPlaying = false;
	if (AAvoidanceBeconParticles* particles = FindBeconParticles())
		particles->StopPulsing();
}

void AAvoidBeaconComponent::StopEmitting()
{
	StopEmitAnimation();
	m_eEmitState = EMIT_RECHARGING;
	m_fTimer = GetPowerLevel(EMIT_READY, m_fTimer);
}

// The original doesn't check whether the effects have settings.
AAvoidanceBeconParticles* AAvoidBeaconComponent::FindBeconParticles()
{
	auto& list = static_cast<AUnitBuilding*>(GetOwner())->GetBuildingParticles();
	for (ABuildingParticlesNode* node = list.Begin(); node != list.End(); node = node->Next())
	{
		const ABuildingParticles& particles = node->m_oParticles;
		if (particles.HasSettings() && particles.GetType() == ABuildingParticles::TYPE_BEACON)
			return static_cast<AAvoidanceBeconParticles*>(particles.GetParticles());
	}
	return nullptr;
}

void AAvoidBeaconComponent::RefreshUnitCache()
{
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    GetOwner()->GetSteer().GetPosition(), AConstants::GetFloatConstant(AConstantTypes::AvoidanceBeaconRadius),
	    count, false, MAX_UNITS, false, nullptr);
	m_aDinosaurs.clear();
	for (unsigned int i = 0; i < count; ++i)
		if (units[i].m_pUnit->IsDinosaur() && !units[i].m_pUnit->IsUnitDead())
			m_aDinosaurs.push_back(jpog::GetUnitProxy(*units[i].m_pUnit));
}

// The original always uses its own timer, which is what it is called with.
float AAvoidBeaconComponent::GetPowerLevel(const BeaconEmitState& state, const float& timeLeft)
{
	switch (state)
	{
	case EMIT_READY:
		return (1.0f - 1.0f / GetEmitTime() * timeLeft) * GetRechargeTime();
	case EMIT_RECHARGING:
		return (1.0f - 1.0f / GetRechargeTime() * timeLeft) * GetEmitTime();
	}
	return 0.0f;
}

// Also those that are gone since the last refresh, as in the original.
bool AAvoidBeaconComponent::IsDinosInRange()
{
	return !m_aDinosaurs.empty();
}

const bool& AAvoidBeaconComponent::IsAnimationPlaying()
{
	return m_bAnimationPlaying;
}

bool AAvoidBeaconComponent::IsBeaconState(const BeaconResponseState& state)
{
	return m_eBeaconState == state;
}

bool AAvoidBeaconComponent::IsEmitState(const BeaconEmitState& state)
{
	return m_eEmitState == state;
}
