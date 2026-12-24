// Bones of a model that others can be attached to.

#include "game/ALocator.h"
#include "game/AModel.h"
#include "render/ModelFixtures.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TKeyframeLibrary.h"
#include "toshi/render/TScene.h"

#include <doctest/doctest.h>
#include <memory>
#include <string>

using Toshi::TVector3;

namespace
{

void CheckNear(const TVector3& value, float x, float y, float z)
{
	CHECK(value.x == doctest::Approx(x));
	CHECK(value.y == doctest::Approx(y));
	CHECK(value.z == doctest::Approx(z));
}

} // namespace

TEST_CASE("ALocator: bones of a model")
{
	AInstanceObj instance;
	instance.m_pInstance = nullptr;
	AInstanceNode node{};
	node.m_pInstanceObj = &instance;
	AModelInstanceData model;
	model.m_pInstanceNode = &node;
	CHECK(ALocator().GetID() == -1);

	const jpog::test::TemporaryFolder folder("jpog_locator_tests");
	folder.Write("model.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
	folder.Write("test.tkl", jpog::test::MakeLibrary());
	const jpog::test::LocalFiles files(folder.Get());
	jpog::test::ModelRenderer renderer;
	REQUIRE(renderer.CreateSystemResources());
	Toshi::TKeyframeLibrary* library = renderer.GetKeyframeLibraryManager().LoadLibrary("local:test.tkl");
	REQUIRE(library != nullptr);
	auto* scene = static_cast<Toshi::TScene*>(renderer.CreateResource(&Toshi::TScene::m_sClass, "scene", nullptr));
	scene->Create();
	auto* file =
	    static_cast<Toshi::TGFXFileObject*>(renderer.CreateResource(&Toshi::TGFXFileObject::m_sClass, "file", nullptr));
	char path[] = "local:model.tmd";
	REQUIRE(file->Create(path));
	instance.m_pInstance = file->CreateInstance("instance", scene);
	REQUIRE(instance.m_pInstance != nullptr);
	Toshi::TTransformObject* transform = instance.m_pInstance->GetTransformObject();
	transform->SetTranslate(TVector3(10.0f, 20.0f, 30.0f));

	ALocatorSet locators;
	model.m_pLocators = &locators;
	auto* root = new ALocator();
	auto* neck = new ALocator();
	auto* hat = new ALocator();
	root->SetLocator(&model, 0);
	neck->SetLocator(&model, 1);
	hat->SetLocator(&model, 2);
	CHECK(locators.AddLocator(*root));
	CHECK(locators.AddLocator(*neck));
	CHECK(locators.AddLocator(*hat));

	SUBCASE("places")
	{
		CHECK(neck->GetID() == 1);
		CHECK(std::string(neck->GetName()) == "Neck");
		CHECK(root->GetFlags() == 0);
		CHECK(neck->GetFlags() == ALocator::FLAG_POSITIVE_X);
		neck->ForceBoneUpdate();
		TVector3 vector;
		neck->GetTranslate(vector);
		CheckNear(vector, 11.0f, 20.0f, 30.0f);
		hat->GetTranslateTest(vector);
		CheckNear(vector, 12.0f, 20.0f, 30.0f);
		neck->GetForwardX(vector);
		CheckNear(vector, 1.0f, 0.0f, 0.0f);
		neck->GetForwardY(vector);
		CheckNear(vector, 0.0f, -1.0f, 0.0f);
		neck->GetForwardZ(vector);
		CheckNear(vector, 0.0f, 0.0f, 1.0f);

		// A quarter turn around y takes x to -z, and z to x.
		transform->SetQuat(Toshi::TQuaternion(0.0f, 0.70710678f, 0.0f, 0.70710678f));
		neck->GetTranslate(vector);
		CheckNear(vector, 10.0f, 20.0f, 29.0f);
		neck->GetForwardX(vector);
		CheckNear(vector, 0.0f, 0.0f, -1.0f);
		neck->GetForwardZ(vector);
		CheckNear(vector, 1.0f, 0.0f, 0.0f);
		Toshi::TQuaternion quaternion;
		neck->GetQuaternion(quaternion);
		CHECK(quaternion.y == doctest::Approx(0.70710678f));
		CHECK(quaternion.w == doctest::Approx(0.70710678f));
		TVector3 expected;
		Toshi::TQuaternion::RotateVector(expected, quaternion, Toshi::TQuaternion::VEC3_ZERO_ROTATION);
		neck->GetForward(vector);
		CheckNear(vector, expected.x, expected.y, expected.z);
		float angles[3];
		quaternion.GetEulerXYZ(angles); // tested with the kernel
		neck->GetEuler(vector);
		CheckNear(vector, angles[0], angles[1], angles[2]);
		Toshi::TMatrix44 matrix;
		neck->GetLocalMatrix(matrix);
		CHECK(matrix(3, 0) == doctest::Approx(1.0f));
		CHECK(matrix(3, 1) == 0.0f);

		Toshi::TGFXFileInstanceObject* shown = instance.m_pInstance;
		instance.m_pInstance = nullptr;
		neck->GetTranslate(vector);
		CheckNear(vector, 0.0f, 0.0f, 0.0f);
		neck->GetForward(vector);
		CheckNear(vector, 1.0f, 0.0f, 0.0f);
		neck->GetForwardY(vector);
		CheckNear(vector, 0.0f, 1.0f, 0.0f);
		instance.m_pInstance = shown;
	}
	SUBCASE("free and locked")
	{
		CHECK(locators.GetNumLocators() == 3);
		CHECK(locators.GetFreeLocator() == root);
		CHECK_FALSE(locators.AreAnyLocatorsLocked());
		CHECK(locators.LockLocator(*root));
		CHECK_FALSE(locators.LockLocator(*root));
		CHECK(root->IsLocked());
		CHECK(locators.AreAnyLocatorsLocked());
		CHECK(locators.GetNumLocators() == 3);
		CHECK(locators.GetNumFreeLocators() == 2);
		CHECK(locators.GetFreeLocatorList().Begin() == neck);
		CHECK(locators.GetLocator(0) == root);
		CHECK(locators.GetLocator(2) == hat);
		CHECK(locators.GetLocator(3) == nullptr);
		CHECK(locators.GetLocator("ROOT") == root);
		CHECK(locators.GetLocator("hat") == hat);
		CHECK(locators.GetLocator("tail") == nullptr);

		const TVector3 nearRoot(10.0f, 20.0f, 31.0f);
		CHECK(locators.GetClosestLocator(nearRoot) == root);
		CHECK(locators.GetClosestFreeLocator(nearRoot, 0) == neck);
		CHECK(locators.GetClosestFreeLocator(TVector3(13.0f, 20.0f, 30.0f), 0) == hat);
		hat->SetFlags(8);
		CHECK(locators.GetClosestFreeLocator(nearRoot, 8) == hat);
		CHECK(locators.GetClosestFreeLocator(nearRoot, 8 | 16) == nullptr);

		root->ReleaseLocator();
		root->ReleaseLocator(); // is free already
		CHECK_FALSE(root->IsLocked());
		CHECK(locators.GetNumFreeLocators() == 3);
		CHECK(locators.GetFreeLocatorList().Last() == root);

		locators.SetFlags(5);
		CHECK(locators.GetFlags(4));
		locators.ClearFlags(4);
		CHECK(locators.GetFlags(1));
		CHECK_FALSE(locators.GetFlags(5));
	}

	instance.m_pInstance->DestroyResource();
	renderer.FlushDyingResources();
	file->DestroyResource();
	scene->DestroyResource();
	renderer.FlushDyingResources();
	renderer.GetKeyframeLibraryManager().UnloadLibrary(library);
}
