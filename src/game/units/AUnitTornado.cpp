#include "game/units/AUnitTornado.h"

#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectType.h"
#include "game/AAnimationRef.h"
#include "game/ABloodParticles.h"
#include "game/ALocator.h"
#include "game/AModel.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ARoadIntersection.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASplashParticles.h"
#include "game/ASteer.h"
#include "game/ATornadoParticles.h"
#include "game/ATreeManager.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/AWallManager.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector4.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TQuaternion;
using Toshi::TRandom;
using Toshi::TTransformObject;
using Toshi::TVector3;
using Toshi::TVector4;

namespace
{

constexpr auto HURT_TORNADO = static_cast<AUnit::UnitHurtType>(9); // our name
constexpr float FADE_TIME = 10.0f;
constexpr float SPEED = 10.0f;
constexpr float REACH = 20.0f;
constexpr float MAX_PICKED_UP_SIZE = 10.0f;
constexpr float EDGE = 10.0f; // what lands nearer to the edge of the map has left the park
constexpr float TUMBLE_SPEED = 1.79999995f;

TVector3 GetMapSize()
{
	const Toshi::THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	return {static_cast<float>(field.GetFieldSizeX()), 0.0f, static_cast<float>(field.GetFieldSizeZ())};
}

void KeepOnMap(TVector3& position)
{
	constexpr float BORDER = 5.0f;
	const TVector3 size = GetMapSize();
	if (position.x < BORDER)
		position.x = BORDER;
	else if (position.x > size.x - BORDER)
		position.x = size.x - BORDER;
	if (position.z < BORDER)
		position.z = BORDER;
	else if (position.z > size.z - BORDER)
		position.z = size.z - BORDER;
}

bool IsNearEdge(const TVector3& position)
{
	const TVector3 size = GetMapSize();
	return position.x < EDGE || position.z < EDGE || position.x > size.x - EDGE || position.z > size.z - EDGE;
}

TTransformObject* GetTransform(AAnimatableObject& object) // null without a model; the original crashes
{
	AModelInstanceData* model = jpog::GetModel(object);
	Toshi::TGFXFileInstanceObject* sequence = model ? model->GetSequence() : nullptr;
	return sequence ? sequence->GetTransformObject() : nullptr;
}

void PlayLooped(AVisibleUnit& unit, OBJECT_ANIM_STATES state, TCString name, bool notify)
{
	unit.GetAnimatableObject()->PlayAnimExplicit(
	    state, name, AAnimationRef::DEFAULT_ANIM_WEIGHT, AAnimationRef::DEFAULT_ANIM_SPEED, -1.0f, notify,
	    AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	    AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	    AAnimationRef::DEFAULT_ANIM_END);
}

template <class T> void MoveToHead(T& node, Toshi::TNodeList<T>& from, Toshi::TNodeList<T>& to)
{
	from.Remove(&node);
	to.InsertHead(&node);
}

} // namespace

JPOG_DEFINE_CLASS(AUnitTornado, AActiveUnit)

void AUnitTornado::AUnitNode::Reset()
{
	m_fTime = 0.0f;
	m_fEndTime = 0.0f;
	m_fProgress = 0.0f;
	m_fStartHeight = 0.0f;
	m_vDirection = TVector3::VEC_POSX;
	m_vVelocity = TVector3::VEC_ZERO;
	m_vAcceleration = TVector3::VEC_ZERO;
	m_vAngles = TVector3::VEC_ZERO;
	m_pUnit = nullptr;
	m_fDistance = 0.0f;
	m_fStartDistance = 0.0f;
	m_bHasMovedUp = true;
	m_bHasLanded = false;
	m_fRadius = 10.0f;
	m_fHeight = 10.0f;
	m_fTurnSpeed = 1.0f;
	m_fSpinX = 1.0f;
	m_fSpinZ = 1.0f;
}

AVisibleUnit* AUnitTornado::AUnitNode::GetUnit() const
{
	AUnit* unit = GetUnitFromProxy(m_pUnit);
	return unit && !unit->IsDying() ? static_cast<AVisibleUnit*>(unit) : nullptr;
}

void AUnitTornado::AUnitNode::UpdateInLayer(const TVector3& centre, float time)
{
	AVisibleUnit* unit = GetUnit();
	if (!unit)
	{
		m_fTime = m_fEndTime;
		return;
	}
	m_fTime += time;
	m_fProgress = std::min(m_fProgress + 0.25f * time, 1.0f);
	m_vDirection.RotateY(m_fProgress * (m_fTurnSpeed * time));

	TVector3 offset = m_vDirection * ((m_fStartDistance - m_fRadius) * (1.0f - m_fProgress) + m_fRadius);
	offset.y = 0.0f;
	TVector3 position = centre;
	position.Add(offset);
	const float lift = std::min(m_fTime * 0.1f, 1.0f);
	position.y = (1.0f - lift) * position.y + m_fHeight * lift;
	unit->GetSteerPointer()->SetPosition(position);
	AAnimatableObject& object = *unit->GetAnimatableObject();
	object.SetTranslateDirect(position);

	if (TTransformObject* transform = GetTransform(object))
	{
		TQuaternion rotation = transform->GetQuat();
		rotation.RotateAroundAxis(TVector3::VEC_POSX, m_fSpinX * time);
		rotation.RotateAroundAxis(TVector3::VEC_POSZ, m_fSpinZ * time);
		transform->SetQuat(rotation);
	}

	TVector3 facing = m_vDirection;
	facing.y = 0.0f;
	facing.Normalise();
	unit->GetSteerPointer()->SetFacingDir(facing);
}

void AUnitTornado::AUnitNode::PlayLanding(AVisibleUnit& unit)
{
	if (!unit.IsVisitor() || m_bHasLanded)
		return;
	m_bHasLanded = true;
	AAnimatableObject& object = *unit.GetAnimatableObject();
	object.StopAllUserAnimations(false);
	object.PlayAnimExplicit(OBJECT_ANIM_HIT, "bk", AAnimationRef::DEFAULT_ANIM_WEIGHT, 1.0f, 1.0f, false,
	                        AAnimationRef::DEFAULT_ANIM_PRIORITY, AAnimationRef::DEFAULT_ANIM_BLENDIN_DURATION,
	                        AAnimationRef::DEFAULT_ANIM_BLENDOUT_DURATION, AAnimationRef::DEFAULT_ANIM_START,
	                        AAnimationRef::DEFAULT_ANIM_END);
	object.SetLockLastPose(OBJECT_ANIM_HIT, "bk", true);
}

bool AUnitTornado::AUnitNode::UpdateFling(float time)
{
	constexpr float MAX_ACCELERATION = 10.0f;
	constexpr float MIN_SPEED_SQ = 1.5f;
	AVisibleUnit* unit = GetUnit(); // the original also checks its class
	if (!unit)
		return false;
	if (m_vAcceleration.MagnitudeSq() > MAX_ACCELERATION * MAX_ACCELERATION)
	{
		m_vAcceleration.Normalise();
		m_vAcceleration.Multiply(MAX_ACCELERATION);
	}
	m_fTime += time;
	ASteer& steer = unit->GetSteer();
	TVector3 position = steer.GetPosition();

	// Positive is down.
	const float size = std::max(unit->GetTrait(TRAIT_SIZE), 1.0f);
	m_vAcceleration.y += 9.80000019f * time * (size * 1.65999997f);
	m_vAcceleration.x += time * m_vAcceleration.x * -20.0f;
	m_vAcceleration.z += time * m_vAcceleration.z * -20.0f;
	m_vVelocity.Add(m_vAcceleration * time);
	position.Add(m_vVelocity * time);
	KeepOnMap(position);

	TVector3 ground = position;
	AParkManager::GetTerrain()->SafeGetHeight(ground);
	if (position.y > ground.y)
	{
		unit->SetControl(!IsNearEdge(position));
		m_vAcceleration.y += (position.y - ground.y) * -0.1f;
		position.y = ground.y;
		m_vVelocity.Multiply((10.0f - std::min(0.001f * size * 400.0f, 10.0f)) * 0.1f);
		PlayLanding(*unit);
		if (m_vVelocity.x * m_vVelocity.x + m_vVelocity.z * m_vVelocity.z < MIN_SPEED_SQ)
		{
			if (TTransformObject* transform = GetTransform(*unit->GetAnimatableObject()))
				transform->SetEuler(TVector3::VEC_POSX);
			return false;
		}
	}

	steer.SetPosition(position);
	AAnimatableObject& object = *unit->GetAnimatableObject();
	object.SetTranslateDirect(position);
	TTransformObject* transform = GetTransform(object);
	if (!transform)
		return true;
	jpog::GetModel(object)->m_uiFlags |= AModelInstanceData::FLAG_OWN_TRANSFORM;

	// Tumbles. The directions are used as angles.
	TVector3 facing = steer.GetFacingDir();
	TQuaternion rotation = TQuaternion::IDENTITY;
	rotation.RotateAroundAxis(facing, TUMBLE_SPEED * time);
	object.GetFacingDirect(facing);
	TQuaternion::RotateVector(m_vAngles, rotation, facing);
	m_vAngles.Normalise();
	const float angle = time * TUMBLE_SPEED;
	if (m_vAngles.y < m_vAngles.x && m_vAngles.x > m_vAngles.z)
		m_vAngles.RotateX(angle);
	else if (m_vAngles.y >= m_vAngles.x && m_vAngles.y > m_vAngles.z)
		m_vAngles.RotateY(angle);
	else
		m_vAngles.RotateZ(angle);
	m_vAngles.Normalise();
	transform->SetEuler(m_vAngles);
	transform->SetTranslate(position);
	return true;
}

AUnitTornado::AUnitTornado()
    : m_vDirection(TVector3::VEC_POSZ), m_vOldDirection(TVector3::VEC_POSZ), m_vNewDirection(TVector3::VEC_POSZ),
      m_pSplashSetting(jpog::FindParticleSetting("Large_Splash"))
{
	for (int i = 0; i < NODE_COUNT; ++i)
		m_oFreeNodes.InsertHead(new AUnitNode);
}

AUnitTornado::~AUnitTornado()
{
	if (m_pParticles && !m_pParticles->HasFadedOut())
		jpog::GetParticleSystem()->StopParticles(m_pParticles);
}

int AUnitTornado::GetNumTraits() const
{
	return 0x21;
}

bool AUnitTornado::OnCreate()
{
	AActiveUnit::OnCreate();
	m_fDirectionTime = 0.0f;
	m_pParticles = jpog::GetParticleSystem()->CreateTornadoParticles(this);
	if (m_pParticles)
		m_pParticles->FadeIn(FADE_TIME);

	const auto isTarget = [](const AUnit& unit) { return !unit.IsDying() && unit.IsBuilding(); };
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	int count = 0;
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		count += isTarget(*unit);
	int index = jpog::GetGameRandom().GetInt(count);
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (isTarget(*unit) && index-- == 0)
		{
			m_pTarget = jpog::GetUnitProxy(*unit);
			break;
		}
	}
	m_bWanders = false;
	return true;
}

void AUnitTornado::OnDestroy()
{
	AParkManager::GetParkInfo()->HaveHadTornado();
	AActiveUnit::OnDestroy();
	if (m_pParticles)
		jpog::GetParticleSystem()->StopParticles(m_pParticles);
	m_pParticles = nullptr;
}

void AUnitTornado::HurtUnit(float, UnitHurtType, AUnit*)
{
	if (m_pParticles)
	{
		m_pParticles->FadeOut(FADE_TIME);
		GetAnimatableObject()->StopAllUserAnimations(false);
		m_pParticles = nullptr;
	}
	m_bEnding = true;
	for (NodeList& layer : m_aoLayers)
	{
		while (!layer.IsEmpty())
		{
			AUnitNode& node = *layer.Begin();
			InitUnitForFling(node, false);
			MoveToHead(node, layer, m_oFlungNodes);
		}
	}
}

void AUnitTornado::InitUnitForFling(AUnitNode& node, bool isPushedOut)
{
	node.UpdateInLayer(m_pSteer->GetPosition(), jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta());
	node.m_fTime = 0.0f;
	const TVector3& direction = node.m_vDirection;
	const TVector3 tangent(direction.z, direction.y, -direction.x);
	node.m_vAngles = direction;
	node.m_vVelocity = tangent * (isPushedOut ? 10.0f : 30.0f);
	node.m_vAcceleration = tangent * (isPushedOut ? 1.70000005f : 5.0f);
	node.m_vAcceleration.y = -4.0f;
	if (AUnit* unit = GetUnitFromProxy(node.m_pUnit)) // the original crashes if it is gone
		unit->HurtUnit(DAMAGE_INFINITE, HURT_TORNADO, this);
	AParkManager::GetParkInfo()->HaveHadTornadoFatality();
}

void AUnitTornado::MoveUnitsInLayerUp(unsigned int layer)
{
	AUnitNode& node = *m_aoLayers[layer].Last();
	if (layer == LAYER_COUNT - 1)
	{
		InitUnitForFling(node, true);
		MoveToHead(node, m_aoLayers[layer], m_oFlungNodes);
		return;
	}
	if (m_aoLayers[layer + 1].Count() >= UNITS_PER_LAYER)
		MoveUnitsInLayerUp(layer + 1);
	node.m_bHasMovedUp = true;
	MoveToHead(node, m_aoLayers[layer], m_aoLayers[layer + 1]);
}

void AUnitTornado::PickUpUnit(AVisibleUnit* unit)
{
	if (!unit->IsDying())
		unit->GetSteerPointer()->Command_DisconnectFromRoadNetwork();
	if (m_oFreeNodes.IsEmpty())
	{
		// Throws one away, so that there is room the next time.
		for (int i = LAYER_COUNT - 1; i >= 0; --i)
		{
			if (m_aoLayers[i].IsEmpty())
				continue;
			AUnitNode& node = *m_aoLayers[i].Last();
			InitUnitForFling(node, true);
			MoveToHead(node, m_aoLayers[i], m_oFlungNodes);
			return;
		}
		return;
	}
	if (m_aoLayers[0].Count() >= UNITS_PER_LAYER)
		MoveUnitsInLayerUp(0);

	if (unit->IsActiveUnit())
		static_cast<AActiveUnit*>(unit)->SetDisplayPanic(true);
	unit->SetControl(false);
	unit->SetMovement(false);
	unit->SetHashing(false);
	unit->SetHashExclude(true);
	unit->GetAnimatableObject()->SetUpdateModel(false);
	if (unit->IsActiveUnit())
		PlayLooped(*unit, OBJECT_ANIM_CAP, "wrig", false);
	else if (unit->IsVisitor())
		PlayLooped(*unit, OBJECT_ANIM_CAP, "shke_lp", false);

	AUnitNode& node = *m_oFreeNodes.Begin();
	node.Reset();
	const TVector3 position = unit->GetSteerPointer()->GetPosition();
	node.m_vDirection = position - m_pSteer->GetPosition();
	const float distance = node.m_vDirection.Magnitude();
	node.m_vDirection.Divide(distance);
	node.m_pUnit = jpog::GetUnitProxy(*unit);
	node.m_fDistance = distance;
	node.m_fStartDistance = distance;
	node.m_fStartHeight = position.y;
	node.m_bHasMovedUp = false;
	TRandom random;
	node.m_fEndTime = random.GetFloat() * 4.5f + 9.0f;
	node.m_fRadius = random.GetFloat2() * 1.5f + 4.0f;
	node.m_fHeight = random.GetFloat2() * 4.0f - 24.0f;
	node.m_fTurnSpeed = random.GetFloat2() + 3.0f;
	node.m_fSpinX = random.GetFloat2() * 0.300000012f + 1.0f;
	node.m_fSpinZ = random.GetFloat2() * 0.300000012f + 1.0f;
	MoveToHead(node, m_oFreeNodes, m_aoLayers[0]);
}

void AUnitTornado::CheckForUnitsInRange()
{
	const TVector3 position = m_pSteer->GetPosition();
	const auto x = static_cast<unsigned int>(static_cast<int>(position.x));
	const auto z = static_cast<unsigned int>(static_cast<int>(position.z));
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const unsigned int content = terrain.GetUIFlags(x, z);

	constexpr unsigned int MAX_UNITS = 200;
	unsigned int count;
	const AProxUnit* units =
	    AUnitManager::GetUnitManager()->VicinityHashCompare(position, REACH, count, false, MAX_UNITS, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		if (unit.GetUID() == GetUID() || unit.IsHashExclude() || unit.IsDying())
			continue;
		if (unit.IsVehicle())
		{
			unit.HurtUnit(10.0f, HURT_TORNADO, nullptr);
			continue;
		}
		if (unit.GetCurrentlyInsideBuilding())
			continue;
		// Staff are active units too, so it picks them up twice, as in the original. TODO(#116): check in the game what
		// the second node does.
		if (unit.IsHuman())
			PickUpUnit(static_cast<AVisibleUnit*>(&unit));
		if (unit.IsActiveUnit())
		{
			if (unit.GetTrait(TRAIT_SIZE) <= MAX_PICKED_UP_SIZE)
			{
				PickUpUnit(static_cast<AVisibleUnit*>(&unit));
				continue;
			}
			// Too heavy: nothing is left of it.
			constexpr float DEADLY_DISTANCE = 3.0f;
			TVector3 centre = unit.GetSteerPointer()->GetPosition();
			if ((centre - m_pSteer->GetPosition()).MagnitudeSq() >= DEADLY_DISTANCE * DEADLY_DISTANCE)
				continue;
			centre.y -= unit.GetTrait(TRAIT_CENTER_HEIGHT);
			ABloodParticles* blood = jpog::GetParticleSystem()->CreateBloodParticles(
			    centre, TVector3::VEC_NEGY, 2.0f, 5.0f, unit.GetTrait(TRAIT_RADIUS), 2.0f, 7.0f, 1.0f);
			if (blood)
				blood->SetLifeLostPerSecond(0.4f);
			AUnitManager::GetUnitManager()->DestroyUnit(&unit);
		}
		else if (unit.IsBuilding())
		{
			unit.HurtUnit(100.0f, HURT_TORNADO, this);
		}
	}

	if (content == ASimJPTerrain::s_uiPaleoTree || content == ASimJPTerrain::s_uiModernTree)
	{
		terrain.SetUIFlags(x, z, 0);
		AParkManager::GetTreeManager()->ResetCacheRegion(x - 16, z - 16, x + 16, z + 16, true);
	}
	else if (content == ASimJPTerrain::s_uiRoad)
	{
		ARoadNetwork& roads = *AParkManager::GetRoadNetwork();
		ARoadPoint* point = roads.GetRoadPoint(static_cast<int>(x), static_cast<int>(z));
		if (!point)
			return;
		if (ARoadIntersection* intersection = point->GetRoadIntersection())
		{
			if (intersection->GetNumBuildings() > 0)
				intersection->CheckForDestroyedBuildings();
			if (intersection->GetNumBuildings() != 0)
				return;
		}
		roads.DestroyRoadPoint(Toshi::TVector2(static_cast<float>(x), static_cast<float>(z)));
	}
	else if (content == ASimJPTerrain::s_uiFence)
	{
		constexpr int WALL_RADIUS = 4;
		AWallManager& walls = *AParkManager::GetWallManager();
		if (const AWallUnitNode* wall = walls.GetClosestWall(position, WALL_RADIUS, false, false))
			walls.BreakWallSection(wall->GetPosition(), this);
	}
}

// What these do is part of Imp_UpdateControl in the original. Our names.
struct jpog::TornadoSteps
{
	static void ChooseDirection(AUnitTornado& tornado, const TVector3& position)
	{
		TVector3& direction = tornado.m_vNewDirection;
		float turn = 1.0f;
		AUnit* target = AUnit::GetUnitFromProxy(tornado.m_pTarget);
		if (!tornado.m_bWanders && target)
		{
			constexpr float FAR_AWAY = 200.0f;
			turn = 0.4f;
			direction = target->GetSteerPointer()->GetPosition() - tornado.m_pSteer->GetPosition();
			direction.y = 0.0f;
			const float distance = direction.Magnitude();
			if (distance == 0.0f)
				direction = TVector3::VEC_POSX;
			else
				direction.Divide(distance);
			if (distance < FAR_AWAY)
				turn *= 0.005f * distance;
		}
		else
		{
			tornado.m_bWanders = true;
		}
		direction.RotateY(jpog::GetGameRandom().GetFloat2() * turn);
		tornado.m_vOldDirection = tornado.m_vDirection;
		tornado.m_fTurnProgress = 0.0f;

		// Away from the edges.
		const TVector3 size = GetMapSize();
		const auto turnBack = [](float& part, float place, float length)
		{
			if ((part > 0.0f && place > length * 0.85f) || (part < 0.0f && place < length * 0.15f))
				part = -part;
		};
		turnBack(direction.x, position.x, size.x);
		turnBack(direction.z, position.z, size.z);
	}

	static void Turn(AUnitTornado& tornado, float time)
	{
		if (tornado.m_fTurnProgress >= tornado.m_fTurnTime)
			return;
		tornado.m_fTurnProgress += time;
		if (tornado.m_fTurnProgress >= tornado.m_fTurnTime)
			tornado.m_vDirection = tornado.m_vNewDirection;
		else
			tornado.m_vDirection.Lerp(tornado.m_vOldDirection, tornado.m_vNewDirection,
			                          tornado.m_fTurnProgress / tornado.m_fTurnTime);
		TVector3 facing = tornado.m_vDirection;
		facing.y = 0.0f;
		facing.Normalise();
		tornado.m_pSteer->SetFacingDir(facing);
	}

	static void StartSplash(AUnitTornado& tornado, const TVector3& position)
	{
		const AAnimParticleLibrary::AAnimParticleSetting* setting = tornado.m_pSplashSetting;
		if (!setting) // the original crashes
			return;
		ASplashParticles* splash = jpog::CreateSplash(position, TVector3::VEC_NEGY, *setting, 0.0f);
		tornado.m_pSplash = splash;
		if (!splash)
			return;
		splash->SetSetting(*setting);
		splash->SetMaterial(AParticleSystem::MATERIAL_SPLASH);
		splash->SetOwner(&tornado);
		ALocatorSet* locators = tornado.GetAnimatableObject()->GetLocatorSet();
		if (ALocator* locator = locators ? locators->GetLocator("D_Tornado") : nullptr)
			splash->SetLocator(locator);
		splash->SetLooping(true);
		splash->SetConstant(true);
		splash->SetLifeLostRandom(0.8f);
		splash->SetLifeLostPerSecond(0.268835008f);
		splash->SetEmission(AAnimParticleLibrary::EMIT_LINEAR, 3.71975374f);
		splash->SetStartColour(TVector4(1.0f, 1.0f, 1.0f, 1.0f));
		splash->SetEndColour(TVector4(1.0f, 1.0f, 1.0f, 0.0f));
		splash->SetLocatorDirection(TVector3::VEC_NEGY, true);
		splash->SetSize(1.0f, 5.0f);
		splash->SetNumParticles(60);
	}

	static void StopSplash(AUnitTornado& tornado)
	{
		tornado.m_fWaterTime = 0.0f;
		ASplashParticles* splash = tornado.m_pSplash;
		if (!splash)
			return;
		splash->SetLooping(false);
		splash->SetConstant(false);
		splash->SetEmission(AAnimParticleLibrary::EMIT_AT_ONCE, 0.0f);
		splash->SetNumParticles(static_cast<unsigned int>(splash->GetNumParticles()));
		tornado.m_pSplash = nullptr;
	}

	static void UpdateLayers(AUnitTornado& tornado, const TVector3& position, float time)
	{
		for (AUnitTornado::NodeList& layer : tornado.m_aoLayers)
		{
			for (AUnitTornado::AUnitNode *node = layer.Begin(), *next; node != layer.End(); node = next)
			{
				next = node->Next();
				if (!AUnit::GetUnitFromProxy(node->m_pUnit))
				{
					MoveToHead(*node, layer, tornado.m_oFreeNodes);
				}
				else if (node->m_fTime >= node->m_fEndTime)
				{
					tornado.InitUnitForFling(*node, false);
					MoveToHead(*node, layer, tornado.m_oFlungNodes);
				}
				else
				{
					node->UpdateInLayer(position, time);
				}
			}
		}
	}

	static void UpdateFlung(AUnitTornado& tornado, float time)
	{
		AUnitTornado::NodeList& flung = tornado.m_oFlungNodes;
		for (AUnitTornado::AUnitNode *node = flung.Begin(), *next; node != flung.End(); node = next)
		{
			next = node->Next();
			AVisibleUnit* unit = node->GetUnit();
			if (unit && node->UpdateFling(time))
				continue;
			if (unit)
				Land(tornado, *node, *unit);
			MoveToHead(*node, flung, tornado.m_oFreeNodes);
		}
	}

	static void Land(AUnitTornado& tornado, AUnitTornado::AUnitNode& node, AVisibleUnit& unit)
	{
		TVector3 position = unit.GetSteerPointer()->GetPosition();
		KeepOnMap(position);
		unit.GetSteerPointer()->SetPosition(position);
		unit.HurtUnit(AUnit::DAMAGE_INFINITE, HURT_TORNADO, &tornado);
		if (IsNearEdge(position))
		{
			AParkManager::GetParkInfo()->HaveHadTornadoFatality();
			unit.UnitExitPark();
			node.m_pUnit = nullptr;
		}
		else
		{
			AAnimatableObject& object = *unit.GetAnimatableObject();
			TVector3 direction(0.0f, 0.0f, 0.0f);
			if (AModelInstanceData* model = jpog::GetModel(object))
			{
				direction = model->m_oDirection;
				direction.y = 0.0f;
				direction.Normalise();
				model->m_oDirection = direction;
			}
			object.SetUpdateModel(true);
			unit.SetControl(true);
			unit.SetHashing(true);
			unit.SetHashExclude(true);
			if (unit.IsActiveUnit())
			{
				direction.RotateY(-TMath::HALF_PI);
				object.SetFacingDirect(direction);
			}
			else
			{
				node.PlayLanding(unit);
			}
		}
		if (unit.IsActiveUnit())
			static_cast<AActiveUnit&>(unit).SetDisplayPanic(false);
	}
};

void AUnitTornado::Imp_UpdateControl(float time)
{
	constexpr float TARGET_DISTANCE = 10.0f;
	constexpr float DIRECTION_TIME = 10.0f;
	TVector3 position = m_pSteer->GetPosition();
	m_fDirectionTime += time;
	if (!m_bWanders)
	{
		AUnit* target = GetUnitFromProxy(m_pTarget);
		if (target &&
		    (target->GetSteerPointer()->GetPosition() - position).MagnitudeSq() < TARGET_DISTANCE * TARGET_DISTANCE)
			m_bWanders = true;
	}
	if (m_fDirectionTime > DIRECTION_TIME)
	{
		m_fDirectionTime = 0.0f;
		jpog::TornadoSteps::ChooseDirection(*this, position);
	}
	jpog::TornadoSteps::Turn(*this, time);

	position.Add(m_vDirection * (SPEED * time));
	AParkManager::GetTerrain()->SafeGetHeight(position);
	position.y = std::min(position.y, 0.0f); // not below the water
	const TVector3 size = GetMapSize();
	TMath::Clip(position.x, 0.0f, size.x - 1.0f);
	TMath::Clip(position.z, 0.0f, size.z - 1.0f);
	m_pSteer->SetPosition(position);
	if (!m_bEnding)
		CheckForUnitsInRange();

	const bool isOnWater = position.y >= 0.0f;
	if (isOnWater)
		m_fWaterTime += time;
	if (!isOnWater || m_bEnding || !jpog::IsModelRendered(*GetAnimatableObject()))
		jpog::TornadoSteps::StopSplash(*this);
	else if (!m_pSplash)
		jpog::TornadoSteps::StartSplash(*this, position);

	jpog::TornadoSteps::UpdateLayers(*this, position, time);
	jpog::TornadoSteps::UpdateFlung(*this, time);
	AActiveUnit::Imp_UpdateControl(time);
}

bool AUnitTornado::Imp_UpdateMovement(float time)
{
	AVisibleUnit::Imp_UpdateMovement(time);
	return true;
}

void AUnitTornado::Imp_UpdateAesthetics(float time)
{
	TCString name = "t_loop";
	const OBJECT_ANIM_STATES state = AAnimatableObjectType::FindState(name); // which it cuts off
	PlayLooped(*this, state, name, AAnimationRef::DEFAULT_NOTIFY_MODE);
	AActiveUnit::Imp_UpdateAesthetics(time);
}
