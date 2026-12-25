#pragma once

namespace Toshi
{
class TLightingNode;
class TMaterial;
class TTerrainDecal;
class TVector2;
class TVector3;
} // namespace Toshi

class APerlinNoise;

// The height of the park's terrain, which is only in the x86 build so far (AParkManager::GetTerrain). Each program
// that uses the portable game code (jpog.exe, the tests) defines these functions.
namespace jpog
{

// As in the height field: positive is up, while a position's y points down.
float GetGroundHeight(float x, float z);
void PutOnGround(Toshi::TVector3& position); // sets its y
// Whether the terrain is between two places (ASimJPTerrain::IsLineObstructed). `visibility`, which can be null, gets
// how well one can see from one to the other.
bool IsLineObstructed(const Toshi::TVector3& from, const Toshi::TVector3& to, float* visibility);

APerlinNoise& GetNoiseTexture(); // ASimJPTerrain::GetNoiseTexture

// ASimJPHeightField::LevelSquareRegion with the usual slope around it.
void LevelGround(const Toshi::TVector2& centre, unsigned int width, unsigned int depth, float height);

// TTerrainInterface::DestroyDecal: a picture on the ground, or null.
void DestroyDecal(Toshi::TTerrainDecal* decal);

// The pictures of roads (AGameController::GetMaterial and GetInvalidRoadMat).
enum RoadMaterial
{
	ROAD_CLEAN,
	ROAD_DIRTY,
	ROAD_INVALID // where a road can't be
};
Toshi::TMaterial* GetRoadMaterial(RoadMaterial material);
Toshi::TMaterial* GetSafariPointMaterial(); // while a safari's way is being built

// Lights of the park's scene (AGameController::GetSceneGraphGroup).
enum SceneLights
{
	LIGHTS_MODELS = 0,
	LIGHTS_INVALID = 4, // for what can't be built
	LIGHTS_GROUND = 9
};
Toshi::TLightingNode* GetSceneLights(SceneLights lights);

} // namespace jpog
