// The game's collision geometry; results worked out by hand, as SimJP.exe can't run in tests.

#include "game/AGeom.h"
#include "game/AGeomResults.h"
#include "game/APrimShapes.h"

#include <doctest/doctest.h>
#include <memory>

using Toshi::TCStringPool;
using Toshi::TVector3;

namespace
{

ATransform At(float x, float y, float z)
{
	ATransform transform;
	transform.Identity();
	transform.SetTranslate(x, y, z);
	return transform;
}

} // namespace

TEST_CASE("AGeom: places a primitive")
{
	TCStringPool pool(4, 4);
	const APrimSphere sphere(1.0f);
	AGeom geom(&sphere, At(1.0f, 2.0f, 3.0f));
	CHECK(geom.GetPrim() == &sphere);
	CHECK(geom.GetTranslate().y == 2.0f);
	geom.SetTranslate(TVector3(4.0f, 5.0f, 6.0f));
	CHECK(geom.GetTransform()(3, 2) == 6.0f);
	geom.SetTransform(At(7.0f, 0.0f, 0.0f));
	CHECK(geom.GetTranslate().x == 7.0f);

	geom.SetName(pool.Get("Head"));
	CHECK(geom.GetName().GetCString() == "Head");
	const std::unique_ptr<AGeom> clone(geom.Clone());
	CHECK(clone->GetName() == geom.GetName());
	CHECK(clone->GetPrim() == &sphere);
	CHECK(clone->GetTranslate().x == 7.0f);

	const AGeom empty;
	CHECK(empty.GetPrim() == nullptr);
	CHECK(empty.GetTransform()(0, 0) == 1.0f);
	CHECK(empty.GetTranslate().x == 0.0f);
}

TEST_CASE("AGeom: finds what touches it")
{
	APrim::InitialiseAllPrimStatics();
	const APrimSphere sphere(1.0f);
	const APrimBox box(TVector3(2.0f, 2.0f, 2.0f));
	const AGeom ball(&sphere, At(1.5f, 0.0f, 0.0f));
	const AGeom block(&box, At(0.0f, 0.0f, 0.0f));
	const AGeom farBlock(&box, At(0.0f, 9.0f, 0.0f));
	const AGeom empty;

	AGeomIntersectResult result;
	CHECK_FALSE(ball.FindIntersect(&farBlock, result));
	CHECK_FALSE(ball.FindIntersect(&empty, result));
	CHECK_FALSE(empty.FindIntersect(&ball, result));
	CHECK(result.GetGeomA() == nullptr);

	CHECK(block.FindIntersect(&ball, result));
	CHECK(result.GetGeomA() == &block);
	CHECK(result.GetGeomB() == &ball);
	REQUIRE(result.GetContactCount() == 1);
	CHECK(result.GetContact(0).normal.x == 1.0f); // from the block to the ball
	CHECK(result.GetContact(0).depth == 0.5f);

	const AGeomIntersectResult copy(result);
	result.Reset();
	CHECK(result.GetGeomA() == nullptr);
	CHECK(result.GetContactCount() == 0);
	CHECK(copy.GetGeomB() == &ball);
	CHECK(copy.GetContactCount() == 1);
}

TEST_CASE("AGeom: rays keep the nearest hit")
{
	APrim::InitialiseAllPrimStatics();
	const APrimSphere sphere(1.0f);
	const AGeom near(&sphere, At(5.0f, 0.0f, 0.0f));
	const AGeom far(&sphere, At(9.0f, 0.0f, 0.0f));
	const TVector3 origin(0.0f, 0.0f, 0.0f);
	const TVector3 right(1.0f, 0.0f, 0.0f);

	AGeomRayIntersectResult result;
	CHECK(result.GetGeom() == nullptr);
	CHECK_FALSE(AGeom().FindRayIntersect(origin, right, 100.0f, result));
	CHECK_FALSE(near.FindRayIntersect(origin, TVector3(0.0f, 1.0f, 0.0f), 100.0f, result));
	CHECK(far.FindRayIntersect(origin, right, 100.0f, result));
	CHECK(result.GetGeom() == &far);
	CHECK(result.GetTime() == 8.0f);
	CHECK(near.FindRayIntersect(origin, right, 100.0f, result));
	CHECK(far.FindRayIntersect(origin, right, 100.0f, result));
	CHECK(result.GetGeom() == &near);
	CHECK(AGeomRayIntersectResult(result).GetTime() == 4.0f);
}

TEST_CASE("AGeom: visitors see it at its place in the world")
{
	class Visitor : public AGeom::ConstVisitor
	{
	public:
		void Visit(const AGeom* geom, const ATransform& transform) override
		{
			m_pGeom = geom;
			m_fX = transform.AsBasisVector3(3).x;
		}

		const AGeom* m_pGeom = nullptr;
		float m_fX = 0.0f;
	};

	const APrimSphere sphere(1.0f);
	const AGeom geom(&sphere, At(5.0f, 0.0f, 0.0f));
	Visitor visitor;
	geom.Traverse(visitor, At(10.0f, 0.0f, 0.0f));
	CHECK(visitor.m_pGeom == &geom);
	CHECK(visitor.m_fX == 15.0f);
}
