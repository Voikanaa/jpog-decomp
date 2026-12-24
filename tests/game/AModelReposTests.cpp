// The models of the units: who shares an instance, who has one of their own, and which are kept for later.

#include "game/AModelRepos.h"
#include "game/UnitLink.h"
#include "render/ModelFixtures.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TGFXFileObject.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TGFXFileInstanceObject;
using Toshi::TRenderInterface;
using Toshi::TVector3;

namespace
{

struct Fixture
{
	Fixture() : folder("jpog_model_repos_tests")
	{
		const auto model = jpog::test::MakeModel(jpog::test::MakeSkeleton());
		folder.Write("raptor_adult.tmd", model);
		folder.Write("jeep.tmd", model);
		folder.Write("test.tkl", jpog::test::MakeLibrary());
		REQUIRE(renderer.CreateSystemResources());
		library = renderer.GetKeyframeLibraryManager().LoadLibrary("local:test.tkl");
		REQUIRE(library != nullptr);
	}
	~Fixture() { renderer.GetKeyframeLibraryManager().UnloadLibrary(library); }

	jpog::test::TemporaryFolder folder;
	jpog::test::LocalFiles files{folder.Get()};
	jpog::test::ModelRenderer renderer;
	Toshi::TKeyframeLibrary* library = nullptr;
};

// How many visible, free and main instances there are.
std::string Count(AModelRepos& repos)
{
	return std::to_string(repos.GetNumVisibleInstances()) + " " + std::to_string(repos.GetNumFreeInstances()) + " " +
	       std::to_string(repos.GetNumMainInstances());
}

} // namespace

TGFXFileInstanceObject* jpog::GetModelInstance(AAnimatableObject&)
{
	return nullptr;
}

TEST_CASE_FIXTURE(Fixture, "AModelRepos: loads each model once")
{
	AModelRepos repos;
	CHECK(repos.Create(AModelReposInitData()));
	AModel* raptor = repos.LoadModel("local:raptor_adult.tmd");
	REQUIRE(raptor != nullptr);
	CHECK(raptor->m_uiID == 2);
	CHECK(std::string(raptor->m_pFile->GetName()) == "ocal:rap"); // without the first character
	CHECK(repos.LoadModel("LOCAL:Raptor_adult.tmd") == raptor);
	CHECK(repos.LoadModel("local:missing.tmd") == nullptr);
	AModel* jeep = repos.LoadModel("local:jeep.tmd");
	REQUIRE(jeep != nullptr);
	CHECK(jeep->m_uiID == 3);
	CHECK(repos.GetModel(3u) == jeep);
	CHECK(repos.GetModel(4u) == nullptr);
	CHECK(repos.GetModel("local:jeep.tmd") == jeep);
	CHECK(Count(repos) == "0 0 0");

	AInstanceNode* node = repos.InstantiateModel(jeep, nullptr);
	CHECK(repos.UnloadAllUnusedModels());
	CHECK(repos.GetModel(2u) == nullptr);
	CHECK(repos.GetModel(3u) == jeep);
	repos.InstantiateVisibleModel(node);
	CHECK(repos.UnloadModel(3));
	CHECK_FALSE(repos.UnloadModel(3));
	delete node;
}

TEST_CASE_FIXTURE(Fixture, "AModelRepos: names of files and instances")
{
	AModelRepos repos;
	const auto name = [&](const char* path)
	{
		AModel* model = repos.LoadModel(path);
		REQUIRE(model != nullptr);
		TGFXFileInstanceObject* instance = repos.CreateNewModelInstanceDirect(model->m_uiID, nullptr);
		CHECK(instance->GetTransformObject()->Parent() ==
		      renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
		const std::string result = instance->GetName();
		repos.DestroyModelInstanceDirect(instance);
		return result;
	};
	CHECK(name("local:./raptor_adult.tmd") == "raptor1");
	CHECK(name("local:.\\jeep.tmd") == "jeep.tm2"); // the end without "_" is one short
	CHECK(repos.CreateNewModelInstanceDirect(99, nullptr) == nullptr);
	CHECK(Count(repos) == "0 0 0");
}

TEST_CASE_FIXTURE(Fixture, "AModelRepos: shares the hidden instance")
{
	AModelRepos repos;
	AModel* model = repos.LoadModel("local:jeep.tmd");
	REQUIRE(model != nullptr);
	CHECK(repos.InstantiateModel(nullptr, nullptr) == nullptr);
	AInstanceNode* first = repos.InstantiateModel(model, nullptr);
	AInstanceNode* second = repos.InstantiateModel(model, nullptr);
	AInstanceNode* third = repos.InstantiateModel(model, nullptr);
	CHECK(model->m_iUserCount == 3);
	CHECK(first->GetInstance() == second->GetInstance());
	CHECK(first->m_pParent == renderer.GetSystemResource(TRenderInterface::SYSRESOURCE_SCENE));
	CHECK(Count(repos) == "0 0 1");
	first->GetInstance()->SetVisible(true);
	repos.SetMainInstanceVisibilty();
	CHECK_FALSE(first->GetInstance()->IsVisibile());

	CHECK(repos.InstantiateVisibleModel(first) == first);
	CHECK(first->IsVisible());
	CHECK(first->GetInstance() != second->GetInstance());
	CHECK(repos.InstantiateVisibleModel(first) == first); // has one already
	CHECK(Count(repos) == "1 0 1");
	first->GetInstance()->SetVisible(true);

	SUBCASE("gives it back")
	{
		TGFXFileInstanceObject* own = first->GetInstance();
		repos.RemoveInvisibleModel(first);
		CHECK_FALSE(own->IsVisibile());
		CHECK(first->GetInstance() == second->GetInstance());
		CHECK(Count(repos) == "0 1 1");
		repos.RemoveInvisibleModel(first); // has none any more
		CHECK(Count(repos) == "0 1 1");
		repos.InstantiateVisibleModel(second);
		CHECK(second->GetInstance() == own); // the one that was kept
		CHECK(Count(repos) == "1 0 1");
	}
	SUBCASE("the last one takes the hidden instance")
	{
		TGFXFileInstanceObject* shared = third->GetInstance();
		repos.InstantiateVisibleModel(second);
		repos.InstantiateVisibleModel(third);
		CHECK(third->GetInstance() == shared);
		CHECK(Count(repos) == "3 0 0");
		repos.RemoveInvisibleModel(second);
		CHECK(Count(repos) == "2 0 1");
	}
	SUBCASE("users that leave")
	{
		repos.DeInstantiateModel(first, true);
		CHECK(Count(repos) == "0 1 1");
		repos.InstantiateVisibleModel(second);
		repos.DeInstantiateModel(third, true); // the last one that shares
		CHECK(Count(repos) == "1 1 0");
		first = repos.InstantiateModel(model, nullptr); // takes the kept one
		CHECK(Count(repos) == "1 0 1");
		repos.DeInstantiateModel(second, false);
		CHECK(Count(repos) == "0 0 1");
		repos.DeInstantiateModel(first, true);
		CHECK(Count(repos) == "0 0 0");
		CHECK(model->m_iUserCount == 0);
		return;
	}
	repos.UnloadAllModels();
	CHECK(repos.GetModel("local:jeep.tmd") == nullptr);
	delete first;
	delete second;
	delete third;
}

TEST_CASE_FIXTURE(Fixture, "AModelRepos: where the model's root is")
{
	AModelRepos repos;
	AModel* model = repos.LoadModel("local:jeep.tmd");
	REQUIRE(model != nullptr);
	CHECK_FALSE(repos.IsRootNodeSetup(nullptr));
	CHECK_FALSE(repos.IsRootNodeSetup(model));
	CHECK(repos.GetRootNodeOffset(model) == TVector3::VEC_ZERO);
	CHECK(repos.GetRootNodeRotOffset(nullptr) == TVector3::VEC_ZERO);
	CHECK_FALSE(repos.SetRootNodeOffset(nullptr, TVector3::VEC_POSX));
	CHECK_FALSE(repos.SetRootNodeRotOffset(nullptr, TVector3::VEC_POSX));
	CHECK(repos.SetRootNodeOffset(model, TVector3::VEC_POSZ));
	CHECK(repos.SetRootNodeOffset(model, TVector3::VEC_POSX));
	CHECK(repos.SetRootNodeRotOffset(model, TVector3::VEC_POSY));
	CHECK(repos.IsRootNodeSetup(model));
	CHECK(repos.GetRootNodeOffset(model) == TVector3::VEC_POSX);
	CHECK(repos.GetRootNodeRotOffset(model) == TVector3::VEC_POSY);
}
