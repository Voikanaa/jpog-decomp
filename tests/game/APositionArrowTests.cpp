#include "game/AAnimatableObject.h"
#include "game/APositionArrow.h"
#include "game/AnimationFixture.h"
#include "game/Ground.h"
#include "toshi/kernel/math/TVector3.h"

#include <cmath>

using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

struct ArrowFixture : jpog::test::AnimationFixture
{
	ArrowFixture() : AnimationFixture("jpog_position_arrow")
	{
		folder.Write("Data/Models/arrow.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
	}
};

} // namespace

TEST_SUITE("APositionArrow")
{
	TEST_CASE_FIXTURE(ArrowFixture, "shows a place")
	{
		APositionArrow arrow;
		arrow.SetVisible(true);
		CHECK(arrow.IsVisible());
		arrow.SetVisible(false);
		CHECK_FALSE(arrow.IsVisible());

		CHECK(arrow.GetPosition() == TVector2::VEC_ZERO);
		arrow.SetPosition(TVector2(3.0f, 4.0f));
		CHECK(arrow.GetPosition() == TVector2(3.0f, 4.0f));
		arrow.SetPosition(TVector3(5.0f, 6.0f, 7.0f));
		CHECK(arrow.GetPosition() == TVector2(5.0f, 7.0f));
	}
}
