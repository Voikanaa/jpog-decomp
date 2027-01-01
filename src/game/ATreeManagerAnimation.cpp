// ATreeManager: the wind, growing, falling, burning and shaking trees.
#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AFireParticles.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/ATreeManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "game/TreeHelpers.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <iterator>

using namespace Toshi;

namespace
{

constexpr int SOUND_TREE_KNOCK = 0x2DC;
constexpr std::size_t MAX_ANIMATIONS = 25;
constexpr std::size_t MAX_BURNING = 20;
constexpr float KNOCK_TIME = 2.0f; // in seconds
constexpr float GROWTH_TIME = 1.5f;

ASimJPTerrain& GetTerrain()
{
	return *AParkManager::GetTerrain();
}

float GetUsualStrength(ATreeManager::TREEANIMATIONTYPE type, float old)
{
	switch (type)
	{
	case ATreeManager::TREEANIMATION_NONE:
		return 0.0f;
	case ATreeManager::TREEANIMATION_GROW:
	case ATreeManager::TREEANIMATION_REMOVE:
		return 1.0f;
	case ATreeManager::TREEANIMATION_UNIT:
		return 0.6f;
	}
	return old;
}

// Of trees that are removed: they get a bit larger before they shrink.
struct RemovalStep
{
	float time; // when it ends
	float firstScale;
	float lastScale;
};
constexpr RemovalStep REMOVAL_STEPS[] = {{0.3f, 1.0f, 1.8f}, {0.45f, 1.8f, 0.5f}, {0.55f, 0.5f, 0.01f}};

// Trees that are just planted bounce.
float GetGrowthScale(const jpog::TreeAnimation& animation)
{
	const float bounce = -TMath::Cos(animation.time * 8.0f);
	return TMath::Gain(0.75f, 1.0f - animation.time * (1.0f / GROWTH_TIME) * animation.strength) * bounce + 1.0f;
}

// Whether one of the trees still swings because something walked past it.
bool IsSwinging(const jpog::TreeAnimation& animation)
{
	return std::ranges::any_of(animation.knockTimes,
	                           [&](float time) { return time >= 0.0f && animation.time - time < KNOCK_TIME; });
}

void StopFires(jpog::BurningTrees& burning)
{
	for (AFireParticles*& fire : burning.fires)
	{
		if (fire != nullptr)
			jpog::GetParticleSystem()->StopParticles(fire);
		fire = nullptr;
	}
}

// The fire starts small, and goes out again in the end.
unsigned int GetNumParticles(AFireParticles& fire, float time)
{
	constexpr float START_TIME = 3.0f;
	constexpr float END_TIME = 14.0f;
	constexpr float LAST_TIME = 20.0f;
	const unsigned int max = fire.GetMaxNumParticles();
	if (time < START_TIME)
		return static_cast<unsigned int>(static_cast<int>(static_cast<float>(max) * (time * (1.0f / START_TIME))));
	if (time > END_TIME)
		return static_cast<unsigned int>(
		    static_cast<int>(static_cast<float>(max) * (1.0f - (time - END_TIME) * (1.0f / (LAST_TIME - END_TIME)))));
	return max;
}

} // namespace

jpog::TreeWind jpog::GetTreeWind(const TVector3& position)
{
	AWeatherManager& weather = *AParkManager::GetWeatherManager();
	constexpr float WIND_SCALE = 0.6f;
	const float strength = weather.GetWindStrengthAsMag() * WIND_SCALE;
	const float here = weather.GetWindMagAtPos(position.x, position.z);
	if (weather.GetCurrentWeather() != AWeatherManager::WEATHER_TORNADO)
		return {TVector3(-weather.GetWindDir().z, weather.GetWindDir().x, 0.0f), strength * here};
	const TVector3 away = position - weather.GetTornadoPos();
	TVector3 axis(away.x, away.z, 0.0f);
	const float distance = axis.Magnitude();
	if (distance > 0.0f)
		axis.Multiply(1.0f / distance);
	return {axis, strength * (here * 0.5f + 0.5f)};
}

TQuaternion jpog::GetLeaningTree(float half, const TVector3& axis, float sway, float strength)
{
	const float halfAngle = sway * strength * 0.5f;
	const float sine = TMath::Sin(halfAngle);
	const float cosine = TMath::Cos(halfAngle);
	const float upright = cosine * half;
	const float leanX = axis.x * sine * half;
	const float leanY = sine * axis.y * half;
	return TQuaternion(upright + leanX, leanY, leanY, upright - leanX);
}

void ATreeManager::QuickRotateQuatAroundPOSZSinCos(TQuaternion& rotation, float sin, float cos)
{
	const TQuaternion old = rotation;
	rotation.x = sin * old.y + old.x * cos;
	rotation.y = old.y * cos - sin * old.x;
	rotation.z = old.z * cos + sin * old.w;
	rotation.w = cos * old.w - sin * old.z;
}

void ATreeManager::QuickRotateQuatAroundPOSZPackedAngle(TQuaternion& rotation, signed char angle)
{
	const int index = (angle >> 1) + NUM_ANGLES / 2;
	QuickRotateQuatAroundPOSZSinCos(rotation, m_afSines[index], m_afSines[index + NUM_ANGLES / 4]);
}

void ATreeManager::QuickRotateQuatAroundPOSZ(TQuaternion& rotation, float angle)
{
	QuickRotateQuatAroundPOSZSinCos(rotation, TMath::Sin(angle * 0.5f), TMath::Cos(angle * 0.5f));
}

bool ATreeManager::OnUpdate(float deltaTime)
{
	UpdateDinos(deltaTime);
	UpdateBurningTrees(deltaTime);
	ApplyGlobalAnimation(deltaTime, TREEGLOBALANIMATION_WIND, 0.6f); // which forgets the trees' directions
	for (auto it = m_oAnimations.begin(); it != m_oAnimations.end();)
		it = jpog::TreeAnimator::Update(*this, *it, deltaTime) ? std::next(it) : m_oAnimations.erase(it);

	for (const unsigned int cell : m_aVisibleCells)
		for (auto tree = m_pTrees[cell].Begin(); tree != m_pTrees[cell].End(); ++tree)
			QuickRotateQuatAroundPOSZPackedAngle(tree->m_oRotation, tree->m_iDirection);
	return true;
}

bool jpog::TreeAnimator::Update(ATreeManager& manager, TreeAnimation& animation, float deltaTime)
{
	animation.time += deltaTime;
	const int left = animation.x * 8;
	const int top = animation.z * 8;
	bool isFinished = true;
	bool isScaled = false;
	float scale = 1.0f;
	switch (animation.type)
	{
	case ATreeManager::TREEANIMATION_GROW:
		isScaled = true;
		isFinished = animation.time >= GROWTH_TIME;
		if (!isFinished)
			scale = GetGrowthScale(animation);
		break;
	case ATreeManager::TREEANIMATION_REMOVE:
	{
		isScaled = true;
		float start = 0.0f;
		for (const RemovalStep& step : REMOVAL_STEPS)
		{
			if (animation.time <= step.time)
			{
				const float share = (animation.time - start) * (1.0f / (step.time - start));
				scale = step.firstScale * animation.strength * (1.0f - share) + step.lastScale * share;
				isFinished = false;
				break;
			}
			start = step.time;
		}
		if (isFinished)
		{
			const auto x = static_cast<unsigned int>(left);
			const auto z = static_cast<unsigned int>(top);
			if (GetTerrain().IsTree(x + 4, z + 4))
				GetTerrain().SetUIFlags(x + 4, z + 4, 0);
			manager.ResetCacheRegion(x - 8, z - 8, x + 8, z + 8, false);
			ASteerManager::GetSteerManager()->UpdatePathfinding(x - 4, z - 4, x + 4, z + 4, false);
		}
		break;
	}
	case ATreeManager::TREEANIMATION_UNIT:
		isFinished = !IsSwinging(animation);
		break;
	default:
		break;
	}

	const int sectionX = animation.x >> 1;
	const int sectionZ = animation.z >> 1;
	const unsigned int index = jpog::GetTreeCellIndex(sectionX, sectionZ);
	const TreeCell& cell = manager.m_aCells[index];
	if (!cell.isFilled || cell.x != sectionX || cell.z != sectionZ)
		return !isFinished;
	if (isFinished)
	{
		scale = 1.0f;
		isScaled = true;
	}

	int number = 0;
	for (auto tree = manager.m_pTrees[index].Begin(); tree != manager.m_pTrees[index].End(); ++tree, ++number)
	{
		if (isScaled)
		{
			// All other animations change the whole section.
			if (animation.type == ATreeManager::TREEANIMATION_REMOVE &&
			    !jpog::IsTreeInCell(tree->m_vPosition, static_cast<float>(left), static_cast<float>(top)))
				continue;
			tree->m_fScale = scale;
		}
		if (animation.type == ATreeManager::TREEANIMATION_UNIT && number < TreeAnimation::MAX_KNOCKS &&
		    Swing(manager, *tree, animation, number))
			isFinished = false;
	}
	return !isFinished;
}

bool jpog::TreeAnimator::Swing(ATreeManager& manager, ATreeManager::ATreeNode& tree, TreeAnimation& animation,
                               int number)
{
	constexpr float AHEAD = 0.6f; // the cosine of the angle
	constexpr float TURN = 2.5f;  // those ahead fall to the side
	constexpr float BIRD_HEIGHT = 12.0f;
	constexpr int BIRD_CHANCE = 50;

	const int type = tree.m_uiType & 0x7F;
	float& knockTime = animation.knockTimes[number];
	if (knockTime < 0.0f)
	{
		TVector3 away = tree.m_vPosition - animation.from;
		away.y = 0.0f;
		const float distanceSq = away.MagnitudeSq();
		const float reach = animation.radius + manager.m_afRadii[type];
		if (distanceSq < reach * reach)
		{
			away.Divide(TMath::Sqrt(distanceSq));
			const float ahead = TVector3::DotProduct(animation.direction, away);
			if (ahead > AHEAD)
			{
				TVector3 up;
				up.CrossProduct(animation.direction, away);
				away.RotateY((ahead - AHEAD) * (up.y > 0.0f ? TURN : -TURN));
			}
			knockTime = animation.time;
			animation.knockAxes[number] = TVector3(-away.z, away.x, 0.0f);
			manager.PlayTreeKnockSound(tree);
			if (!AParkManager::GetParkManager()->IsTimeCritical() && jpog::GetGameRandom().GetInt(BIRD_CHANCE) == 0)
			{
				TVector3 position = tree.m_vPosition;
				position.y -= BIRD_HEIGHT;
				jpog::GetParticleSystem()->CreateBirds(position, TVector3::VEC_POSX,
				                                       jpog::GetGameRandom().GetFloat() * 0.35f + 0.2f,
				                                       AParticleSystem::MESH_BIRD, false);
			}
		}
	}
	if (knockTime < 0.0f || animation.time - knockTime >= KNOCK_TIME)
		return false;
	const float time = animation.time - knockTime;
	const float swing = (1.0f - 1.0f / KNOCK_TIME * time) * TMath::Sin(KNOCK_TIME * time);
	const float angle = animation.strength * manager.m_afSways[type] * swing;
	manager.QuickRotateQuatAroundPOSZ(tree.m_oRotation, angle * 0.8f);
	tree.m_oRotation.RotateAroundAxis(animation.knockAxes[number], angle);
	return true;
}

void ATreeManager::ApplyAnimation(unsigned int x, unsigned int z, TREEANIMATIONTYPE type, float strength,
                                  const TVector3& from, const TVector3& direction, float radius)
{
	const int cellX = static_cast<int>(x >> 3);
	const int cellZ = static_cast<int>(z >> 3);
	for (jpog::TreeAnimation& animation : m_oAnimations)
	{
		if (animation.x != cellX || animation.z != cellZ)
			continue;
		if (animation.type != type)
		{
			if (animation.type == TREEANIMATION_REMOVE)
				continue;
			animation.type = type;
			animation.time = 0.0f;
			animation.radius = radius;
			animation.strength = strength > 0.0f ? strength : GetUsualStrength(type, animation.strength);
		}
		animation.from = from;
		animation.direction = direction;
		return;
	}
	if (m_oAnimations.size() >= MAX_ANIMATIONS)
		return;
	jpog::TreeAnimation& animation = m_oAnimations.emplace_back();
	animation.x = cellX;
	animation.z = cellZ;
	animation.type = type;
	animation.time = 0.0f;
	animation.strength = strength > 0.0f ? strength : GetUsualStrength(type, 0.0f);
	animation.radius = radius;
	animation.from = from;
	animation.direction = direction;
	std::ranges::fill(animation.knockTimes, -1.0f);
}

void ATreeManager::ApplyGlobalAnimation(float, TREEGLOBALANIMATIONTYPE type, float)
{
	constexpr float BUILDING_DISTANCE = 45.0f;
	constexpr unsigned int MAX_BUILDINGS = 20;
	if (type == TREEGLOBALANIMATION_NONE)
		return;
	AWeatherManager& weather = *AParkManager::GetWeatherManager();
	TVector3 axis(-weather.GetWindDir().z, weather.GetWindDir().x, 0.0f);
	for (const unsigned int cell : m_aVisibleCells)
	{
		if (!m_aCells[cell].isFilled)
			continue;
		for (auto tree = m_pTrees[cell].Begin(); tree != m_pTrees[cell].End(); ++tree)
		{
			const jpog::TreeWind wind = jpog::GetTreeWind(tree->m_vPosition);
			axis = wind.axis;
			tree->m_oRotation =
			    jpog::GetLeaningTree(m_oUpright.x, wind.axis, m_afSways[tree->m_uiType & 0x7F], wind.strength);
		}
	}

	// In a tornado, the trees of buildings lean like the last one above.
	constexpr float WIND_SCALE = 0.6f;
	const float strength = weather.GetWindStrengthAsMag() * WIND_SCALE;
	unsigned int count = 0;
	const AProxUnit* units = AUnitManager::GetUnitManager()->VicinityHashCompare(
	    ACameraManager::GetCameraManager()->GetActiveCamera()->GetFocalPoint(), BUILDING_DISTANCE, count, false,
	    MAX_BUILDINGS, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		if (!units[i].m_pUnit->IsBuilding())
			continue;
		auto* building = static_cast<AUnitBuilding*>(units[i].m_pUnit);
		if (!building->GetAnimatableObject()->IsVisible())
			continue;
		TQList<ATreeNode>& trees = building->GetTreeList();
		for (auto tree = trees.Begin(); tree != trees.End(); ++tree)
		{
			tree->m_oRotation =
			    jpog::GetLeaningTree(m_oUpright.x, axis, m_afSways[tree->m_uiType & 0x7F],
			                         strength * weather.GetWindMagAtPos(tree->m_vPosition.x, tree->m_vPosition.z));
			QuickRotateQuatAroundPOSZPackedAngle(tree->m_oRotation, tree->m_iDirection);
		}
	}
}

void ATreeManager::BurnTrees(unsigned int x, unsigned int z)
{
	const int sectionX = static_cast<int>(x >> 4);
	const int sectionZ = static_cast<int>(z >> 4);
	if (m_oBurningTrees.size() >= MAX_BURNING ||
	    std::ranges::any_of(m_oBurningTrees,
	                        [&](const auto& burning) { return burning.x == sectionX && burning.z == sectionZ; }))
		return;
	m_oBurningTrees.push_front({sectionX, sectionZ});
}

void ATreeManager::UpdateBurningTrees(float deltaTime)
{
	constexpr float BURNING_TIME = 20.0f;
	for (auto it = m_oBurningTrees.begin(); it != m_oBurningTrees.end();)
	{
		jpog::BurningTrees& burning = *it;
		burning.time += deltaTime;
		if (burning.time > BURNING_TIME)
		{
			StopFires(burning);
			it = m_oBurningTrees.erase(it);
			continue;
		}
		++it;
		const unsigned int index = jpog::GetTreeCellIndex(burning.x, burning.z);
		if (m_aCells[index].x != burning.x || m_aCells[index].z != burning.z)
			continue;
		if (!m_aCells[index].isFilled)
		{
			StopFires(burning);
			continue;
		}
		auto tree = m_pTrees[index].Begin();
		for (AFireParticles*& fire : burning.fires)
		{
			if (tree == m_pTrees[index].End())
				break;
			if (fire == nullptr)
			{
				TVector3 position = tree->m_vPosition;
				position.y = -GetTerrain().GetHeightField()->GetHeight(position.x, position.z);
				fire = jpog::GetParticleSystem()->CreateFireParticles(position);
			}
			if (fire != nullptr)
				fire->SetNumParticles(GetNumParticles(*fire, burning.time));
			++tree;
		}
	}
}

void ATreeManager::PlayTreeKnockSound(ATreeNode& tree)
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const int channel = sounds.PlaySound3D(SOUND_TREE_KNOCK, tree.m_vPosition, ASoundManager::FLAG_START_PAUSED, 1.0f);
	sounds.SetPitch(channel, jpog::GetGameRandom().GetFloat2() * 0.15f + 1.0f);
	sounds.SetPaused(channel, false);
}

void ATreeManager::UpdateDinos(float deltaTime)
{
	constexpr float INTERVAL = 10.0f;
	constexpr int MAX_UPDATES = 2; // in each frame
	constexpr int RADIUS = 20;

	AUnitManager& units = *AUnitManager::GetUnitManager();
	m_fDinosaurTime -= deltaTime;
	if (m_fDinosaurTime < 0.0f)
	{
		for (AUnit* unit = units.GetUnitList().Begin(); unit != units.GetUnitList().End(); unit = unit->Next())
		{
			if (unit->IsDying() || !unit->IsDinosaur())
				continue;
			auto* dinosaur = static_cast<AUnitDinosaur*>(unit);
			if (dinosaur->IsCarnivore() || dinosaur->IsTreeUpdateQueued())
				continue;
			units.UnitRetrieveByUID(unit->GetUID(), m_oDinosaurs.emplace_back());
			dinosaur->SetTreeUpdateNeeded(true);
		}
		m_fDinosaurTime = INTERVAL;
	}
	for (int i = 0; i < MAX_UPDATES && !m_oDinosaurs.empty(); ++i)
	{
		auto* dinosaur = static_cast<AUnitDinosaur*>(m_oDinosaurs.front()->GetUnit());
		m_oDinosaurs.pop_front();
		if (dinosaur == nullptr)
			continue;
		const TVector3 position = dinosaur->GetSteer().GetPosition();
		dinosaur->SetSurroungTreeMag(
		    GetTreeMagnitude(static_cast<int>(position.x), static_cast<int>(position.z), RADIUS));
		dinosaur->SetTreeUpdateNeeded(false);
	}
}
