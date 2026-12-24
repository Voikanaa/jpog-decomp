#pragma once

// An animation system with two models: "dino" and "hat".

#include "game/AAnimatableObjectCreateData.h"
#include "game/AToshiAnimationSystem.h"
#include "game/TestGameKernel.h"
#include "game/TestUnit.h"
#include "game/UnitFiles.h"
#include "render/ModelFixtures.h"

#include <doctest/doctest.h>
#include <filesystem>

namespace jpog::test
{

struct AnimationFixture
{
	explicit AnimationFixture(const char* folderName) : folder(folderName)
	{
		SkeletonOptions options;
		options.boneNames[0] = "point01";
		options.boneNames[1] = "D";
		options.sequenceNames[0] = "idle_brth_lp";
		options.sequenceNames[1] = "walk_lp";
		const auto dino = MakeModel(MakeSkeleton(options));
		std::filesystem::create_directories(folder.Get() / "Data/Models");
		folder.Write("dino.tmd", dino);
		folder.Write("dino_hi.tmd", dino);
		folder.Write("hat.tmd", MakeModel(MakeSkeleton()));
		folder.Write("Data/Models/struct.tkl", MakeLibrary());
		SetGameFolder(folder.Get());
		REQUIRE(renderer.CreateSystemResources());
		system = new AToshiAnimationSystem();
		REQUIRE(system->OnCreate());
		REQUIRE(system->LoadKeyFrameLibrary(8));
		g_pAnimationSystem = system;
	}
	~AnimationFixture()
	{
		g_pAnimationSystem = nullptr;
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

	TemporaryFolder folder;
	TestGameKernel kernel;
	ModelRenderer renderer;
	AToshiAnimationSystem* system = nullptr;
};

} // namespace jpog::test
