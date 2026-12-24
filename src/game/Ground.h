#pragma once

namespace Toshi
{
class TVector3;
} // namespace Toshi

// The height of the park's terrain, which is only in the x86 build so far (AParkManager::GetTerrain). Each program
// that uses the portable game code (jpog.exe, the tests) defines these functions.
namespace jpog
{

// As in the height field: positive is up, while a position's y points down.
float GetGroundHeight(float x, float z);
void PutOnGround(Toshi::TVector3& position); // sets its y

} // namespace jpog
