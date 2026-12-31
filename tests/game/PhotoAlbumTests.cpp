#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ADinoAnalyserComponent.h"
#include "game/AFadeDist.h"
#include "game/AParam.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAlbumDialog.h"
#include "game/APhotoAnalyser.h"
#include "game/APhotoAnalyserDialog.h"
#include "game/JeepPark.h"
#include "game/OriginalSaves.h"
#include "game/SpeciesGui.h"
#include "toshi/kernel/math/TVector2.h"

#include <doctest/doctest.h>
#include <string>

using Toshi::TCString;
using Toshi::TVector2;
using Toshi::TVector3;

namespace jpog
{

struct PhotoAlbumAccess
{
	static void EndQuarter(APhotoAlbum& album) { album.CheckPhotoReward(); }
};

} // namespace jpog

namespace
{

constexpr const char* ALBUM = "APhotoAlbumDialog";
constexpr const char* RESULT = "APhotoAnalyserPopup";

int TakePhoto(APhotoAlbum& album, int price)
{
	int photo = 0;
	CHECK(album.CreateNewPhoto(photo));
	album.SetPhotoPrice(photo, price);
	return photo;
}

AParams MakeParams(const char* name, const AParam& value)
{
	AParams params(2);
	params.SetParam(0, TCString(name));
	params.SetParam(1, value);
	return params;
}

std::string GetDialogs()
{
	using jpog::test::GuiSystem;
	const auto label = [](const std::string& name) { return GuiSystem::Widget("PGUIDialog", name.c_str(), "Label"); };
	const auto button = [](const char* name) { return GuiSystem::Widget("PGUIPushButton", name, "Button"); };
	std::string text = GuiSystem::Style("Slider", "PGUISliderBar") + GuiSystem::Style("Button", "PGUIPushButton") +
	                   "[texturesections]\nBlankBlack\tPictures\t0\t0\t10\t10\t0\tfalse\tfalse\tfalse;\n\n" +
	                   GuiSystem::Dialog(ALBUM) + label("PhotoTextureIcon") + label("PriceLabel") +
	                   GuiSystem::Widget("PGUISliderBar", "PhotoScroller", "Slider") + button("DeleteButton") +
	                   button("ResetButton") + "}\n" + GuiSystem::Dialog(RESULT) + label("Penalty") +
	                   label("TotalScore") + button("OkButton") + button("AlbumButton");
	for (int i = 1; i <= 12; ++i)
		text += label("PhotoLabel" + std::to_string(i)) + label("PhotoScore" + std::to_string(i));
	return text;
}

struct PhotoGui : jpog::test::SpeciesGui
{
	PhotoGui() : SpeciesGui(GetDialogs(), Texts{}), album(*AParkManager::GetPhotoAlbum())
	{
		album.SetMaxPhotoCount(12);
		for (const int price : {10, 20, 30})
			TakePhoto(album, price);
	}

	bool IsEnabled(const char* button) const { return Find(ALBUM, button).IsState(Toshi::TGUIWidget::STATE_ENABLED); }
	PGUISliderBar& GetSlider() const { return static_cast<PGUISliderBar&>(Find(ALBUM, "PhotoScroller")); }

	APhotoAlbum& album;
};

} // namespace

TEST_SUITE("photo album")
{
	TEST_CASE("the photos and their prices")
	{
		jpog::test::SpeciesPark park;
		park.AddConstants("SafariMaxPhotos = 12; ", "");
		APhotoAlbum album;
		CHECK(album.MaxPhotoCount() == 12);
		CHECK(album.GetCurrentPhoto() == nullptr);
		CHECK(TakePhoto(album, 100) == 1);
		CHECK(TakePhoto(album, 50) == 2);
		CHECK(TakePhoto(album, 7) == 3);
		CHECK(album.GetPhotoCost(2) == 50.0f);
		CHECK(album.GetAccumulatedPhotoScores() == 157);
		album.AdjustPenalty(25.0f, false);
		CHECK(album.GetAccumulatedPhotoScores() == 132);
		album.AdjustPenalty(5.0f, true);
		CHECK(album.GetPenalty() == 20.0f);
		album.ResetPenalty();
		CHECK(album.GetPhotoTextureID(1, true) == -1); // no picture
		CHECK(album.GetPhotoTextureID(4, true) == -1);

		CHECK(album.ScheduleDeletePhoto(2));
		CHECK(album.ScheduleDeletePhoto(0));
		CHECK(album.ScheduleDeletePhoto(3));
		CHECK(album.PhotoCount() == 2);
		CHECK(album.GetPhotoCost(2) == 7.0f);
		CHECK(album.GetAccumulatedPhotoScores() == 107);
		album.SetSaveable(1, true);
		CHECK(album.IsPhotoMarkedAsSaveable(1));
		CHECK_FALSE(album.IsPhotoMarkedAsSaveable(2));
		album.ResetAlbum(false);
		CHECK(album.PhotoCount() == 0);
		album.RunScheduledDeletions();
	}

	TEST_CASE("what is in the photos")
	{
		jpog::test::SpeciesPark park;
		APhotoAlbum album;
		TakePhoto(album, 1);
		album.AddDinosaurToCurrentPhoto("raptor", "Eat", APhotoAlbum::DINO_IMAGE_EATING);
		album.AddDinosaurToCurrentPhoto("Raptor", "eat", APhotoAlbum::DINO_IMAGE_EATING);
		album.AddDinosaurToCurrentPhoto("steg", "Eat", APhotoAlbum::DINO_IMAGE_EATING);
		TakePhoto(album, 1);
		album.AddDinosaurToCurrentPhoto("raptor", "Drink", APhotoAlbum::DINO_IMAGE_DRINKING);

		int count = 0;
		CHECK(album.HasTakenPhotoOfDinosaurType("RAPTOR", count, 0, -1));
		CHECK(count == 3);
		CHECK(album.HasTakenPhotoOfDinosaurType("raptor", count, 1, 1));
		CHECK(count == 1);
		CHECK_FALSE(album.HasTakenPhotoOfDinosaurType("steg", count, 1, -1));
		CHECK(count == 0);
		CHECK(album.HasTakenPhotoOfDinosaurType("raptor", "eat", count));
		CHECK(count == 2);
		CHECK(album.HasTakenPhotoOfDinosaurType("_ignore_type_", "eat", count));
		CHECK(count == 3);
		CHECK(album.HasTakenPhotoOfDinosaur(APhotoAlbum::DINO_IMAGE_DRINKING, count));
		CHECK(count == 1);
		CHECK_FALSE(album.HasTakenPhotoOfDinosaur(APhotoAlbum::DINO_IMAGE_SLEEPING, count));

		CHECK(album.HasMetRequirements());
		album.AddPhotoObjective("raptor", 3);
		CHECK(album.HasMetRequirements());
		album.AddPhotoObjective("raptor", "Drink", 2);
		CHECK_FALSE(album.HasMetRequirements());
		album.RemovePhotoObjective("raptor", "Eat");
		CHECK_FALSE(album.HasMetRequirements());
		album.RemovePhotoObjective("Raptor", "drink");
		CHECK(album.HasMetRequirements());
		album.AddPhotoObjective("trex", 1);
		album.AddPhotoObjective("trex", "Eat", 1);
		CHECK_FALSE(album.HasMetRequirements());
		album.RemovePhotoObjective("trex");
		CHECK(album.HasMetRequirements());
	}

	TEST_CASE("the best photo of a quarter")
	{
		jpog::test::SpeciesPark park;
		park.AddConstants("", "SafariPhotoRewardScore = 200; SafariPhotoRewardMinCash = 1000; "
		                      "SafariPhotoRewardMaxCash = 5000; ");
		APhotoAlbum& album = *AParkManager::GetPhotoAlbum();
		const int money = AParkManager::GetPlayerInfo()->GetPlayerMoney();
		const auto endQuarter = [&]
		{
			jpog::PhotoAlbumAccess::EndQuarter(album);
			return AParkManager::GetPlayerInfo()->GetPlayerMoney() - money;
		};
		album.AddPlayerRewardScore(200);
		CHECK(endQuarter() == 0);
		CHECK(jpog::test::g_aEvents.empty());
		album.AddPlayerRewardScore(100);
		album.AddPlayerRewardScore(250);
		album.AddPlayerRewardScore(30);
		CHECK(endQuarter() == 2000);
		REQUIRE(jpog::test::g_aEvents.size() == 1);
		CHECK(jpog::test::g_aEvents[0] >= 0x8B);
		CHECK(jpog::test::g_aEvents[0] <= 0x8D);
		CHECK(endQuarter() == 2000); // they are gone
		album.AddPlayerRewardScore(10000);
		CHECK(endQuarter() == 7000);
	}

	TEST_CASE("saved games")
	{
		jpog::test::SpeciesPark park;
		APhotoAlbum album;
		album.AddPlayerRewardScore(12);
		album.AddPlayerRewardScore(3);
		APhotoAlbum other;
		TakePhoto(other, 1);
		const std::string text = jpog::test::CheckSaved(album, other);
		CHECK(text.find("NumElements = 2") != std::string::npos);
		CHECK(other.PhotoCount() == 0);
		const int count = jpog::test::CheckOriginalSaves(
		    "APhotoAlbum", [&](ASaveData& data) { album.Deserialise(data); },
		    [&](ASaveData& data) { album.Serialise(data); });
		if (std::filesystem::exists(std::filesystem::path(JPOG_ORIGINAL_DIR) / "Data/Missions/Islands"))
			CHECK(count > 0);
	}

	TEST_CASE("the settings of missions")
	{
		jpog::test::SpeciesPark park;
		APhotoAlbum album;
		APhotoAnalyser& analyser = *album.GetPhotoAnalyser();
		CHECK(analyser.GetParentAlbum() == &album);
		CHECK(analyser.GetAccumlatedWeights() == doctest::Approx(1.0f));
		AParams weights(5);
		weights.SetParam(0, TCString("weights"));
		for (int i = 1; i <= 4; ++i)
			weights.SetParam(i, i);
		AParams variables;
		analyser.SetParam(weights, variables);
		CHECK(analyser.GetAccumlatedWeights() == 10.0f);
		analyser.SetParam(MakeParams("Multiplier", 50), variables);
		auto& dinosaurs = const_cast<ADinoAnalyserComponent&>(analyser.GetDinoAnalyser());
		CHECK(dinosaurs.GetScoreMultiplier() == 50.0f);
	}

	TEST_CASE("points for dinosaurs")
	{
#if JPOG_TEST_TERRAIN
		jpog::test::JeepPark park("10.0",
		                          "BoundingGeometry { Body { PrimType = \"ePrimSphere\"; Position = { 0.0, 0.0, 0.0 }; "
		                          "Rotation = { 0.0, 0.0, 0.0, 1.0 }; Radius = 1.0; } }\n");
		AFadeDist::LoadFadeData(0); // no constants: 0 for all
		ACamera& camera = *park.cameras.m_pCameras->GetActiveCamera();
		camera.SetFocalPoint(TVector3(30.0f, 0.0f, 60.0f), false);
		TVector3 facing;
		camera.GetFacing(facing);
		const TVector3 position = camera.GetPosition();
		const TVector3 ahead = position + facing * 20.0f;
		const auto create = [&](const char* species, const TVector3& where) -> TestDinosaur&
		{
			TestDinosaur& dinosaur = park.Create(species, where);
			dinosaur.GetAnimatableObject()->SetTranslateDirect(where); // as an update does
			dinosaur.RefreshCollisionGeom();
			dinosaur.GetAnimatableObject()->SetVisible(true);
			return dinosaur;
		};
		TestDinosaur& raptor = create("raptor", ahead);
		create("steg", position - facing * 20.0f);

		APhotoAlbum& album = *AParkManager::GetPhotoAlbum();
		const TVector2 place(position.x, position.z);
		const TVector2 direction(facing.x, facing.z);
		const auto takePhoto = [&]
		{
			TakePhoto(album, 0);
			album.AnalyseTakenPhoto(place, direction, 1.0f);
			return album.GetPhotoScore(album.PhotoCount());
		};
		CHECK(takePhoto() == 0.0f); // too far away
		park.AddConstants("LOW_DinoFadeNearDistance = 100; ", "");
		AFadeDist::LoadFadeData(0);
		const float score = takePhoto();
		CHECK(score > 0.0f);
		int count = 0;
		CHECK(album.HasTakenPhotoOfDinosaurType("raptor", count, 0, -1));
		CHECK(count == 1);
		CHECK_FALSE(album.HasTakenPhotoOfDinosaurType("steg", count, 0, -1));
		const auto& infos = album.GetPhotoAnalyser()->GetDinoAnalyser().GetDinoScoreArray();
		REQUIRE(infos.GetNumElements() == 1);
		CHECK(static_cast<float>(infos[0].iScore) == score);
		CHECK(infos[0].iCount == 1);

		// Only carnivores: a steg in front doesn't count. The least is 3.
		AParams variables;
		album.GetPhotoAnalyser()->SetParam(MakeParams("AddBias", TCString("Violence")), variables);
		album.GetPhotoAnalyser()->SetParam(MakeParams("Multiplier", 0), variables);
		create("steg", ahead);
		CHECK(takePhoto() == 3.0f);
		CHECK_FALSE(album.HasTakenPhotoOfDinosaurType("steg", count, 0, -1));
		raptor.GetAnimatableObject()->SetVisible(false);
		CHECK(takePhoto() == 0.0f);
		park.AddConstants("LOW_DinoFadeNearDistance = 0; ", "");
		AFadeDist::LoadFadeData(0);
#endif
	}

	TEST_CASE("the dialog of the album")
	{
		PhotoGui park;
		park.GetDialog<APhotoAlbumDialog>().AttachPhotoAlbum(&park.album);
		park.Open<APhotoAlbumDialog>();
		CHECK(park.GetText(ALBUM, "PriceLabel") == "10");
		CHECK(park.GetSlider().GetMaximumValue() == 3.0f);
		park.GetSlider().SetCurrentValue(2.0f);
		Toshi::TGUIValueChangeEvent change(2);
		park.GetSlider().GetValueEmitter()->Throw(&change);
		CHECK(park.GetText(ALBUM, "PriceLabel") == "20");
		park.Press(ALBUM, "DeleteButton");
		CHECK(park.album.PhotoCount() == 2);
		CHECK(park.GetText(ALBUM, "PriceLabel") == "30");
		CHECK(park.GetSlider().GetMaximumValue() == 2.0f);
		for (int i = 0; i < 3; ++i)
			park.GetDialog<APhotoAlbumDialog>().OnUpdate(0.1f);
		park.Press(ALBUM, "DeleteButton");
		CHECK(park.GetText(ALBUM, "PriceLabel") == "10");
		CHECK(park.IsEnabled("DeleteButton"));
		park.Press(ALBUM, "ResetButton");
		CHECK(park.album.PhotoCount() == 0);
		CHECK(park.GetText(ALBUM, "PriceLabel") == "0");
		CHECK_FALSE(park.IsEnabled("DeleteButton"));
	}

	TEST_CASE("the dialog of the results")
	{
		PhotoGui park;
		park.album.AdjustPenalty(25.0f, false);
		park.Open<APhotoAnalyserDialog>();
		CHECK(park.GetText(RESULT, "PhotoScore1") == "10");
		CHECK(park.GetText(RESULT, "PhotoScore3") == "30");
		CHECK_FALSE(park.IsVisible(RESULT, "PhotoScore4"));
		CHECK(park.GetText(RESULT, "Penalty") == "25");
		CHECK(park.GetText(RESULT, "TotalScore") == "35");
		park.Press(RESULT, "AlbumButton");
		CHECK(park.IsShown<APhotoAlbumDialog>());
		park.GetState().RemoveSelf();
		park.Press(RESULT, "OkButton");
		CHECK(&park.GetState() == park.m_pState);
	}
}
