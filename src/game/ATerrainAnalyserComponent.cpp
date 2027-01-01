#include "game/ATerrainAnalyserComponent.h"

#include "game/AParkManager.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(ATerrainAnalyserComponent, APhotoAnalyserComponent)

ATerrainAnalyserComponent::ATerrainAnalyserComponent() = default;

ATerrainAnalyserComponent::ATerrainAnalyserComponent(float range, APhotoAnalyser* owner)
    : APhotoAnalyserComponent(range, owner)
{
}

ATerrainAnalyserComponent::~ATerrainAnalyserComponent() = default;

float ATerrainAnalyserComponent::DetermineScore(const TVector2& position, const TVector2& direction,
                                                const float& fieldOfView)
{
	// The rectangle around the camera and the ends of the view's middle and sides.
	const TVector2 middle = direction * m_fRange;
	TVector2 oneSide = middle;
	oneSide.Rotate(-fieldOfView);
	TVector2 otherSide = middle;
	otherSide.Rotate(fieldOfView);
	TVector2 smallest = position;
	TVector2 largest = position;
	for (const TVector2& corner : {position + middle, position + oneSide, position + otherSide})
	{
		smallest = TVector2(std::min(smallest.x, corner.x), std::min(smallest.y, corner.y));
		largest = TVector2(std::max(largest.x, corner.x), std::max(largest.y, corner.y));
	}

	// Quirk `analyser-off-island`: where nothing of it is on the island, the original compares a negative end as a very
	// large number.
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const auto clampEnd = [](float value, unsigned int size)
	{ return std::min(static_cast<unsigned int>(TMath::RoundToInt(value)), size); };
	return terrain.GetTerrainScore(static_cast<unsigned int>(std::max(TMath::RoundToInt(smallest.x), 0)),
	                               static_cast<unsigned int>(std::max(TMath::RoundToInt(smallest.y), 0)),
	                               clampEnd(largest.x, terrain.GetHeightField()->GetFieldSizeX()),
	                               clampEnd(largest.y, terrain.GetHeightField()->GetFieldSizeZ()));
}

void ATerrainAnalyserComponent::LoadAnalyserSettings()
{
}
