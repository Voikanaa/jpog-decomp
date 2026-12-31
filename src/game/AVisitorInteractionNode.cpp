#include "game/AVisitorInteractionNode.h"

#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisitorInterface.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AVisitorInteractionNode, ASteerInteractionNode)
JPOG_DEFINE_CLASS(AVisitorDinoAnimInteractionNode, AVisitorInteractionNode)
JPOG_DEFINE_CLASS(ASingleVisitorAnimInteractionNode, AVisitorInteractionNode)

namespace
{

constexpr float DINOSAUR_RADIUS = 60.0f;
constexpr unsigned int MAX_UNITS = 30;

} // namespace

AVisitorInteractionNode::AVisitorInteractionNode() = default;

AVisitorInteractionNode::AVisitorInteractionNode(const AVisitorInteractionNode& other) = default;

AVisitorInteractionNode::~AVisitorInteractionNode() = default;

bool AVisitorInteractionNode::Initialise(const PProperties* properties)
{
	TPCString animation;
	AUnitFactoryUnitType::GetUnitAttribute(animation, "Animation", properties);
	m_oAnimation.Initialise(animation.GetCString().GetString(0));
	AUnitFactoryUnitType::GetUnitAttribute(m_iMaxInstances, "MaxInstances", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fSpawnPeriod, "SpawnPeriod", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fSpawnChance, "SpawnChance", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fCheckTime, "CheckPeriod", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iLowPopulation, "LowPopulationCount", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iAllowedWeather, "AllowedWeather", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fDesiredSpeed, "DesiredSpeed", properties);
	return true;
}

bool AVisitorInteractionNode::ShouldCreateNewInteraction(ASteer* steer)
{
	if (m_iMaxInstances != 0 && m_iNumInstances >= m_iMaxInstances)
		return false;
	const float time = AParkManager::GetParkTime()->GetTotalParkTime();
	if (m_fSpawnPeriod >= 0.0f && time < m_fSpawnPeriod + m_fLastSpawnTime)
		return false;
	m_fCheckTime = time;
	if (!steer->GetParentUnit().IsVisitor())
		return false;

	const int population = AParkManager::GetParkInfo()->GetVisitorPopulation();
	if (population <= m_iLowPopulation)
		return false;
	const float crowd = population >= 2 * m_iLowPopulation
	                        ? 1.0f
	                        : static_cast<float>(population - m_iLowPopulation) / static_cast<float>(m_iLowPopulation);
	auto& visitor = static_cast<AVisitorInterface&>(steer->GetParentUnit());
	if (steer->GetSteerKinematics() == nullptr || visitor.GetCurrentState() != AVisitorData::VSTATE_NORMAL ||
	    visitor.HasAttachment())
		return false;
	if (m_iAllowedWeather >= 0 &&
	    ((1 << AParkManager::GetWeatherManager()->GetCurrentWeather()) & m_iAllowedWeather) == 0)
		return false;
	return jpog::GetGameRandom().GetFloat() <= crowd * m_fSpawnChance;
}

void AVisitorInteractionNode::HaveCreatedNewInteraction()
{
	++m_iNumInstances;
	m_fLastSpawnTime = AParkManager::GetParkTime()->GetTotalParkTime();
}

void AVisitorInteractionNode::InteractionDestroyed(ASteerInteraction*)
{
	--m_iNumInstances;
}

ASteerInteraction* AVisitorDinoAnimInteractionNode::CheckForNewInteraction(ASteer* steer)
{
	if (!ShouldCreateNewInteraction(steer))
		return nullptr;
	TVector3 position;
	steer->GetPosition(position);
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(position, DINOSAUR_RADIUS, count, true,
	                                                                             MAX_UNITS, false, nullptr);
	const AProxUnit* dinosaur =
	    std::find_if(units, units + count, [](const AProxUnit& unit) { return unit.m_pUnit->IsDinosaur(); });
	if (dinosaur == units + count)
		return nullptr;
	TVector3 direction;
	dinosaur->m_pUnit->GetSteer().GetPosition(direction);
	direction = direction - position;
	direction.Normalise();
	HaveCreatedNewInteraction();
	return new ASingleAnimInteraction(this, steer, m_oAnimation, m_fDesiredSpeed, direction, 0.0f);
}

ASteerInteraction* ASingleVisitorAnimInteractionNode::CheckForNewInteraction(ASteer* steer)
{
	if (!ShouldCreateNewInteraction(steer))
		return nullptr;
	HaveCreatedNewInteraction();
	return new ASingleAnimInteraction(this, steer, m_oAnimation, m_fDesiredSpeed, TVector3::VEC_ZERO, 0.0f);
}
