#include "game/AUnitTerritory.h"

#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/AUnitManager.h"
#include "game/AUnitNNPerception.h"
#include "game/AUnitTraits.h"
#include "game/Ground.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AUnitTerritory, TObject)

namespace
{

constexpr unsigned char FLAG_DECAL = 1;
constexpr float DECAL_ALPHA = 0.9f;

// Of AUnitNNPerception::GetInputs.
enum Input
{
	INPUT_CARNIVORE = 3,
	INPUT_HERBIVORE = 4,
	INPUT_AQUATIC = 5
};

const char* g_aszFactorNames[] = {"Water", "Food", "Social", "Ground"};

} // namespace

const char** AUnitTerritory::m_szFactorNames = g_aszFactorNames;

ATerritoryDecal::~ATerritoryDecal()
{
	jpog::DestroyDecal(m_pDecal);
}

AUnitTerritory::AUnitTerritory()
    : m_vCentre(0.0f, 0.0f, 0.0f), m_fRadius(0.0f), m_fRadiusSq(0.0f), m_fInverseRadiusSq(1.0f), m_fRating(0.0f),
      m_vLastCentre(0.0f, 0.0f, 0.0f), m_uiFlags(0)
{
}

AUnitTerritory::~AUnitTerritory()
{
	AUnitManager::GetUnitManager()->RemoveTerritoryDecalUpdate(*this);
}

TNodeList<ATerritoryDecal>& AUnitTerritory::GetDecalsList()
{
	return m_oDecals;
}

bool AUnitTerritory::PointInsideTerritory(const TVector3& position)
{
	if (m_fRadiusSq <= 0.0f)
		return false;
	TVector3 distance = m_vCentre;
	distance.Subtract(position);
	return TVector3::DotProduct(distance, distance) < m_fRadiusSq;
}

float AUnitTerritory::GetTerritoryRating(const TVector3& position)
{
	if (m_fRadiusSq <= 0.0f)
		return 0.0f;
	TVector3 distance = m_vCentre;
	distance.Subtract(position);
	const float distanceSq = TVector3::DotProduct(distance, distance);
	return distanceSq < m_fRadiusSq ? -(distanceSq * m_fInverseRadiusSq) + 1.0f : 0.0f;
}

bool AUnitTerritory::AddTerritoryFactor(TERRITORY_FACTORS type, const TVector3& position, float radius,
                                        const AUnit& owner)
{
	if (!IsValidPosition(position))
		return false;
	const float rating = CalcTerritoryFactorRating(type, position, radius, owner);
	ATerritoryFactor* factor = GetTerritoryFactor(type);
	if (factor && factor->m_fRating >= rating)
		return false;
	const bool isNew = !factor;
	if (isNew)
		factor = new ATerritoryFactor;
	factor->m_eType = type;
	factor->m_vPosition = position;
	factor->m_fRadius = radius;
	factor->m_fRating = rating;
	if (isNew)
		InsertFactorSorted(factor); // an old one stays where it is in the list
	AdjustTerritoryZone(owner.GetTrait(TRAIT_TERRITORY));
	return true;
}

bool AUnitTerritory::AddTerritoryFactor(const TCString&, const TVector3*, const AUnit*, const AUnit&)
{
	return false;
}

bool AUnitTerritory::IsTerritoryUpdateNeeded()
{
	TVector3 moved = m_vCentre;
	moved.Subtract(m_vLastCentre);
	const float diameter = m_fRadius * 2.0f;
	return moved.MagnitudeSq() > diameter * diameter;
}

void AUnitTerritory::UpdateTerritory()
{
	UpdateDecal();
	m_vLastCentre = m_vCentre;
}

bool AUnitTerritory::Serialise(ASaveData& data)
{
	data.StartSubSection("Territory");
	data.PutValue("Pos", m_vCentre);
	data.PutValue("Radius", m_fRadius);
	data.PutValue("Rating", m_fRating);
	data.PutValue("LastPos", m_vLastCentre);
	data.PutValue("NumFactors", m_oFactors.Count());
	for (ATerritoryFactor* factor = m_oFactors.Begin(); factor != m_oFactors.End(); factor = factor->Next())
	{
		data.PutValue("Type", static_cast<unsigned int>(factor->m_eType));
		data.PutValue("Pos", factor->m_vPosition);
		data.PutValue("Radius", factor->m_fRadius);
		data.PutValue("Rating", factor->m_fRating);
	}
	data.EndSubSection("Territory");
	return true;
}

bool AUnitTerritory::Deserialise(ASaveData& data)
{
	data.StartSubSection("Territory");
	data.GetValue("Pos", m_vCentre);
	data.GetValue("Radius", m_fRadius);
	m_fRadiusSq = m_fRadius * m_fRadius;
	m_fInverseRadiusSq = m_fRadiusSq == 0.0f ? 1.0f : 1.0f / m_fRadiusSq;
	data.GetValue("Rating", m_fRating);
	data.GetValue("LastPos", m_vLastCentre);
	int count = 0;
	data.GetValue("NumFactors", count);
	m_oFactors.DeleteAll();
	for (int i = 0; i < count; ++i)
	{
		ATerritoryFactor* factor = new ATerritoryFactor;
		unsigned int type = TERRITORY_WATER;
		data.GetValue("Type", type);
		factor->m_eType = static_cast<TERRITORY_FACTORS>(type);
		data.GetValue("Pos", factor->m_vPosition);
		data.GetValue("Radius", factor->m_fRadius);
		data.GetValue("Rating", factor->m_fRating);
		InsertFactorSorted(factor);
	}
	data.EndSubSection("Territory");
	return true;
}

void AUnitTerritory::EnableDecal(bool isEnabled)
{
	if (isEnabled)
	{
		m_uiFlags |= FLAG_DECAL;
		return;
	}
	AUnitManager::GetUnitManager()->RemoveTerritoryDecalUpdate(*this);
	m_oDecals.DeleteAll();
	m_uiFlags &= ~FLAG_DECAL;
}

JPOG_CONST_RESULT float AUnitTerritory::GetTerritoryRadiusSq()
{
	return m_fRadiusSq;
}

JPOG_CONST_RESULT float AUnitTerritory::GetTerritoryRadius()
{
	return m_fRadius;
}

const TVector3& AUnitTerritory::GetTerritoryCentre()
{
	return m_vCentre;
}

int AUnitTerritory::GetNumFactors()
{
	return m_oFactors.Count();
}

void AUnitTerritory::InsertFactorSorted(ATerritoryFactor* factor)
{
	ATerritoryFactor* next = m_oFactors.Begin();
	while (next != m_oFactors.End() && next->m_fRating >= factor->m_fRating)
		next = next->Next();
	m_oFactors.InsertBefore(factor, next);
}

AUnitTerritory::ATerritoryFactor* AUnitTerritory::GetTerritoryFactor(TERRITORY_FACTORS type)
{
	for (ATerritoryFactor* factor = m_oFactors.Begin(); factor != m_oFactors.End(); factor = factor->Next())
	{
		if (factor->m_eType == type)
			return factor;
	}
	return nullptr;
}

// The centre is between all places, but not further than the radius from the best one.
void AUnitTerritory::AdjustTerritoryZone(float radius)
{
	if (m_oFactors.Count() <= 0)
		return;
	TVector3 centre(0.0f, 0.0f, 0.0f);
	for (ATerritoryFactor* factor = m_oFactors.Begin(); factor != m_oFactors.End(); factor = factor->Next())
		centre.Add(factor->m_vPosition);
	centre.Divide(static_cast<float>(m_oFactors.Count()));

	const TVector3& best = m_oFactors.Begin()->m_vPosition;
	TVector3 toBest = best - centre;
	if (toBest.MagnitudeSq() > radius * radius)
	{
		toBest.Normalise();
		centre = best - toBest * radius;
	}
	m_vCentre = centre;
	m_fRadius = radius;
	m_fRadiusSq = radius * radius;
	m_fInverseRadiusSq = 1.0f / m_fRadiusSq;
	// Quirk `territory-rating`: the original wants the average of the places inside, but starts at the end of the list
	// and finds none.
	m_fRating = 0.0f;
}

float AUnitTerritory::CalcTerritoryFactorRating(TERRITORY_FACTORS type, const TVector3& position, float radius,
                                                const AUnit& owner)
{
	AUnitNNPerception* perception = owner.GetNNPerception();
	if (!perception || !perception->GetInputs())
		return 0.0f;
	switch (type)
	{
	case TERRITORY_WATER:
		return TerritoryFactorRatingWater(position, radius, owner);
	case TERRITORY_FOOD:
		return TerritoryFactorRatingFood(position, radius, owner);
	case TERRITORY_SOCIAL:
		return TerritoryFactorRatingSocial(position, radius, owner);
	case TERRITORY_GROUND:
		return TerritoryFactorRatingGround(position, radius, owner);
	}
	return 0.0f;
}

float AUnitTerritory::TerritoryFactorRatingWater(const TVector3&, float, const AUnit& owner)
{
	const float aquatic = owner.GetNNPerception()->GetInputs()[INPUT_AQUATIC];
	if (aquatic > 0.7f)
		return 0.8f;
	return aquatic >= 0.2f ? 0.5f : 0.2f;
}

// Looks at the ground in three directions, half the radius away and at the radius.
float AUnitTerritory::TerritoryFactorRatingGround(const TVector3& position, float radius, const AUnit& owner)
{
	constexpr int NUM_DIRECTIONS = 3;
	constexpr int NUM_DISTANCES = 2;

	const float* inputs = owner.GetNNPerception()->GetInputs();
	// The original mixes up the signs: these start as heights, but are compared with the y of the places, which points
	// down.
	float low = -position.y;
	float high = -position.y;
	const float angleStep = TMath::TWO_PI / 3.0f;
	const float distanceStep = radius / 2.0f;
	TVector3 place(0.0f, 0.0f, 0.0f);
	float angle = 0.0f;
	for (int i = 0; i < NUM_DIRECTIONS; ++i)
	{
		angle = angleStep + angle;
		const float x = static_cast<float>(std::cos(static_cast<double>(angle)));
		const float z = static_cast<float>(std::sin(static_cast<double>(angle)));
		float distance = distanceStep;
		for (int j = 0; j < NUM_DISTANCES; ++j)
		{
			place.x = distance * x + position.x;
			place.z = distance * z + position.z;
			if (AParkManager::GetTerrain()->SafeGetHeight(place))
			{
				if (low > place.y)
					low = -place.y;
				else if (high < place.y)
					high = -place.y;
			}
			distance = distanceStep + distance;
		}
	}
	if (inputs[INPUT_CARNIVORE] > 0.6f)
		return std::min((-high + position.y) * 0.05f, 1.0f);
	if (inputs[INPUT_HERBIVORE] < 0.6f)
		return 1.0f + -std::min((low + -high) * 0.2f, 1.0f);
	return 0.0f;
}

float AUnitTerritory::TerritoryFactorRatingSocial(const TVector3&, float, const AUnit&)
{
	return 0.0f;
}

float AUnitTerritory::TerritoryFactorRatingFood(const TVector3&, float, const AUnit&)
{
	return 0.0f;
}

void AUnitTerritory::UpdateDecal()
{
	if (m_uiFlags & FLAG_DECAL)
		AUnitManager::GetUnitManager()->SetTerritoryDecalUpdate(*this, DECAL_ALPHA);
}

// Not at the corner of the map, where units are that have no place.
bool AUnitTerritory::IsValidPosition(const TVector3& position)
{
	return position.MagnitudeSq() > 25.0f;
}
