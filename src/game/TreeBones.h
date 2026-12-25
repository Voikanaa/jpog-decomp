#pragma once

#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"

#include <vector>

struct AModelInstanceData;

namespace jpog
{

// Models have bones such as "t_palm2" where trees stand.
struct TreeBone
{
	Toshi::TCString m_sTree; // "palm": the digits only make the bone's name unique
	Toshi::TVector3 m_oPosition;
	float m_fAngle; // from -pi to pi
};

inline constexpr float TREE_DIRECTIONS = 127.0f; // in half a turn

std::vector<TreeBone> FindTreeBones(AModelInstanceData& model);

} // namespace jpog
