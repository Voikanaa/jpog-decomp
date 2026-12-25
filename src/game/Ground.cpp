#include "game/Ground.h"

#include "game/AParkManager.h"
#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPTerrain.h"

void jpog::LevelGround(const Toshi::TVector2& centre, unsigned int width, unsigned int depth, float height)
{
	static_cast<ASimJPHeightField*>(AParkManager::GetTerrain()->GetHeightField())
	    ->LevelSquareRegion(centre, width, depth, height, ASimJPHeightField::sm_fDefaultDeformRatio, 0.0f);
}
