#include "game/ALensFlareGroupParticles.h"

#include "game/AAnimationSystem.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AModel.h"
#include "game/AModelRepos.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/render/TSkeleton.h"

#include <algorithm>
#include <cmath>
#include <string>

using Toshi::TVector3;

namespace
{

constexpr unsigned int MAX_LIGHTS = 256;
constexpr unsigned char NO_NUMBER = 0xFF;
constexpr float NEAR_DISTANCE = 140.0f; // see ALensFlareParticles
constexpr float FAR_DISTANCE = 160.0f;
constexpr float FLASHING_SIZE = 0.35f;
constexpr const char* MODELS[ALensFlareGroupParticles::NUM_TYPES] = {"wt1pst",   "wt1crn90", "wt1crs90", "wt2pst",
                                                                     "wt2crn90", "wt2crs90", "wt3pst",   "wt3crn90",
                                                                     "wt3crs90", "lamp",     "anspeak"};

} // namespace

std::vector<ALensFlareParticles::Light> ALensFlareGroupParticles::s_aModelLights[NUM_TYPES];

ALensFlareGroupParticles::ALensFlareGroupParticles() : m_iNumLights(0), m_iFirstFree(0)
{
}

int ALensFlareGroupParticles::FindType(const char* model)
{
	int type = 0;
	while (type < NUM_TYPES && Toshi::TSystem::StringCompareNoCase(model, MODELS[type], -1) != 0)
		++type;
	return type;
}

void ALensFlareGroupParticles::LoadLights()
{
	AAnimationSystem* system = jpog::GetAnimationSystem();
	for (int type = 0; type < NUM_TYPES; ++type)
	{
		s_aModelLights[type].clear();
		AModel* model = system->LoadModel(Toshi::TCString((std::string("Data/Models/") + MODELS[type]).c_str()));
		AInstanceNode* node = system->GetModelRepos()->InstantiateModel(model, nullptr);
		if (node == nullptr)
			continue;
		Toshi::TGFXFileInstanceObject* instance = node->GetInstance();
		Toshi::TMatrix44 transform;
		instance->GetTransformObject()->GetLocalMatrix(transform);
		s_aModelLights[type] = FindLights(*instance->GetGFXFile()->GetModel()->GetSkeleton(), transform);
		// The model lies on its back.
		for (Light& light : s_aModelLights[type])
			light.vPosition = TVector3(light.vPosition.x, -light.vPosition.z, light.vPosition.y);
		system->GetModelRepos()->DeInstantiateModel(node, true);
	}
}

void ALensFlareGroupParticles::SetLight(int type, const TVector3& position)
{
	s_aModelLights[type].resize(1);
	s_aModelLights[type].front().vPosition = position;
}

void ALensFlareGroupParticles::Initialize()
{
	m_fFade = 0.0f;
	SetSize(0.0f, 6.0f);
	SetNumParticles(MAX_LIGHTS);
	m_aNumbers.assign(MAX_LIGHTS, NO_NUMBER);
	m_iNumLights = 0;
	m_iFirstFree = 0;
}

bool ALensFlareGroupParticles::Update(float deltaTime)
{
	ALensFlareParticles::Update(deltaTime);
	return true;
}

signed char ALensFlareGroupParticles::Add(int type, const TVector3& position, float angle)
{
	const std::vector<Light>& lights = s_aModelLights[type];
	if (static_cast<int>(lights.size()) + m_iNumLights >= m_uiNumParticles)
		return -1;
	const auto cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
	const auto sine = static_cast<float>(std::sin(static_cast<double>(angle)));
	unsigned char number = NO_NUMBER; // that of its first light
	std::size_t added = 0;
	int slot = m_iFirstFree;
	for (; slot < m_uiNumParticles && added < lights.size(); ++slot)
	{
		if (m_aNumbers[slot] != NO_NUMBER)
			continue;
		if (number == NO_NUMBER)
			number = static_cast<unsigned char>(slot);
		const TVector3& offset = lights[added].vPosition;
		m_aNumbers[slot] = number;
		m_aLights[slot].eColour = lights[added].eColour;
		m_aLights[slot].vPosition =
		    position + TVector3(offset.x * cosine + offset.z * sine, offset.y, offset.z * cosine - offset.x * sine);
		++m_iNumLights;
		++added;
	}
	m_iFirstFree = slot;
	return static_cast<signed char>(number);
}

void ALensFlareGroupParticles::Remove(int type, signed char number)
{
	const auto first = static_cast<unsigned char>(number);
	if (first == NO_NUMBER)
		return;
	std::size_t left = s_aModelLights[type].size();
	for (int slot = first; slot < m_uiNumParticles && left > 0; ++slot)
	{
		if (m_aNumbers[slot] != first)
			continue;
		m_aNumbers[slot] = NO_NUMBER;
		--m_iNumLights;
		--left;
	}
	m_iFirstFree = std::min(m_iFirstFree, static_cast<int>(first));
}

// Each light has its own distance.
void ALensFlareGroupParticles::Render()
{
	const float size = GetSize(m_fSmallest, m_fLargest, m_fFade);
	if (m_iNumLights == 0 || !(size > 0.0f))
		return;
	s_bHasFlashed = false;
	const TVector3& camera = jpog::GetCameraManager()->GetActiveCamera()->GetPosition();
	constexpr float NEAR_SQ = NEAR_DISTANCE * NEAR_DISTANCE;
	constexpr float FAR_SQ = FAR_DISTANCE * FAR_DISTANCE;
	std::size_t slot = 0;
	DrawPictures(m_iNumLights,
	             [&](int, Vertex* corners)
	             {
		             while (m_aNumbers[slot] == NO_NUMBER)
			             ++slot;
		             const Light& light = m_aLights[slot++];
		             const float distanceSq = TVector3::DistanceSq(light.vPosition, camera);
		             float share = 1.0f;
		             if (!(distanceSq < FAR_SQ))
			             share = 0.0f;
		             else if (distanceSq > NEAR_SQ)
			             share = (FAR_SQ - distanceSq) * (1.0f / (FAR_SQ - NEAR_SQ));
		             SetTexture(corners, FRAMES_1, 0);
		             SetColour(corners, GetLightColour(light.eColour));
		             SetCorners(corners, light.vPosition,
		                        (IsFlashing(light.eColour) ? size * FLASHING_SIZE : size) * share);
	             });
}
