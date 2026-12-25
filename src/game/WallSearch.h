#pragma once

class AWallUnitNode;

namespace Toshi
{
class TVector3;
}

namespace jpog
{

// The section in the middle of the closest block of a fence, for the states that put a gate or a building there. Null
// if there is no fence near.
AWallUnitNode* FindClosestWallMiddle(const Toshi::TVector3& position);

} // namespace jpog
