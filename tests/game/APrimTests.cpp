// The game's collision primitives. SimJP.exe can't run in tests, so these check results worked out by hand,
// including the original's mistakes (see APrimIntersection.cpp).

#include "game/APrimIntersectResult.h"
#include "game/APrimShapes.h"

#include <doctest/doctest.h>
#include <initializer_list>
#include <limits>

using Toshi::TMatrix44;
using Toshi::TSphere;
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

void CheckVector(const TVector3& vector, float x, float y, float z)
{
	CHECK(vector.x == doctest::Approx(x));
	CHECK(vector.y == doctest::Approx(y));
	CHECK(vector.z == doctest::Approx(z));
}

bool Touch(const APrim& a, const ATransform& transformA, const APrim& b, const ATransform& transformB)
{
	APrim::InitialiseAllPrimStatics();
	const bool touches = APrim::TestPrimIntersect(&a, &transformA, &b, &transformB);
	CHECK(APrim::TestPrimIntersect(&b, &transformB, &a, &transformA) == touches);
	return touches;
}

// The only contact of two primitives.
APrimIntersectResult::Contact FindContact(const APrim& a, const ATransform& transformA, const APrim& b,
                                          const ATransform& transformB)
{
	APrim::InitialiseAllPrimStatics();
	APrimIntersectResult result;
	CHECK(APrim::FindPrimIntersect(&a, &transformA, &b, &transformB, result));
	CHECK_FALSE(result.IsSwapped());
	REQUIRE(result.GetContactCount() == 1);
	return result.GetContact(0);
}

float ShootRay(const APrim& prim, const ATransform& transform, const TVector3& origin, const TVector3& direction)
{
	APrim::InitialiseAllPrimStatics();
	return APrim::FindPrimRayIntersect(&prim, &transform, origin, direction, 1000.0f);
}

// Counts how often it is asked.
class TestPlugin : public APrimPlugin
{
public:
	bool FindIntersect(const ATransform*, const APrim*, const ATransform*, APrimIntersectResult* result) const override
	{
		++m_iTests;
		if (result != nullptr)
			result->AddContact(TVector3(1.0f, 2.0f, 3.0f), TVector3(1.0f, 0.0f, 0.0f), 0.5f);
		return true;
	}
	float FindRayIntersect(const ATransform*, const TVector3&, const TVector3&, RayIntersectList&, float maxDistance,
	                       int maxCount) const override
	{
		return maxDistance > 1e38f ? static_cast<float>(maxCount) : 0.0f;
	}
	void GetBoundingSphere(TSphere& sphere) const override { sphere.Set(0.0f, 0.0f, 0.0f, 0.0f); }

	mutable int m_iTests = 0;
};

} // namespace

TEST_CASE("APrim: shapes know their sizes")
{
	const APrimBox box(TVector3(2.0f, -8.0f, 4.0f));
	CHECK(box.GetPrimType() == APrim::PRIM_BOX);
	CheckVector(box.GetSide(), 2.0f, -8.0f, 4.0f);
	CheckVector(box.GetSideDiv2(), 1.0f, -4.0f, 2.0f);
	TSphere sphere;
	box.GetBoundingSphere(sphere);
	CHECK(sphere.AsVector4().w == 4.0f); // too small for the corners, as in the original

	APrimCapsule capsule(6.0f, 2.0f);
	CHECK(capsule.GetPrimType() == APrim::PRIM_CAPSULE);
	CHECK(capsule.GetLength() == 6.0f);
	CHECK(capsule.GetLengthDiv2() == 3.0f);
	CHECK(capsule.GetRadius() == 2.0f);
	capsule.GetBoundingSphere(sphere);
	CHECK(sphere.AsVector4().w == 5.0f);
	capsule.Set(8.0f, 1.0f);
	CHECK(APrimCapsule(capsule).GetLength() == 8.0f);

	APrimSphere ball(3.0f);
	ball.GetBoundingSphere(sphere);
	CHECK(sphere.AsVector4().w == 3.0f);
	CHECK(ball.GetClass().IsA(APrim::m_sClass));
	CHECK(ball.GetClass().GetParent() == &APrim::m_sClass);
}

TEST_CASE("APrim: classes create objects by name, except the abstract ones")
{
	for (const Toshi::TClass* cls :
	     {&APrimSphere::m_sClass, &APrimBox::m_sClass, &APrimCapsule::m_sClass, &APrimComposite::m_sClass})
	{
		Toshi::TObject* object = cls->CreateObject();
		REQUIRE(object != nullptr);
		CHECK(&object->GetClass() == cls);
		object->Delete();
	}
	CHECK(APrim::m_sClass.CreateObject() == nullptr);
	CHECK(APrimPlugin::m_sClass.CreateObject() == nullptr);
}

TEST_CASE("APrim: two spheres")
{
	const APrimSphere small(1.0f);
	const APrimSphere big(3.0f);
	CHECK(Touch(small, At(0.0f, 0.0f, 0.0f), big, At(4.0f, 0.0f, 0.0f))); // just
	CHECK_FALSE(Touch(small, At(0.0f, 0.0f, 0.0f), big, At(4.01f, 0.0f, 0.0f)));

	// They overlap from x = 0.5 to 1, so the contact is in the middle.
	const auto contact = FindContact(small, At(0.0f, 0.0f, 0.0f), big, At(3.5f, 0.0f, 0.0f));
	CheckVector(contact.position, 0.75f, 0.0f, 0.0f);
	CheckVector(contact.normal, 1.0f, 0.0f, 0.0f);
	CHECK(contact.depth == 0.5f);

	const auto samePlace = FindContact(small, At(5.0f, 6.0f, 7.0f), big, At(5.0f, 6.0f, 7.0f));
	CheckVector(samePlace.position, 5.0f, 6.0f, 7.0f);
	CheckVector(samePlace.normal, 0.0f, 0.0f, 1.0f);
	CHECK(samePlace.depth == 4.0f);
}

TEST_CASE("APrim: a sphere and a box")
{
	const APrimSphere sphere(1.0f);
	const APrimBox box(TVector3(4.0f, 6.0f, 8.0f));
	const ATransform origin = At(0.0f, 0.0f, 0.0f);
	CHECK(Touch(sphere, At(2.9f, 0.0f, 0.0f), box, origin));
	CHECK_FALSE(Touch(sphere, At(3.0f, 0.0f, 0.0f), box, origin));  // unlike spheres, touching isn't enough
	CHECK_FALSE(Touch(sphere, At(-2.8f, 3.8f, 0.0f), box, origin)); // past an edge
	CHECK(Touch(sphere, At(-2.6f, 3.6f, 0.0f), box, origin));

	// From outside.
	const auto outside = FindContact(sphere, At(0.0f, 0.0f, -4.75f), box, origin);
	CheckVector(outside.position, 0.0f, 0.0f, -4.0f);
	CheckVector(outside.normal, 0.0f, 0.0f, 1.0f);
	CHECK(outside.depth == 0.25f);

	// From inside the box: along y, although x = 2 is nearer.
	const auto inside = FindContact(sphere, At(1.5f, 2.0f, -1.0f), box, origin);
	CheckVector(inside.position, 1.5f, 2.0f, -1.0f);
	CheckVector(inside.normal, 0.0f, -1.0f, 0.0f);
	CHECK(inside.depth == 2.0f);

	// The other way around, the normal turns around too.
	const auto swapped = FindContact(box, origin, sphere, At(1.5f, 2.0f, -1.0f));
	CheckVector(swapped.normal, 0.0f, 1.0f, 0.0f);

	// The original's gap: the centre exactly on the surface.
	CHECK(Touch(sphere, At(1.999f, 0.0f, 0.0f), box, origin));
	CHECK(Touch(sphere, At(2.01f, 0.0f, 0.0f), box, origin));
	CHECK_FALSE(Touch(sphere, At(2.0001f, 0.0f, 0.0f), box, origin));
}

TEST_CASE("APrim: a sphere and a turned box")
{
	const APrimSphere sphere(1.0f);
	const APrimBox box(TVector3(2.0f, 2.0f, 20.0f));
	ATransform turned = At(0.0f, 0.0f, 0.0f);
	turned.RotateY(1.5707964f); // now long along x
	turned.SetTranslate(100.0f, 0.0f, 0.0f);
	CHECK(Touch(sphere, At(109.0f, 1.5f, 0.0f), box, turned));
	CHECK_FALSE(Touch(sphere, At(100.0f, 0.0f, 9.0f), box, turned));
}

TEST_CASE("APrim: a sphere and a capsule")
{
	const APrimSphere sphere(1.0f);
	const APrimCapsule capsule(10.0f, 2.0f); // z from -5 to 5, and the round ends
	const ATransform origin = At(0.0f, 0.0f, 0.0f);
	CHECK(Touch(sphere, At(2.9f, 0.0f, 4.0f), capsule, origin));
	CHECK_FALSE(Touch(sphere, At(3.1f, 0.0f, 4.0f), capsule, origin));
	CHECK(Touch(sphere, At(0.0f, 0.0f, -7.9f), capsule, origin));
	CHECK_FALSE(Touch(sphere, At(0.0f, 0.0f, -8.1f), capsule, origin));

	const auto contact = FindContact(sphere, At(2.5f, 0.0f, 4.0f), capsule, origin);
	CheckVector(contact.position, 1.75f, 0.0f, 4.0f);
	CheckVector(contact.normal, -1.0f, 0.0f, 0.0f);
	CHECK(contact.depth == 0.5f);
}

TEST_CASE("APrim: shapes without a test never touch")
{
	const APrimBox box(TVector3(2.0f, 2.0f, 2.0f));
	const APrimCapsule capsule(2.0f, 1.0f);
	const ATransform origin = At(0.0f, 0.0f, 0.0f);
	CHECK_FALSE(Touch(box, origin, box, origin));
	CHECK_FALSE(Touch(box, origin, capsule, origin));
	CHECK_FALSE(Touch(capsule, origin, capsule, origin));
}

TEST_CASE("APrim: composites test their children, without contacts")
{
	const APrimSphere sphere(1.0f);
	APrimComposite composite;
	for (int i = 0; i < 12; ++i)
		composite.AddChild(&sphere, At(10.0f * static_cast<float>(i), 0.0f, 0.0f));
	CHECK(composite.GetChildCount() == 12);
	CHECK(composite.GetChild(11).prim == &sphere);

	const ATransform moved = At(0.0f, 5.0f, 0.0f);
	CHECK(Touch(composite, moved, sphere, At(110.0f, 6.0f, 0.0f)));
	CHECK_FALSE(Touch(composite, moved, sphere, At(105.0f, 5.0f, 0.0f)));
	CHECK(Touch(composite, moved, composite, At(1.0f, 5.0f, 0.0f)));

	APrimIntersectResult result;
	const ATransform other = At(0.0f, 5.0f, 0.0f);
	CHECK(APrim::FindPrimIntersect(&composite, &moved, &sphere, &other, result));
	CHECK(result.GetContactCount() == 0);

	CHECK(ShootRay(composite, moved, TVector3(-5.0f, 5.0f, 0.0f), TVector3(1.0f, 0.0f, 0.0f)) == 4.0f);
	CHECK(ShootRay(composite, moved, TVector3(24.0f, 5.0f, 0.0f), TVector3(1.0f, 0.0f, 0.0f)) == 5.0f);
	CHECK(ShootRay(composite, moved, TVector3(-5.0f, 7.0f, 0.0f), TVector3(1.0f, 0.0f, 0.0f)) == -1.0f);
}

TEST_CASE("APrim: plugins do their own tests")
{
	const APrimSphere sphere(1.0f);
	const TestPlugin plugin;
	const ATransform origin = At(0.0f, 0.0f, 0.0f);
	CHECK(plugin.IsPrimIntersectSupported(&sphere));
	CHECK_FALSE(plugin.IsPrimIntersectSupported(&plugin));
	CHECK(Touch(plugin, origin, sphere, origin));
	CHECK(plugin.m_iTests == 2);
	CheckVector(FindContact(plugin, origin, sphere, origin).normal, 1.0f, 0.0f, 0.0f);
	CheckVector(FindContact(sphere, origin, plugin, origin).normal, -1.0f, 0.0f, 0.0f);
	// The original's maximum distance is always the largest float.
	CHECK(ShootRay(plugin, origin, TVector3::VEC_ZERO, TVector3::VEC_POSZ) == 10.0f);
}

TEST_CASE("APrim: rays against spheres and boxes")
{
	const APrimSphere sphere(1.0f);
	const APrimBox box(TVector3(2.0f, 4.0f, 6.0f));
	const ATransform transform = At(10.0f, 0.0f, 0.0f);
	const TVector3 origin(0.0f, 0.0f, 0.0f);
	const TVector3 twice(2.0f, 0.0f, 0.0f);
	CHECK(ShootRay(sphere, transform, origin, twice) == 9.0f);
	CHECK(ShootRay(box, transform, origin, twice) == 4.5f); // in units of the direction
	CHECK(ShootRay(sphere, transform, origin, TVector3(0.0f, 1.0f, 0.0f)) == -1.0f);
	CHECK(ShootRay(box, transform, origin, TVector3(0.0f, 1.0f, 0.0f)) == -1.0f);
	CHECK(ShootRay(sphere, transform, origin, TVector3::VEC_ZERO) == -1.0f);
	// Boxes behind the origin count too.
	CHECK(ShootRay(box, transform, origin, TVector3(-1.0f, 0.0f, 0.0f)) == -11.0f);
	// Past a corner, and through it.
	CHECK(ShootRay(box, transform, TVector3(8.0f, 0.0f, 0.0f), TVector3(1.0f, 2.1f, 0.0f)) == -1.0f);
	CHECK(ShootRay(box, transform, TVector3(8.0f, 0.0f, 0.0f), TVector3(1.0f, 1.9f, 0.0f)) == 1.0f);
}

TEST_CASE("APrim: rays against capsules, as wrong as in the original")
{
	// Without a length it is a sphere.
	const ATransform transform = At(10.0f, 0.0f, 0.0f);
	const TVector3 origin(0.0f, 0.0f, 0.0f);
	CHECK(ShootRay(APrimCapsule(0.0f, 2.0f), transform, origin, TVector3(1.0f, 0.0f, 0.0f)) == 8.0f);

	const APrimCapsule capsule(4.0f, 2.0f);
	// Across the axis: the squares of the direction overflow.
	CHECK(ShootRay(capsule, transform, origin, TVector3(1.0f, 0.0f, 0.0f)) == -1.0f);
	// Along the axis: a fraction of the ray's length, which is the largest float. 18 units instead of 16, because
	// the lower end is taken to be at z = 0. From inside, all of the ray's length.
	const float ahead = ShootRay(capsule, transform, TVector3(10.0f, 0.0f, -20.0f), TVector3(0.0f, 0.0f, 1.0f));
	CHECK(ahead * std::numeric_limits<float>::max() == doctest::Approx(18.0f));
	CHECK(ShootRay(capsule, transform, TVector3(10.0f, 0.0f, 0.0f), TVector3(0.0f, 0.0f, 1.0f)) ==
	      doctest::Approx(1.0f));
	CHECK(ShootRay(capsule, transform, TVector3(13.0f, 0.0f, -20.0f), TVector3(0.0f, 0.0f, 1.0f)) == -1.0f);
	CHECK(ShootRay(capsule, transform, origin, TVector3::VEC_ZERO) == -1.0f);
}
