#include "game/ADebrisParticles.h"

#include "game/AAnimParticleLibrary.h"
#include "game/AAnimatableObject.h"
#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimationSystem.h"
#include "game/ALocator.h"
#include "game/AModel.h"
#include "game/AModelRepos.h"
#include "game/AParkManager.h"
#include "game/ASplashParticles.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>
#include <memory>

using Toshi::TMath;
using Toshi::TQuaternion;
using Toshi::TVector3;

namespace
{

constexpr const char* MODELS[ADebrisParticles::NUM_TYPES] = {"Data/Models/wall_s", "Data/Models/wall_m",
                                                             "Data/Models/wall_l"};

// The axis of a bone that is the most upright, as an axis of the piece.
TVector3 FindUp(ALocator& bone)
{
	TVector3 axis;
	bone.GetForwardX(axis);
	float largest = TMath::Abs(axis.y);
	TVector3 up = axis.y > 0.0f ? TVector3::VEC_NEGX : TVector3::VEC_POSX;
	bone.GetForwardY(axis);
	if (largest < TMath::Abs(axis.y))
	{
		largest = TMath::Abs(axis.y);
		up = axis.y > 0.0f ? TVector3::VEC_NEGZ : TVector3::VEC_POSZ;
	}
	bone.GetForwardZ(axis);
	if (largest < TMath::Abs(axis.y))
		up = axis.y > 0.0f ? TVector3::VEC_POSY : TVector3::VEC_NEGY;
	return up;
}

// The model for the bones whose names start with its name, such as "Object04_01"; MESH_NONE if there is none.
AParticleSystem::MESH FindMesh(const char* bone)
{
	for (int mesh = 0; mesh < AParticleSystem::NUM_MESHES; ++mesh)
	{
		const auto type = static_cast<AParticleSystem::MESH>(mesh);
		const Toshi::TCString& name = jpog::GetParticleSystem()->GetMeshName(type);
		if (name.CompareNoCase(bone, name.Length()) == 0)
			return type;
	}
	return AParticleSystem::MESH_NONE;
}

} // namespace

std::vector<ADebrisParticles::WallPiece> ADebrisParticles::s_aWallPieces[NUM_TYPES];

void ADebrisParticles::LoadPieces()
{
	for (int type = 0; type < NUM_TYPES; ++type)
		s_aWallPieces[type] = LoadPieces(MODELS[type]);
}

std::vector<ADebrisParticles::WallPiece> ADebrisParticles::LoadPieces(const char* model)
{
	constexpr std::size_t MAX_PIECES = 100;
	std::vector<WallPiece> pieces;
	AAnimatableObjectCreateData data;
	data.SetModelName(Toshi::TCString(model));
	auto object = std::make_unique<AAnimatableObject>();
	object->Create(data, nullptr);
	object->GetLocatorSet(); // as the original does
	AModelInstanceData* instance = object->GetModelInstance();
	if (instance == nullptr || instance->GetSequence() == nullptr) // the original doesn't check it
		return pieces;
	instance->m_uiFlags |= AModelInstanceData::FLAG_RENDER;
	Toshi::TSkeleton& skeleton = *instance->GetSequence()->GetModelInstance()->GetSkeletonInstance()->GetSkeleton();
	for (int i = 0; i < skeleton.GetBoneCount() && pieces.size() < MAX_PIECES; ++i)
	{
		WallPiece piece;
		piece.eMesh = FindMesh(skeleton.GetBone(i)->GetResourceName().GetName());
		if (piece.eMesh == AParticleSystem::MESH_NONE)
			continue;
		ALocator bone;
		bone.SetLocator(instance, i);
		bone.GetTranslate(piece.vPosition);
		bone.GetQuaternion(piece.qRotation);
		piece.vUp = FindUp(bone);
		piece.qRotation.RotateAroundAxis(TVector3::VEC_POSX, -TMath::HALF_PI);
		pieces.push_back(piece);
	}
	instance->m_uiFlags &= ~static_cast<unsigned int>(AModelInstanceData::FLAG_RENDER);
	const unsigned int id = instance->m_pInstanceNode->m_pModel->m_uiID;
	object.reset();
	jpog::GetRenderInterface()->FlushDyingResources();
	jpog::GetAnimationSystem()->GetModelRepos()->UnloadModel(id);
	return pieces;
}

ADebrisParticles::MESH ADebrisParticles::GetMeshType()
{
	return static_cast<MESH>(3); // although it uses many
}

void ADebrisParticles::SetNumParticles(unsigned int count)
{
	AParticles::SetNumParticles(count);
	m_aPieces.resize(m_uiNumParticles);
}

void ADebrisParticles::SetType(AParticleSystem::DEBRIS type)
{
	constexpr float FRICTION[NUM_TYPES] = {0.4f, 0.5f, 0.7f};
	m_eType = type;
	m_fFriction = type >= 0 && type < NUM_TYPES ? FRICTION[type] : 0.7f;
}

void ADebrisParticles::SetBlast(const TVector3& centre, float radius)
{
	m_bHasBlast = true;
	m_vBlastCentre = centre;
	m_fBlastFactor = radius == 0.0f ? 1.0f : 1.0f / (radius * radius);
}

void ADebrisParticles::Initialize()
{
	constexpr float MIN_SPEED = 14.0f; // as a factor of the velocity
	constexpr float SPEED_RANDOM = 6.0f;
	m_fTime = 0.0f;
	const std::vector<WallPiece>& wall = s_aWallPieces[m_eType];
	SetNumParticles(static_cast<unsigned int>(wall.size()));
	TVector3 side;
	side.CrossProduct(m_vVelocity, TVector3::VEC_NEGY);
	m_vAxisOfZ = side.x < 0.0f ? TVector3::VEC_NEGX : TVector3::VEC_POSX;
	m_vAxisOfX = side.z < 0.0f ? TVector3::VEC_NEGZ : TVector3::VEC_POSZ;
	const auto angle =
	    static_cast<float>(std::atan2(static_cast<double>(m_vDirection.x), static_cast<double>(m_vDirection.z)));

	Toshi::TRandom& random = jpog::GetGameRandom();
	for (std::size_t i = 0; i < m_aPieces.size(); ++i)
	{
		Piece& piece = m_aPieces[i];
		piece.vPosition = wall[i].vPosition;
		piece.vPosition.RotateY(angle);
		piece.vPosition.Add(m_vPosition);
		random.GetFloat(); // for a life, which isn't used
		piece.qRotation = wall[i].qRotation;
		piece.qRotation.RotateAroundAxis(wall[i].vUp, -angle);
		const auto getVelocity = [&](float position, float centre)
		{ return random.GetFloat2() * 0.15f + (position - centre) * 0.125f; };
		piece.vVelocity.x = getVelocity(piece.vPosition.x, m_vPosition.x);
		piece.vVelocity.y = 0.0f;
		piece.vVelocity.z = getVelocity(piece.vPosition.z, m_vPosition.z);
		piece.vVelocity.Add(m_vVelocity);
		float speed = random.GetFloat2() * SPEED_RANDOM + (MIN_SPEED + SPEED_RANDOM);
		if (m_bHasBlast)
			speed *= std::max(1.0f - TVector3::DistanceSq(piece.vPosition, m_vBlastCentre) * m_fBlastFactor, 0.0f);
		piece.vVelocity.Multiply(speed);
	}
}

void ADebrisParticles::Deinitialize()
{
	m_bHasBlast = false;
	m_bHasDust = false;
	m_fAlpha = 1.0f;
	SetNumParticles(0);
}

bool ADebrisParticles::Update(float deltaTime)
{
	constexpr float FADE_START = 7.0f; // in seconds
	constexpr float END = 10.0f;
	constexpr float GRAVITY = 9.8f;
	constexpr float GRAVITY_FACTOR = 2.0f;
	constexpr float ROLL = 0.03f;
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const auto maxX = static_cast<float>(terrain.GetHeightField()->GetFieldSizeX() - 1);
	const auto maxZ = static_cast<float>(terrain.GetHeightField()->GetFieldSizeZ() - 1);
	m_fTime += deltaTime;
	int numOnGround = 0;
	for (Piece& piece : m_aPieces)
	{
		if (piece.vVelocity.x == 0.0f || piece.vVelocity.z == 0.0f)
			continue; // it lies still
		piece.vVelocity.y += GRAVITY * deltaTime * GRAVITY_FACTOR;
		piece.vPosition.x += piece.vVelocity.x * deltaTime;
		piece.vPosition.y += piece.vVelocity.y * deltaTime;
		piece.vPosition.z += piece.vVelocity.z * deltaTime;
		TMath::Clip(piece.vPosition.x, 0.0f, maxX);
		TMath::Clip(piece.vPosition.z, 0.0f, maxZ);
		const float ground = -terrain.GetLODHeight(piece.vPosition.x, piece.vPosition.z);
		if (ground < piece.vPosition.y)
		{
			if (!m_bHasDust && ++numOnGround >= m_uiNumParticles / 2)
			{
				m_bHasDust = true;
				MakeDust();
			}
			HitGround(piece, ground, deltaTime);
		}
		piece.qRotation.RotateAroundAxis(m_vAxisOfZ, piece.vVelocity.z * ROLL);
		piece.qRotation.RotateAroundAxis(m_vAxisOfX, piece.vVelocity.x * ROLL);
	}
	if (m_fTime > END)
		return false;
	if (m_fTime >= FADE_START)
		m_fAlpha = (END - m_fTime) * 0.333333343f;
	return true;
}

void ADebrisParticles::HitGround(Piece& piece, float ground, float deltaTime) const
{
	constexpr float BOUNCE = 0.5f;
	constexpr float MIN_SPEED = 0.65f;
	TVector3& velocity = piece.vVelocity;
	// Quirk `debris-bounce`: the original compares the speed with the height of the ground, so that a piece nearly
	// always bounces.
	if (TMath::Abs(velocity.y - ground) < 0.1f)
	{
		piece.vPosition.y = ground;
	}
	else
	{
		velocity.y = -velocity.y * BOUNCE;
		piece.vPosition.y = velocity.y * deltaTime + ground;
	}
	velocity.x *= 1.0f - m_fFriction;
	velocity.z *= 1.0f - m_fFriction;
	if (TMath::Abs(velocity.x) < MIN_SPEED && TMath::Abs(velocity.z) < MIN_SPEED)
		velocity = TVector3::VEC_ZERO;
	else
		RollDown(piece);
}

// Steep ground makes it faster.
void ADebrisParticles::RollDown(Piece& piece)
{
	constexpr float MIN_SLOPE = 0.6f; // over two metres
	const Toshi::THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	const auto x = static_cast<unsigned int>(TMath::TruncToInt(piece.vPosition.x));
	const auto z = static_cast<unsigned int>(TMath::TruncToInt(piece.vPosition.z));
	if (z + 1 < field.GetFieldSizeZ() && z > 0)
	{
		const float slope = field.GetHeight(x, z + 1) - field.GetHeight(x, z - 1);
		if (TMath::Abs(slope) > MIN_SLOPE)
			piece.vVelocity.z -= slope;
	}
	if (x + 1 < field.GetFieldSizeX() && x > 0)
	{
		const float slope = field.GetHeight(x + 1, z) - field.GetHeight(x - 1, z);
		if (TMath::Abs(slope) > MIN_SLOPE)
			piece.vVelocity.x -= slope;
	}
}

void ADebrisParticles::MakeDust() const
{
	constexpr float HEIGHT = 2.0f;
	AParticleSystem* system = jpog::GetParticleSystem();
	const AAnimParticleLibrary::AAnimParticleSetting* setting =
	    system->GetAnimParticleLibrary()->GetSetting(Toshi::TCString("Large_dirttoss"));
	if (m_aPieces.empty() || setting == nullptr)
		return;
	TVector3 centre(0.0f, 0.0f, 0.0f);
	for (const Piece& piece : m_aPieces)
		centre.Add(piece.vPosition);
	centre.Divide(static_cast<float>(m_uiNumParticles));
	centre.y = -AParkManager::GetTerrain()->GetHeightField()->GetHeight(centre.x, centre.z) - HEIGHT;
	ASplashParticles* dust =
	    system->CreateSplashParticles(centre, TVector3::VEC_NEGY, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	if (dust != nullptr)
		dust->SetSetting(*setting);
}

void ADebrisParticles::Render()
{
	if (!IsBallVisible(m_vPosition, 8.0f))
		return;
	const auto alpha = static_cast<unsigned char>(TMath::TruncToInt(m_fAlpha * 128.0f));
	for (std::size_t i = 0; i < m_aPieces.size(); ++i)
	{
		AAnimatableObject* model = AParticleSystem::GetInstance()->GetAnimatableMesh(s_aWallPieces[m_eType][i].eMesh);
		if (model == nullptr)
			return;
		model->SetTranslateDirect(m_aPieces[i].vPosition);
		model->SetQuatDirect(m_aPieces[i].qRotation);
		model->SetMaterialBlendAlpha(alpha, 0, 0, 0);
	}
}
