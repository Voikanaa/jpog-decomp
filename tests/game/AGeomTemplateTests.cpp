// Collision shapes of a unit type, and of units whose bones move.

#include "game/AAnimatableObject.h"
#include "game/AGeomResults.h"
#include "game/AGeomTemplate.h"
#include "game/AGeomTemplateInstance.h"
#include "game/APrimShapes.h"
#include "game/AnimationFixture.h"
#include "toshi/kernel/strings/TCString.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>
#include <vector>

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

struct ShapeList : AGeom::ConstVisitor
{
	void Visit(const AGeom* geom, const ATransform& transform) override
	{
		geoms.push_back(geom);
		x.push_back(transform(3, 0));
	}
	std::vector<const AGeom*> geoms;
	std::vector<float> x;
};

struct Fixture : jpog::test::AnimationFixture
{
	Fixture() : AnimationFixture("jpog_geom_template_tests") {}
};

} // namespace

TEST_CASE("AGeomTemplate: shapes without a model")
{
	Toshi::TCStringPool pool(4, 4);
	APrim::InitialiseAllPrimStatics();
	const APrimSphere sphere(1.0f);
	AGeomTemplate geomTemplate;
	auto* body = new AGeom(&sphere, At(2.0f, 0.0f, 0.0f));
	geomTemplate.AddGeom(body);
	geomTemplate.AddBoneGeom(new AGeom(&sphere, At(50.0f, 0.0f, 0.0f)), pool.Get("Neck"));

	const std::unique_ptr<AGeomTemplateInstance> instance(geomTemplate.CreateInstance(nullptr));
	instance->SetTransform(At(10.0f, 0.0f, 0.0f));
	instance->UpdateGeom(); // nothing to do
	ShapeList shapes;
	instance->Traverse(shapes, At(100.0f, 0.0f, 0.0f));
	CHECK(shapes.geoms == std::vector<const AGeom*>{body, instance.get()});
	CHECK(shapes.x == std::vector<float>{112.0f, 110.0f});

	AGeomRayIntersectResult ray;
	CHECK(instance->FindRayIntersect(TVector3(12.0f, 0.0f, -9.0f), TVector3(0.0f, 0.0f, 1.0f), 20.0f, ray));
	AGeomRayIntersectResult missed;
	CHECK_FALSE(instance->FindRayIntersect(TVector3(10.0f, 0.0f, -9.0f), TVector3(0.0f, 0.0f, 1.0f), 20.0f, missed));
	AGeomIntersectResult result;
	const AGeom near(&sphere, At(13.5f, 0.0f, 0.0f));
	const AGeom far(&sphere, At(9.5f, 0.0f, 0.0f));
	CHECK(instance->FindIntersect(&near, result));
	AGeomIntersectResult none;
	CHECK_FALSE(instance->FindIntersect(&far, none));
}

TEST_CASE_FIXTURE(Fixture, "AGeomTemplate: shapes follow their bones")
{
	Toshi::TCStringPool pool(4, 4);
	APrim::InitialiseAllPrimStatics();
	const std::unique_ptr<AAnimatableObject> object(
	    AAnimatableObject::LoadAnimatableObject("hat", AFadeDist::TYPE_COUNT, false));
	REQUIRE(object->GetModelInstance() != nullptr);
	{
		const APrimSphere sphere(0.25f);
		AGeomTemplate geomTemplate;
		auto* neck = new AGeom(&sphere, At(0.0f, 0.5f, 0.0f));
		neck->SetName(pool.Get("Throat"));
		auto* lost = new AGeom(&sphere, At(0.0f, 7.0f, 0.0f));
		geomTemplate.AddBoneGeom(neck, pool.Get("neck"));
		geomTemplate.AddBoneGeom(lost, pool.Get("Tail")); // no such bone
		const std::unique_ptr<AGeomTemplateInstance> instance(geomTemplate.CreateInstance(object.get()));

		ShapeList before;
		instance->Traverse(before, At(0.0f, 0.0f, 0.0f));
		CHECK(before.geoms == std::vector<const AGeom*>{neck, lost, instance.get()});
		CHECK(before.x == std::vector<float>{0.0f, 0.0f, 0.0f});

		// The bone is at (1, 0, 0) in the model, whose axes are turned by half a turn around (0, 1, -1).
		instance->UpdateGeom();
		ShapeList after;
		instance->Traverse(after, At(0.0f, 0.0f, 0.0f));
		REQUIRE(after.x.size() == 3);
		CHECK(after.x[0] == doctest::Approx(-1.0f));
		CHECK(after.x[1] == 0.0f);

		// Rays find the shape at its bone, other shapes where it is in the template, as in the original.
		AGeomRayIntersectResult hit;
		CHECK(instance->FindRayIntersect(TVector3(-1.0f, 0.5f, -5.0f), TVector3(0.0f, 0.0f, 1.0f), 10.0f, hit));
		AGeomRayIntersectResult missed;
		CHECK_FALSE(instance->FindRayIntersect(TVector3(0.0f, 0.5f, -5.0f), TVector3(0.0f, 0.0f, 1.0f), 10.0f, missed));
		const AGeom atBone(&sphere, At(-1.0f, 0.5f, 0.0f));
		const AGeom atTemplate(&sphere, At(0.0f, 0.5f, 0.0f));
		AGeomIntersectResult contact;
		CHECK_FALSE(instance->FindIntersect(&atBone, contact));
		CHECK(instance->FindIntersect(&atTemplate, contact));

		const AGeomTemplateInstance copy(*instance);
		ShapeList copied;
		copy.Traverse(copied, At(0.0f, 0.0f, 0.0f));
		CHECK(copied.x == after.x);
	}
}

TEST_CASE("AGeomTemplateInstance::BoneGeomInstance: copies")
{
	const Toshi::TCStringPool pool(4, 4);
	const APrimSphere sphere(1.0f);
	const AGeom geom(&sphere, At(1.0f, 0.0f, 0.0f));
	AGeomTemplateInstance::BoneGeomInstance instance(&geom, 3);
	instance.SetTransform(At(5.0f, 0.0f, 0.0f));
	AGeomTemplateInstance::BoneGeomInstance other;
	CHECK(other.GetGeom() == nullptr);
	other = instance;
	CHECK(other.GetGeom() == &geom);
	CHECK(other.GetTranslate().x == 5.0f);
	const AGeomTemplateInstance::BoneGeomInstance copy(instance);
	CHECK(copy.GetGeom() == &geom);
	CHECK(copy.GetTranslate().x == 5.0f);
	ShapeList shapes;
	copy.Traverse(shapes, At(10.0f, 0.0f, 0.0f));
	CHECK(shapes.geoms == std::vector<const AGeom*>{&geom});
	CHECK(shapes.x == std::vector<float>{16.0f});
}
