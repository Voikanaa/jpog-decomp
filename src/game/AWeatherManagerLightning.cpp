// AWeatherManager: lightning, and what is drawn.
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AParkManager.h"
#include "game/ASky.h"
#include "game/ASoundManager.h"
#include "game/AWeatherManager.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "game/RainEffect.h"
#include "game/StateLink.h"
#include "simjpterrain/ASimJPRiverGeneration.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/render/TTextureResource.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <array>
#include <cmath>

using namespace Toshi;

namespace
{

constexpr int SOUND_THUNDER = 0x2EA;
constexpr float LIGHTNING_TOP = -45.0f; // y points down
constexpr float LIGHTNING_RANGE = 20.0f;
constexpr float HALF_WIDTH = 0.4f; // at the top; it ends in a point

constexpr int NUM_POINTS = 20; // that a mesh has room for
constexpr unsigned short NUM_VERTICES = 2 * NUM_POINTS;
constexpr int TEXTURE_SIZE = 8;

void PlayThunder()
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	const TVector3& position = ACameraManager::GetCameraManager()->GetActiveCamera()->GetPosition();
	const int channel = sounds.PlaySound3D(SOUND_THUNDER, position, ASoundManager::FLAG_START_PAUSED, 1.0f);
	if (channel < 0) // the original doesn't check it
		return;
	sounds.SetPitch(channel, jpog::GetGameRandom().GetFloat2() * 0.15f + 1.0f);
	sounds.SetPaused(channel, false);
}

// How much brighter everything gets: less and less.
TVector3 GetFlash(float timeLeft, float length)
{
	const float flash = timeLeft / length * (jpog::GetGameRandom().GetFloat2() * 0.3f + 0.3f);
	return TVector3(flash, flash, flash);
}

// At least three from the start, to both sides.
float GetBranchOffset()
{
	const float offset = jpog::GetGameRandom().GetFloat2() * 0.5f;
	return (offset < 0.0f ? offset - 0.5f : offset + 0.5f) * 6.0f;
}

} // namespace

void AWeatherManager::CreateLightningAtPos(float x, float z)
{
	PlayThunder();
	m_fLightningTimeLeft = m_fLightningLength;
	m_fLightningX = x;
	m_fLightningZ = z;
}

void AWeatherManager::CreateThunderFlash()
{
	PlayThunder();
	m_fThunderTimeLeft = m_fThunderLength;
}

void AWeatherManager::UpdateLightning(float deltaTime)
{
	m_fLightningTimeLeft -= deltaTime;
	if (m_fLightningTimeLeft > 0.0f)
	{
		TVector3 ambient = GetFlash(m_fLightningTimeLeft, m_fLightningLength);
		ambient.Add(m_vEndAmbient);
		if (ambient.x > 1.0f)
			ambient = TVector3(1.0f, 1.0f, 1.0f);
		ambient.Clip(0.0f, 1.0f);
		SetLightColour(ambient, m_vEndLight);
	}
	UpdateThunderFlash(deltaTime);
}

void AWeatherManager::UpdateThunderFlash(float deltaTime)
{
	m_fThunderTimeLeft -= deltaTime;
	if (m_fThunderTimeLeft <= 0.0f)
		return;
	TVector3 ambient = GetFlash(m_fThunderTimeLeft, m_fThunderLength);
	ambient.Add(m_vEndAmbient);
	ambient.Clip(0.0f, 1.0f);
	SetLightColour(ambient, m_vEndLight);
}

void AWeatherManager::Render(TPlane& planes, TTerrainSection*)
{
	const float deltaTime = jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	if (!m_bAestheticsPaused)
	{
		m_pRain->Update(deltaTime, *this);
		if (IsActive())
			RenderLightning(planes);
	}
	m_pRain->Render(deltaTime, *this);
}

void AWeatherManager::RenderSky()
{
	m_pSky->Render();
}

void AWeatherManager::RenderLightning(TPlane& planes)
{
	if (m_fLightningTimeLeft > 0.0f)
		RenderLightning(planes, m_fLightningX, m_fLightningZ);
}

// It looks different in every frame. Close to the camera it begins further away, so the top can't be seen.
void AWeatherManager::RenderLightning(TPlane&, float x, float z)
{
	const THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	float top = LIGHTNING_TOP;
	if (!m_bAestheticsPaused)
	{
		const ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
		const TVector3& eye = camera.GetPosition();
		const float height = 0.3f * camera.GetDistance() + eye.y;
		const float slope = static_cast<float>(std::tan(static_cast<double>(TMath::PI * (1.0f / 3.0f))));
		const float distance = slope * height + slope * 5.0f;
		TVector3 offset(eye.x - x, 0.0f, eye.z - z);
		if (offset.MagnitudeSq() < distance * distance)
		{
			offset.Normalise();
			offset.Multiply(distance + 2.0f);
			x += offset.x;
			z += offset.z;
			top = height - 1.0f;
		}
		m_pLightningPoints->Calc(5.0f, x, z, x, z, x - LIGHTNING_RANGE, z - LIGHTNING_RANGE, x + LIGHTNING_RANGE,
		                         z + LIGHTNING_RANGE);

		// A branch begins near a quarter of the way.
		const int count = m_pLightningPoints->GetNoOfPoints();
		const int first = jpog::GetGameRandom().GetInt((count >> 2) - (count >> 4), (count >> 2) + (count >> 4));
		float branchX = 0.0f;
		float branchZ = 0.0f;
		m_pLightningPoints->GetPoint(first, branchX, branchZ);
		const float endX = branchX + GetBranchOffset();
		const float endZ = branchZ + GetBranchOffset();
		m_pBranchPoints->Calc(1.0f, branchX, branchZ, endX, endZ, x - LIGHTNING_RANGE, z - LIGHTNING_RANGE,
		                      x + LIGHTNING_RANGE, z + LIGHTNING_RANGE);
		TMath::Clip(x, 0.0f, static_cast<float>(field.GetFieldSizeX() - 1));
		TMath::Clip(z, 0.0f, static_cast<float>(field.GetFieldSizeZ() - 1));
		const float step = (-top - field.GetHeight(x, z)) / static_cast<float>(count);
		m_fBranchTop = top + step * static_cast<float>(first);
		m_fBranchBottom = m_fBranchTop + 10.0f;
	}
	CreateStripFromPoints(top, -field.GetHeight(x, z), m_pLightningMesh, m_pLightningPoints.get());
	CreateStripFromPoints(m_fBranchTop, m_fBranchBottom, m_pBranchMesh, m_pBranchPoints.get());
}

TSysMesh* AWeatherManager::CreateTriMeshStrip()
{
	TRenderInterface& renderer = *jpog::GetRenderInterface();
	auto* shader = static_cast<TSysShader*>(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS));
	if (m_pLightningMaterial == nullptr)
	{
		m_pLightningMaterial = shader->CreateMaterial(nullptr);
		m_pLightningMaterial->Create(3);
		// Almost white, and transparent at both sides.
		std::array<unsigned short, TEXTURE_SIZE * TEXTURE_SIZE> pixels;
		for (int i = 0; i < TEXTURE_SIZE * TEXTURE_SIZE; ++i)
		{
			const int x = i % TEXTURE_SIZE;
			pixels[static_cast<std::size_t>(i)] = x == 0 || x == TEXTURE_SIZE - 1 ? 0x7FD7 : 0xFFD7;
		}
		auto* factory =
		    static_cast<TTextureFactory*>(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY));
		m_pLightningTexture =
		    factory->CreateTextureFromMemory(pixels.data(), sizeof(pixels), 8, TEXTURE_SIZE, TEXTURE_SIZE);
		m_pLightningMaterial->SetNumTextures(1);
		m_pLightningMaterial->m_apTextures[0] = m_pLightningTexture;
		m_pLightningMaterial->SetBlendMode(3);
	}
	TSysMesh* mesh = shader->CreateMesh(nullptr);
	if (mesh == nullptr)
		return nullptr;
	if (!mesh->Create(TSysMesh::FLAG_VERTICES_4 | TSysMesh::FLAG_INDICES_4 | TSysMesh::FLAG_STRIP, NUM_VERTICES,
	                  NUM_VERTICES))
	{
		mesh->DestroyResource();
		return nullptr;
	}
	mesh->SetMaterial(m_pLightningMaterial);
	return mesh;
}

void AWeatherManager::CreateStripFromPoints(float top, float bottom, TSysMesh* mesh, ASimJPRiverGeneration* points)
{
	struct Vertex
	{
		TVector3 position;
		unsigned int colour;
		float u;
		float v;
	};

	const int count = points->GetNoOfPoints();
	const float step = (bottom - top) / static_cast<float>(count);
	const float inverseCount = 1.0f / static_cast<float>(count);
	float y = top;
	// Each mesh begins with the last point of the one before it.
	for (int start = 0; start < count; start += NUM_POINTS - 1)
	{
		const int end = std::min(start + NUM_POINTS, count - 1);
		TSysMesh::LockBuffer buffer;
		if (start >= end || mesh == nullptr || !mesh->Lock(&buffer)) // the original draws empty ones too
			continue;
		TVector3 forward;
		TQuaternion::RotateVector(forward, ACameraManager::GetCameraManager()->GetActiveCamera()->GetOrientation(),
		                          TQuaternion::VEC3_ZERO_ROTATION);
		TVector3 right(-forward.z, 0.0f, forward.x);
		right.Normalise();
		const auto numVertices = static_cast<unsigned short>(2 * (end - start));
		for (unsigned short i = 0; i < numVertices; ++i)
			buffer.oIndices.pIndices[i] = i;
		auto* vertex = static_cast<Vertex*>(buffer.oVertices.apStreams[0]);
		for (int i = start; i < end; ++i)
		{
			const float share = static_cast<float>(count - i) * inverseCount;
			float x = 0.0f;
			float z = 0.0f;
			points->GetPoint(i, x, z);
			const TVector3 side = right * (HALF_WIDTH * share);
			*vertex++ = {TVector3(x - side.x, y, z - side.z), 0xFFFFFFFF, 0.0f, share};
			*vertex++ = {TVector3(x + side.x, y, z + side.z), 0xFFFFFFFF, 1.0f, share};
			y += step;
		}
		y -= step;
		mesh->Unlock(numVertices, numVertices);
		mesh->Validate();
		mesh->Render();
	}
}
