#include "game/ACollider2D.h"

#include <doctest/doctest.h>

using Toshi::TVector2;

TEST_CASE("ACollider2D: a box along a direction")
{
	ACollider2D box;
	// 2 wide and 6 long, along x.
	box.CreateBoundingBox(TVector2(10.0f, 20.0f), TVector2(1.0f, 0.0f), 2.0f, 6.0f);
	CHECK(box.GetPosition(0) == TVector2(13.0f, 19.0f));
	CHECK(box.GetPosition(1) == TVector2(13.0f, 21.0f));
	CHECK(box.GetPosition(2) == TVector2(7.0f, 21.0f));
	CHECK(box.GetPosition(3) == TVector2(7.0f, 19.0f));

	const TVector2 direction(1.0f, 0.0f); // unused, as the radius
	CHECK(box.IsInsideBox(TVector2(10.0f, 20.0f), 0.0f, direction));
	CHECK(box.IsInsideBox(TVector2(13.0f, 21.0f), 0.0f, direction)); // the edge belongs to it
	CHECK(!box.IsInsideBox(TVector2(13.1f, 20.0f), 5.0f, direction));
	CHECK(!box.IsInsideBox(TVector2(10.0f, 18.9f), 5.0f, direction));
	CHECK(!box.IsInsideBox(TVector2(6.9f, 20.0f), 5.0f, direction));
	CHECK(!box.IsInsideBox(TVector2(10.0f, 21.1f), 5.0f, direction));
}

TEST_CASE("ACollider2D: a box from its corners")
{
	TVector2 corners[] = {TVector2(0.0f, 0.0f), TVector2(4.0f, 0.0f), TVector2(4.0f, 2.0f), TVector2(0.0f, 2.0f)};
	ACollider2D box;
	box.CreateBoundingBox(corners);
	CHECK(box.GetPosition(2) == corners[2]);
	CHECK(box.IsInsideBox(TVector2(1.0f, 1.0f), 0.0f, corners[0]));
	CHECK(!box.IsInsideBox(TVector2(1.0f, 3.0f), 0.0f, corners[0]));
	box.Debug_DrawCollisionObject(Toshi::TVector3(1.0f, 0.0f, 0.0f));
}
