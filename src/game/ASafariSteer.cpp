#include "game/ASafariSteer.h"

#include "game/AConstants.h"
#include "game/Ground.h"
#include "toshi/kernel/math/TVector3.h"

using Toshi::TVector3;

JPOG_CONST_RESULT float TSTDCALL ASafariSteer::ImpassableWaterDepth()
{
	return AConstants::GetFloatConstant(AConstantTypes::JeepMinAltitude);
}

JPOG_CONST_RESULT float TSTDCALL ASafariSteer::ImpassableMountainHeight()
{
	return -AConstants::GetFloatConstant(AConstantTypes::JeepMaxAltitude);
}

bool TSTDCALL ASafariSteer::IsDeepWater(const unsigned int& x, const unsigned int& z, float& height)
{
	TVector3 position(static_cast<float>(x), 0.0f, static_cast<float>(z));
	jpog::PutOnGround(position);
	height = position.y;
	return height >= ImpassableWaterDepth();
}
