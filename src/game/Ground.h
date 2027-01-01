#pragma once

namespace Toshi
{
class TLightingNode;
class TMaterial;
class TTerrainDecal;
class TTextureResource;
class TVector2;
class TVector3;
} // namespace Toshi

class APerlinNoise;

// The park's terrain, whose class is only in the x86 build so far (AParkManager::GetTerrain). Each program that uses
// the portable game code (jpog.exe, the tests) defines these functions, except LevelGround.
namespace jpog
{

// As in the height field: positive is up, while a position's y points down.
float GetGroundHeight(float x, float z);
void PutOnGround(Toshi::TVector3& position); // sets its y
// How far a ray goes until it hits the ground, or -1 (ASimJPTerrain::CalcTerrainIntersectDist).
float GetDistanceToGround(const Toshi::TVector3& origin, const Toshi::TVector3& direction, float maxDistance);
// Whether the terrain is between two places (ASimJPTerrain::IsLineObstructed). `visibility`, which can be null, gets
// how well one can see from one to the other.
bool IsLineObstructed(const Toshi::TVector3& from, const Toshi::TVector3& to, float* visibility);

APerlinNoise& GetNoiseTexture(); // ASimJPTerrain::GetNoiseTexture

// ASimJPHeightField::LevelSquareRegion of the park's terrain, with the usual slope around it.
void LevelGround(const Toshi::TVector2& centre, unsigned int width, unsigned int depth, float height);

// TTerrainInterface::CreateDecal: a picture on the ground with four corners, whose heights follow it.
Toshi::TTerrainDecal* CreateDecal(Toshi::TVector2 (&corners)[4], Toshi::TVector2 (&uvs)[4], Toshi::TMaterial* material,
                                  const Toshi::TVector3& colour, int zBias, float alpha);
// TTerrainInterface::DestroyDecal; also takes null.
void DestroyDecal(Toshi::TTerrainDecal* decal);

// AGameController::GetMaterial and GetTexture.
Toshi::TMaterial* GetGameMaterial(unsigned int material);
Toshi::TTextureResource* GetGameTexture(unsigned int texture);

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
	LIGHTS_DINOSAURS = 1,
	LIGHTS_TREES = 2,
	LIGHTS_VALID = 3,   // for what can be built
	LIGHTS_INVALID = 4, // for what can't be built
	LIGHTS_BRIGHT = 7,  // like the dinosaurs, but the light can be stronger than 1
	LIGHTS_PREVIEW = 8, // for the model of what the player is about to build
	LIGHTS_GROUND = 9
};
Toshi::TLightingNode* GetSceneLights(SceneLights lights);

// The splash of a new lake, or the earth that new terrain throws up (AParticleSystem::CreateSplashParticles).
void ShowTerraformParticles(const Toshi::TVector3& position, float size, bool isLake);

} // namespace jpog
