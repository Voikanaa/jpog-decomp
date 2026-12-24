// The models of the units: their animations, places, attachments and instances.

#include "game/AAnimatableObjectCreateData.h"
#include "game/AAnimationRef.h"
#include "game/AAnimationState.h"
#include "game/ALocator.h"
#include "game/AModelRepos.h"
#include "game/AOptions.h"
#include "game/AToshiAnimationSystem.h"
#include "game/TestGameKernel.h"
#include "game/UnitFiles.h"
#include "render/ModelFixtures.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/render/TGFXFileObject.h"

#include <doctest/doctest.h>
#include <filesystem>
#include <memory>
#include <string>

using Toshi::TCString;
using Toshi::TVector3;

namespace
{

void CheckNear(const TVector3& value, float x, float y, float z)
{
	CHECK(value.x == doctest::Approx(x));
	CHECK(value.y == doctest::Approx(y));
	CHECK(value.z == doctest::Approx(z));
}

struct Fixture
{
	Fixture()
	{
		jpog::test::SkeletonOptions options;
		options.boneNames[0] = "point01";
		options.boneNames[1] = "D";
		options.sequenceNames[0] = "idle_brth_lp";
		options.sequenceNames[1] = "walk_lp";
		const auto dino = jpog::test::MakeModel(jpog::test::MakeSkeleton(options));
		std::filesystem::create_directories(folder.Get() / "Data/Models");
		folder.Write("dino.tmd", dino);
		folder.Write("dino_hi.tmd", dino);
		folder.Write("hat.tmd", jpog::test::MakeModel(jpog::test::MakeSkeleton()));
		folder.Write("Data/Models/struct.tkl", jpog::test::MakeLibrary());
		jpog::test::SetGameFolder(folder.Get());
		REQUIRE(renderer.CreateSystemResources());
		system = new AToshiAnimationSystem();
		REQUIRE(system->OnCreate());
		REQUIRE(system->LoadKeyFrameLibrary(8));
	}
	~Fixture()
	{
		system->OnDestroy();
		delete system;
	}

	AModelInstanceData* MakeObject(const char* name, bool cached)
	{
		AAnimatableObjectCreateData data;
		data.SetModelName(name);
		data.SetModelSize(2.0f);
		data.SetWalkAnimSpeed(3.0f);
		data.SetCached(cached);
		data.SetFadeType(AFadeDist::TYPE_COUNT);
		return system->InstantiateNewModel(data, nullptr);
	}

	jpog::test::TemporaryFolder folder{"jpog_animation_system_tests"};
	TestGameKernel kernel;
	jpog::test::ModelRenderer renderer;
	AToshiAnimationSystem* system = nullptr;
};

} // namespace

TEST_CASE("AAnimationRef: values and lists")
{
	AAnimationState state;
	state.Create(OBJECT_ANIM_WALK);
	AAnimationRef animation(&state, 3, 0.5f, 2.0f, -1.0f, true, 9.0f, 0.1f, 0.2f, 4, 9.0f, 9.0f);
	CHECK(animation.m_pState == &state);
	CHECK(animation.m_uiID == 3);
	CHECK(animation.m_uiFlags == AAnimationRef::FLAG_NOTIFY);
	CHECK(animation.m_fWeight == 0.5f);
	CHECK(animation.m_fSpeed == 2.0f);
	CHECK(animation.m_fLoop == -1.0f);
	CHECK(animation.m_fBlendIn == 0.1f);
	CHECK(animation.m_fBlendOut == 0.2f);
	CHECK(animation.m_uiLinkedAnimation == 4);
	CHECK(animation.m_pBreakpoints == nullptr);

	Toshi::TNodeList<AAnimationRef> list;
	auto* first = new AAnimationRef();
	list.InsertTail(first);
	*first = animation; // stays in its list
	CHECK(first->List() == &list);
	CHECK(first->m_uiID == 3);
	const AAnimationRef copy(*first);
	CHECK(copy.List() == nullptr);
	CHECK(copy.m_pState == &state);

	AAnimRefPtr pointer;
	CHECK(pointer.m_pAnimation == nullptr);
	pointer.m_pAnimation = first;
	AAnimRefPtr other;
	other = pointer;
	CHECK(other.m_pAnimation == first);
}

TEST_CASE_FIXTURE(Fixture, "AToshiAnimationSystem: files")
{
	CHECK(system->LoadKeyFrameLibrary(0)); // has none
	CHECK(system->LoadKeyFrameLibrary(9)); // is there already
	CHECK_FALSE(system->LoadKeyFrameLibrary(10));
	CHECK(system->UnLoadKeyFrameLibrary(10));

	CHECK(system->PreCacheModel("dino"));
	CHECK_FALSE(system->PreCacheModel("missing"));
	CHECK(MakeObject("missing", true) == nullptr);
	AModel* model = system->GetModel("dino");
	REQUIRE(model != nullptr);
	CHECK(system->LoadModel("dino") == model);
	{
		AOptions options;
		options.PutOption("ModelQuality", 2);
		AModel* better = system->LoadModel("dino");
		REQUIRE(better != nullptr);
		CHECK(better->m_sName == "dino_hi.tmd");
		CHECK(system->LoadModel("hat") == system->GetModel("hat")); // has only one quality
	}
	CHECK(system->UnloadModel(model));
	CHECK(system->GetModel("dino") == nullptr);
	CHECK_FALSE(system->UnloadModel(nullptr));
}

TEST_CASE_FIXTURE(Fixture, "AToshiAnimationSystem: a new model")
{
	AModelInstanceData* model = MakeObject("dino", true);
	REQUIRE(model != nullptr);
	CHECK(model->m_fModelSize == 2.0f);
	CHECK(model->m_fWalkAnimSpeed == 3.0f);
	CHECK(model->m_uiFlags == 0x100208);

	ALocatorSet& locators = *model->m_pLocators;
	CHECK(locators.GetNumLocators() == 2); // not the hat
	CHECK(locators.GetFlags(ALocatorSet::FLAG_HAS_POINTS));
	REQUIRE(locators.GetLocator(0) != nullptr);
	CHECK((locators.GetLocator(0)->GetFlags() & ALocator::FLAG_POINT) != 0);
	REQUIRE(locators.GetLocator(1) != nullptr);
	CHECK((locators.GetLocator(1)->GetFlags() & ALocator::FLAG_POINT) == 0);

	AAnimatableObjectType* type = system->GetAnimationMapping("dino");
	REQUIRE(type != nullptr);
	REQUIRE(type->GetState(OBJECT_ANIM_WALK) != nullptr);
	CHECK(type->GetState(OBJECT_ANIM_WALK)->GetAnimationID("lp") == 2);
	CHECK(type->GetState(OBJECT_ANIM_RUN) == nullptr);
	CHECK(system->GetAnimationMapping("hat") == nullptr);

	// The bone "D" is one along x from the first one, and not turned.
	AModel* file = system->GetModel("dino");
	CheckNear(system->GetRootNodeOffset(file), 1.0f, 0.0f, 0.0f);
	CheckNear(system->GetRootNodeRotOffset(file), 0.0f, -Toshi::TMath::HALF_PI, 0.0f);
	CHECK(model->GetSequence()->GetModelInstance()->GetSkeletonInstance()->GetActiveAnimationCount() == 0);
	CHECK(system->DeInitialiseModel(model));
	CHECK(system->DeInitialiseModel(nullptr));
}

TEST_CASE_FIXTURE(Fixture, "AToshiAnimationSystem: animations")
{
	AModelInstanceData* model = MakeObject("dino", false);
	REQUIRE(model != nullptr);
	AAnimationState state;
	state.Create(OBJECT_ANIM_IDLE);
	AAnimationRef animation(&state, 1, 0.5f, 2.0f, -1.0f, false, 0.0f, 0.0f, 0.0f, 0, 0.0f, 0.0f);
	CHECK_FALSE(system->IsAnimationPlaying(animation, model));
	CHECK_FALSE(system->ModifyAnimationParams(animation, model));
	CHECK_FALSE(system->RemoveAnimation(animation, model));
	CHECK_FALSE(system->StopAnimation(animation, model));
	CHECK_FALSE(system->SetAnimTime(model, animation, 1.0f));
	CHECK(system->GetAnimTime(model, animation) == -1.0f);
	CHECK(system->GetAnimMaxTime(model, animation) == -1.0f);
	CHECK(system->GetAnimMaxTime(model, 1u) == -1.0f);
	TCString name;
	CHECK_FALSE(system->GetLastLockedPose(model, name));

	animation.m_uiFlags |= AAnimationRef::FLAG_LOCK_LAST_POSE;
	CHECK(system->AddAnimationControlled(animation, model));
	CHECK_FALSE(system->AddAnimationControlled(animation, model)); // plays already
	REQUIRE(animation.m_pAnimation != nullptr);
	Toshi::TAnimation& played = *animation.m_pAnimation;
	CHECK(played.GetSpeed() == 2.0f);
	CHECK(played.IsUpdateStateOnRemove());
	CHECK_FALSE(played.IsManaged());
	CHECK(system->GetLastLockedPose(model, name));
	CHECK(name == "idle_brth_lp");
	CHECK(system->IsAnimationPlaying(animation, model));
	CHECK(system->GetAnimMaxTime(model, animation) == 2.0f);
	CHECK(system->GetAnimMaxTime(model, 1u) == 2.0f);
	CHECK(system->SetAnimTime(model, animation, 1.5f));
	CHECK(system->GetAnimTime(model, animation) == 1.5f);
	CHECK(system->LockLastPose(false, &animation, model));
	CHECK_FALSE(played.IsUpdateStateOnRemove());

	animation.m_fSpeed = 3.0f;
	CHECK(system->SetAnimationParam(animation, ANIMATION_PARAM_SPEED, model));
	CHECK(played.GetSpeed() == 3.0f);
	played.SetMode(Toshi::TAnimation::MODE_ON);
	animation.m_fWeight = 0.25f;
	CHECK(system->SetAnimationParam(animation, ANIMATION_PARAM_WEIGHT, model));
	CHECK(played.GetWeight() == 0.25f);
	CHECK_FALSE(system->SetAnimationParam(animation, static_cast<ANIMATION_PARAM>(1), model));
	animation.m_fLoop = 1.0f;
	CHECK(system->SetAnimationParam(animation, ANIMATION_PARAM_LOOP, model));
	CHECK(played.IsManaged());

	SUBCASE("removed")
	{
		CHECK(system->RemoveAnimation(animation, model));
		CHECK(animation.m_uiFlags == AAnimationRef::FLAG_LOCK_LAST_POSE);
	}
	SUBCASE("stopped")
	{
		CHECK(system->StopAnimation(animation, model));
		CHECK(animation.m_uiFlags == (AAnimationRef::FLAG_LOCK_LAST_POSE | AAnimationRef::FLAG_STOPPED));
	}
	SUBCASE("blends out")
	{
		played.SetMode(Toshi::TAnimation::MODE_BLEND_OUT);
		CHECK_FALSE(system->IsAnimationPlaying(animation, model));
		CHECK((animation.m_uiFlags & AAnimationRef::FLAG_PLAYING) == 0);
	}
}

TEST_CASE_FIXTURE(Fixture, "AToshiAnimationSystem: places")
{
	AModelInstanceData* model = MakeObject("dino", false);
	REQUIRE(model != nullptr);
	Toshi::TTransformObject& transform = *model->GetSequence()->GetTransformObject();
	TVector3 vector;

	system->SetTranslateDirect(model, TVector3(1.0f, 2.0f, 3.0f));
	CHECK(model->m_oPosition == TVector3(1.0f, 2.0f, 3.0f));
	system->GetTranslateDirect(model, vector);
	CHECK(vector == TVector3(1.0f, 2.0f, 3.0f));
	system->SetScaleDirect(model, TVector3(4.0f, 5.0f, 6.0f));
	CHECK(transform.GetScale() == TVector3(4.0f, 5.0f, 6.0f));

	const Toshi::TQuaternion rotation(0.0f, 0.70710678f, 0.0f, 0.70710678f);
	system->SetQuatDirect(model, rotation);
	TVector3 expected;
	Toshi::TQuaternion::RotateVector(expected, rotation, Toshi::TQuaternion::VEC3_ZERO_ROTATION);
	CHECK(model->m_oDirection == expected);
	system->GetFacingDirect(model, vector);
	CHECK(vector == expected);

	system->SetEulerDirect(model, TVector3(0.0f, 0.0f, 0.0f));
	system->GetFacingDirect(model, vector);
	CHECK(vector == Toshi::TQuaternion::VEC3_ZERO_ROTATION);
	system->SetFacingDirect(model, TVector3(5.0f, 0.0f, 0.0f));
	CheckNear(transform.GetEuler(), Toshi::TMath::HALF_PI, 1.5f * Toshi::TMath::PI, 0.0f);

	// Every frame it goes to where the object is, upright and in its size.
	model->m_oDirection = TVector3(0.0f, 0.0f, 1.0f);
	model->m_oPosition = TVector3(7.0f, 8.0f, 9.0f);
	SUBCASE("follows")
	{
		CHECK(system->OnUpdate(0.1f));
		CHECK(transform.GetMode() == Toshi::TTransformData::MODE_MATRIX);
		CHECK(transform.GetMatrix()(0, 0) == -2.0f);
		CHECK(transform.GetMatrix()(2, 1) == -2.0f);
		system->GetTranslateDirect(model, vector);
		CHECK(vector == TVector3(7.0f, 8.0f, 9.0f));
		system->GetFacingDirect(model, vector);
		CheckNear(vector, -2.0f, 0.0f, 0.0f);
	}
	SUBCASE("has its own transform")
	{
		model->m_uiFlags |= AModelInstanceData::FLAG_OWN_TRANSFORM;
		system->OnUpdate(0.1f);
		CHECK(transform.GetMode() == Toshi::TTransformData::MODE_EULER);
	}
	SUBCASE("isn't updated")
	{
		system->SetUpdateModel(model, false);
		system->SetUpdateModel(model, false);
		CHECK((model->m_uiFlags & AModelInstanceData::FLAG_NOT_UPDATED) != 0);
		system->OnUpdate(0.1f);
		CHECK(transform.GetMode() == Toshi::TTransformData::MODE_EULER);
		system->SetUpdateModel(model, true);
		system->OnUpdate(0.1f);
		CHECK(transform.GetMode() == Toshi::TTransformData::MODE_MATRIX);
	}
}

TEST_CASE_FIXTURE(Fixture, "AToshiAnimationSystem: only visible models have an instance")
{
	AModelInstanceData* first = MakeObject("dino", true);
	AModelInstanceData* second = MakeObject("dino", true);
	REQUIRE(second != nullptr);
	AModelRepos& repos = *system->GetModelRepos();
	CHECK(first->GetSequence() == second->GetSequence());
	CHECK(repos.GetNumVisibleInstances() == 0);

	first->m_iMaterial = 3;
	system->SetVisible(first, true, false);
	CHECK(repos.GetNumVisibleInstances() == 0);
	system->Render();
	CHECK(repos.GetNumVisibleInstances() == 1);
	CHECK((first->m_uiFlags & AModelInstanceData::FLAG_HAS_INSTANCE) != 0);
	CHECK(first->GetSequence()->GetTransformObject()->GetScale() == TVector3(2.0f, 2.0f, 2.0f));
	signed char stages[4];
	first->GetSequence()->GetTextureStages(stages);
	CHECK(stages[0] == 2);
	CHECK(stages[1] == -1);

	system->SetVisible(second, true, true);
	CHECK(repos.GetNumVisibleInstances() == 2);
	CHECK(second->GetSequence()->IsVisibile());
	system->SetVisible(second->GetSequence(), false);
	CHECK_FALSE(second->GetSequence()->IsVisibile());
	system->SetVisible(first, false, true);
	CHECK(repos.GetNumVisibleInstances() == 1);

	system->DestroyAllModels();
	CHECK(system->GetModel("dino") == nullptr);
	CHECK(system->GetAnimationMapping("dino") == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "AToshiAnimationSystem: attached models")
{
	AModelInstanceData* parent = MakeObject("dino", false);
	AModelInstanceData* child = MakeObject("dino", false);
	REQUIRE(child != nullptr);
	system->SetVisible(parent, true, false);
	system->SetTranslateDirect(parent, TVector3(10.0f, 0.0f, 0.0f));
	Toshi::TTransformObject& transform = *child->GetSequence()->GetTransformObject();
	TVector3 position;

	ALocator* neck = parent->m_pLocators->GetLocator(1); // one along x
	SUBCASE("at the locator")
	{
		system->AttachUnit(parent, child, neck, nullptr, nullptr);
		system->UpdateAttachments();
		// The scheduler hasn't run yet: this is still the frame of new attachments.
		CHECK(transform.GetMode() != Toshi::TTransformData::MODE_MATRIX);
		kernel->Update();
		system->UpdateAttachments();
		system->GetTranslateDirect(child, position);
		CheckNear(position, 11.0f, 0.0f, 0.0f);
		CHECK(child->GetSequence()->IsVisibile());

		system->SetTranslateDirect(parent, TVector3(20.0f, 0.0f, 0.0f));
		system->UpdateAttachments(); // once per frame
		system->GetTranslateDirect(child, position);
		CheckNear(position, 11.0f, 0.0f, 0.0f);

		kernel->Update();
		system->SetNoTransformAttachedUnit(parent);
		system->UpdateAttachments();
		system->GetTranslateDirect(child, position);
		CheckNear(position, 11.0f, 0.0f, 0.0f);

		system->SetVisible(parent, false, false);
		system->UpdateAttachments();
		CHECK_FALSE(child->GetSequence()->IsVisibile());
		CHECK_FALSE(system->DetachChildUnit(child, child)); // another parent
		CHECK(system->DetachChildUnit(parent, child));
		CHECK_FALSE(system->DetachChildUnit(nullptr, child));
	}
	SUBCASE("with a locator and a transform of its own")
	{
		Toshi::TTransformObject offset;
		offset.SetTranslate(TVector3(0.0f, 5.0f, 0.0f));
		system->AttachUnit(parent, child, neck, nullptr, nullptr);
		system->AttachUnit(parent, child, neck, child->m_pLocators->GetLocator(1), &offset); // instead
		system->SetScaleDirect(child, TVector3(3.0f, 3.0f, 3.0f));
		kernel->Update();
		system->UpdateAttachments();
		system->GetTranslateDirect(child, position);
		CheckNear(position, 10.0f, 5.0f, 0.0f);
		CHECK(transform.GetMatrix()(0, 0) == doctest::Approx(3.0f));
		system->DeInitialiseModel(parent); // takes the attachment with it
		CHECK_FALSE(system->DetachChildUnit(nullptr, child));
	}
}
