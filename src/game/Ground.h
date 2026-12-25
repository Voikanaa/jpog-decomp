#pragma once

namespace Toshi
{
class TTerrainDecal;
class TVector2;
class TVector3;
} // namespace Toshi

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

// ASimJPHeightField::LevelSquareRegion with the usual slope around it.
void LevelGround(const Toshi::TVector2& centre, unsigned int width, unsigned int depth, float height);

// TTerrainInterface::DestroyDecal: a picture on the ground, or null.
void DestroyDecal(Toshi::TTerrainDecal* decal);
} // namespace jpog
