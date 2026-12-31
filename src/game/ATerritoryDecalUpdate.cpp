#include "game/ATerritoryDecalUpdate.h"

#include "game/AUnitTerritory.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/terrain/TTerrainDecal.h"

using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;

const float ATerritoryDecalUpdate::m_cfUpdateFreq = 1.0f;
const float ATerritoryDecalUpdate::m_cfBlendAmount = 0.05f;

ATerritoryDecalUpdate::ATerritoryDecalUpdate()
    : m_fStep(0.0f), m_fAlpha(0.0f), m_fEndAlpha(0.0f), m_fTimeLeft(0.0f), m_pTerritory(nullptr)
{
}

ATerritoryDecalUpdate::ATerritoryDecalUpdate(const ATerritoryDecalUpdate& other) = default;
ATerritoryDecalUpdate& ATerritoryDecalUpdate::operator=(const ATerritoryDecalUpdate& other) = default;
ATerritoryDecalUpdate::~ATerritoryDecalUpdate() = default;

void ATerritoryDecalUpdate::SetUpdateOn(AUnitTerritory& territory, float amount)
{
	m_pTerritory = &territory;
	m_fTimeLeft = m_cfUpdateFreq;
	m_fEndAlpha = amount;
	if (territory.GetDecalsList().Count() > 0)
	{
		// A program without terrain has no decals (jpog::CreateDecal).
		Toshi::TTerrainDecal* decal = territory.GetDecalsList().Begin()->m_pDecal;
		m_fAlpha = decal ? decal->GetAlpha() : 0.0f;
		m_fStep = -m_cfBlendAmount;
	}
	else
	{
		m_fStep = m_cfBlendAmount;
		m_fAlpha = 0.0f;
		CreateDecals();
	}
}

bool ATerritoryDecalUpdate::Update(float time)
{
	const float timeLeft = -time + m_fTimeLeft;
	if (timeLeft >= 0.0f)
	{
		m_fTimeLeft = timeLeft;
		return false;
	}
	m_fTimeLeft = m_cfUpdateFreq;
	const float alpha = m_fAlpha + m_fStep;
	if (m_fStep < 0.0f && alpha < 0.0f)
	{
		m_fAlpha = 0.0f;
		m_fStep = m_cfBlendAmount;
		RemoveDecals();
		CreateDecals();
		return false;
	}
	const bool isDone = m_fStep >= 0.0f && alpha > m_fEndAlpha;
	m_fAlpha = isDone ? m_fEndAlpha : alpha;
	UpdateDecals();
	return isDone;
}

bool ATerritoryDecalUpdate::IsTerritory(const AUnitTerritory& territory)
{
	return m_pTerritory == &territory;
}

bool ATerritoryDecalUpdate::CreateDecals()
{
	constexpr int NUM_DECALS = 5;
	constexpr unsigned int MATERIAL_TERRITORY = 9;
	constexpr float SPREAD = 5.0f;
	constexpr float HALF_SIZE = 6.0f;

	Toshi::TMaterial* material = jpog::GetGameMaterial(MATERIAL_TERRITORY);
	for (int i = 0; i < NUM_DECALS; ++i)
	{
		ATerritoryDecal* decal = new ATerritoryDecal;
		const TVector3& centre = m_pTerritory->GetTerritoryCentre();
		const float randomX = jpog::GetGameRandom().GetFloat2();
		const float randomZ = jpog::GetGameRandom().GetFloat2();
		const float x = static_cast<float>(TMath::FloorToInt(randomX * SPREAD + centre.x));
		const float z = static_cast<float>(TMath::FloorToInt(randomZ * SPREAD + centre.z));
		TVector2 corners[4] = {TVector2(-HALF_SIZE + x, -HALF_SIZE + z), TVector2(HALF_SIZE + x, -HALF_SIZE + z),
		                       TVector2(HALF_SIZE + x, HALF_SIZE + z), TVector2(-HALF_SIZE + x, HALF_SIZE + z)};
		TVector2 uvs[4] = {TVector2(0.0f, 0.0f), TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f), TVector2(0.0f, 1.0f)};
		decal->m_pDecal = jpog::CreateDecal(corners, uvs, material, TVector3(1.0f, 1.0f, 1.0f), i + 4, m_fAlpha);
		m_pTerritory->GetDecalsList().InsertTail(decal);
	}
	return false;
}

void ATerritoryDecalUpdate::UpdateDecals()
{
	Toshi::TNodeList<ATerritoryDecal>& decals = m_pTerritory->GetDecalsList();
	for (ATerritoryDecal* decal = decals.Begin(); decal != decals.End(); decal = decal->Next())
	{
		if (decal->m_pDecal)
			decal->m_pDecal->SetAlpha(m_fAlpha);
	}
}

void ATerritoryDecalUpdate::RemoveDecals()
{
	if (m_pTerritory)
		m_pTerritory->GetDecalsList().DeleteAll();
}
