#include "game/RainEffect.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/APPMHandler.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/TCameraObject.h"
#include "toshi/render/TMaterial.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TResource.h"
#include "toshi/render/TScene.h"
#include "toshi/render/TSysMesh.h"
#include "toshi/render/TTextureResource.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace Toshi;

namespace jpog
{
namespace
{

constexpr int MAX_GROUPS = 90;
constexpr float MIN_AMOUNT = 0.05f;

constexpr float LOW_CAMERA = -20.0f; // y points down
constexpr float HIGH_CAMERA = -60.0f;
constexpr float NEW_DEPTH = 40.0f; // how far below the top new drops can begin, and those that begin again
constexpr float RECYCLED_DEPTH = 25.0f;
constexpr float LANDED = -3.0f;

// A drop is a strip of two triangles.
struct Vertex
{
	TVector3 position;
	unsigned int colour;
	float u;
	float v;
};
constexpr int DROP_VERTICES = 4;
constexpr int DROP_INDICES = 6;

const ACamera& GetCamera()
{
	return *ACameraManager::GetCameraManager()->GetActiveCamera();
}

unsigned int GetColour(float alpha, float brightness)
{
	const auto getByte = [](float value) { return static_cast<unsigned int>(static_cast<int>(value * 255.0f)); };
	const unsigned int grey = getByte(brightness);
	return getByte(alpha) << 24 | grey << 16 | grey << 8 | grey;
}

// Places outside of the park have the wind of its edge.
float GetWindAt(AWeatherManager& weather, float x, float z)
{
	return weather.GetWindMagAtPos(std::max(x, 0.0f), std::max(z, 0.0f));
}

} // namespace

RainEffect::RainEffect()
{
	TRenderInterface& renderer = *GetRenderInterface();
	auto* shader = static_cast<TSysShader*>(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SHSYS));
	m_pMaterial = shader->CreateMaterial(nullptr);
	m_pMaterial->Create(1);

	APPMHandler picture;
	picture.Load("Data\\Rain.ppm");
	std::vector<unsigned char> pixels = picture.GetPixels();
	for (std::size_t i = 0; i < pixels.size(); i += 4)
		std::swap(pixels[i], pixels[i + 2]); // textures begin with blue
	auto* factory =
	    static_cast<TTextureFactory*>(renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY));
	m_pTexture = factory->CreateTextureFromMemory(pixels.data(), static_cast<unsigned int>(pixels.size()), 32,
	                                              picture.GetWidth(), picture.GetHeight());
	m_pMaterial->SetNumTextures(1);
	m_pMaterial->m_apTextures[0] = m_pTexture;
	m_pMaterial->SetBlendMode(1);

	for (int i = 0; i < MAX_GROUPS; ++i)
	{
		auto group = std::make_unique<Group>();
		group->pMesh = shader->CreateMesh(nullptr);
		if (group->pMesh != nullptr &&
		    !group->pMesh->Create(TSysMesh::FLAG_VERTICES_4 | TSysMesh::FLAG_INDICES_4 | TSysMesh::FLAG_STRIP,
		                          NUM_DROPS * DROP_VERTICES, NUM_DROPS * DROP_INDICES))
		{
			group->pMesh->DestroyResource();
			group->pMesh = nullptr;
		}
		if (group->pMesh != nullptr)
			group->pMesh->SetMaterial(m_pMaterial);
		m_aFree.push_back(std::move(group));
	}
}

RainEffect::~RainEffect()
{
	for (const auto* groups : {&m_aFree, &m_aActive})
		for (const std::unique_ptr<Group>& group : *groups)
			if (group->pMesh != nullptr)
				group->pMesh->DestroyResource();
	if (m_pTexture != nullptr)
		m_pTexture->DestroyResource();
	if (m_pMaterial != nullptr)
		m_pMaterial->DestroyResource();
}

void RainEffect::SetMaxGroups(float count)
{
	m_fMaxGroups = count;
	m_fTimePerGroup = 1.0f / count;
}

RainEffect::Conditions RainEffect::GetConditions(AWeatherManager& weather)
{
	Conditions conditions;
	const float y = GetCamera().GetPosition().y;
	conditions.height = y > LOW_CAMERA ? 0.0f : y < HIGH_CAMERA ? 1.0f : (y - LOW_CAMERA) / (HIGH_CAMERA - LOW_CAMERA);
	conditions.radius = TMath::LERP(30.0f, 40.0f, conditions.height);
	conditions.top = TMath::LERP(-5.0f, -40.0f, conditions.height);
	conditions.wind = weather.GetWindStrengthAsMag();
	conditions.windDirection = weather.GetWindDir();
	return conditions;
}

// `drift` is how far it begins against the wind.
void RainEffect::PlaceDrop(TVector3& drop, const TVector3& centre, const Conditions& conditions, float depth,
                           float drift)
{
	TRandom& random = GetGameRandom();
	drop.x = random.GetFloat2() * conditions.radius + centre.x;
	drop.y = conditions.top - random.GetFloat() * depth;
	drop.z = random.GetFloat2() * conditions.radius + centre.z;
	const float distance = drift * ((1.0f - conditions.height) * 0.5f);
	drop.x -= conditions.windDirection.x * distance;
	drop.z -= conditions.windDirection.z * distance;
}

void RainEffect::PlaceGroup(Group& group, const TVector3& centre, const Conditions& conditions)
{
	for (TVector3& drop : group.aDrops)
		PlaceDrop(drop, centre, conditions, NEW_DEPTH, conditions.wind * conditions.radius);
	TRandom& random = GetGameRandom();
	const float brightness = random.GetFloat() * 0.5f + 0.5f;
	group.uiColour = GetColour(random.GetFloat() * 0.2f + 0.1f, brightness);
}

void RainEffect::Update(float deltaTime, AWeatherManager& weather)
{
	const int maxGroups = static_cast<int>(m_fMaxGroups * m_fAmount);
	const Conditions conditions = GetConditions(weather);
	// Only the groups that are too many begin again: the others make room for new ones.
	int index = 0;
	for (std::size_t i = m_aActive.size(); i-- > 0; ++index)
	{
		if (UpdateGroup(*m_aActive[i], deltaTime, weather, conditions, index >= maxGroups))
			continue;
		m_aFree.push_back(std::move(m_aActive[i]));
		m_aActive.erase(m_aActive.begin() + static_cast<std::ptrdiff_t>(i));
	}
}

bool RainEffect::UpdateGroup(Group& group, float deltaTime, AWeatherManager& weather, const Conditions& conditions,
                             bool isRecycled)
{
	const ACamera& camera = GetCamera();
	TVector3 facing;
	camera.GetFacing(facing);
	// A camera that looks down sees the rain where it looks.
	const TVector3 centre = facing.y > 0.505f ? camera.GetFocalPoint() : camera.GetPosition();
	const float fallen = (0.5f + 0.5f * conditions.height) * (m_fFallSpeed * deltaTime);
	const float drift = conditions.wind * conditions.height * 0.5f + 0.5f;
	bool isDone = true;
	for (TVector3& drop : group.aDrops)
	{
		drop.y += fallen;
		if (!isRecycled)
			isDone = isDone && drop.y >= 0.0f;
		else if (drop.y > LANDED)
			PlaceDrop(drop, centre, conditions, RECYCLED_DEPTH, conditions.radius * drift);
		const float distance = GetWindAt(weather, 10.0f * drop.x, 10.0f * drop.z) * (drift + drift);
		drop.x += conditions.windDirection.x * distance;
		drop.z += conditions.windDirection.z * distance;
	}
	return isRecycled || !isDone;
}

void RainEffect::Render(float deltaTime, AWeatherManager& weather)
{
	if (m_fAmount <= MIN_AMOUNT)
		return;
	m_fTimeToNextGroup -= deltaTime;
	if (m_fTimeToNextGroup < 0.0f)
	{
		// New groups begin halfway between the camera and how far it sees, but not more than 50 away.
		auto* scene =
		    static_cast<TScene*>(GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
		TCameraObject& view = *scene->GetDefaultCamera(TScene::DEFCAMERA_USER);
		const float nearClip = view.GetNear();
		TVector3 centre;
		GetCamera().GetFacing(centre);
		centre.Multiply((std::min(view.GetFar(), 100.0f) - nearClip) * 0.5f + nearClip);
		centre.Add(GetCamera().GetPosition());
		const Conditions conditions = GetConditions(weather);
		const int maxGroups = static_cast<int>(m_fAmount * m_fMaxGroups);
		while (m_fTimeToNextGroup < 0.0f && GetNumGroups() < maxGroups && !m_aFree.empty())
		{
			m_fTimeToNextGroup += m_fTimePerGroup;
			PlaceGroup(*m_aFree.back(), centre, conditions);
			m_aActive.push_back(std::move(m_aFree.back()));
			m_aFree.pop_back();
		}
	}
	for (std::size_t i = m_aActive.size(); i-- > 0;)
		RenderGroup(*m_aActive[i], weather);
}

void RainEffect::RenderGroup(Group& group, AWeatherManager& weather)
{
	TSysMesh::LockBuffer buffer;
	if (group.pMesh == nullptr || !group.pMesh->Lock(&buffer))
		return;
	const ACamera& camera = GetCamera();
	TVector3 facing;
	camera.GetFacing(facing);
	// To the right, and as long as its longest side is 1.
	TVector3 side(-facing.z, 0.0f, facing.x);
	side.Multiply(1.0f / std::max(TMath::Abs(facing.z), TMath::Abs(facing.x)));
	float length = m_fLength;
	if (weather.GetCurrentWeather() == AWeatherManager::WEATHER_LIGHT_RAIN)
	{
		side.Multiply(TMath::LERP(3.0f, 7.0f, -camera.GetPosition().y * (1.0f / 60.0f)));
	}
	else
	{
		side.Multiply(4.0f);
		length += m_fLength;
	}

	auto* vertex = static_cast<Vertex*>(buffer.oVertices.apStreams[0]);
	unsigned short* index = buffer.oIndices.pIndices;
	const TVector3& direction = weather.GetWindDir();
	unsigned short first = 0;
	for (const TVector3& drop : group.aDrops)
	{
		const float lean = GetWindAt(weather, drop.x, drop.z) * 30.0f * weather.GetWindStrengthAsMag();
		const TVector3 end(drop.x + direction.x * lean, drop.y + length, drop.z + direction.z * lean);
		*vertex++ = {drop, group.uiColour, 0.0f, 0.0f};
		*vertex++ = {drop + side, group.uiColour, 1.0f, 0.0f};
		*vertex++ = {end, group.uiColour, 0.0f, 1.0f};
		*vertex++ = {end + side, group.uiColour, 1.0f, 1.0f};
		for (const int corner : {0, 0, 1, 3, 2, 2}) // the doubled corners separate the drops of the strip
			*index++ = static_cast<unsigned short>(first + corner);
		first += DROP_VERTICES;
	}
	group.pMesh->Unlock(NUM_DROPS * DROP_VERTICES, NUM_DROPS * DROP_INDICES);
	group.pMesh->Validate();
	group.pMesh->Render();
}

} // namespace jpog
