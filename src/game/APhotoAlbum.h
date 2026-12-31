#pragma once

#include "common/layout.h"
#include "game/AParkStatistics.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{
class TTextureResource;
class TVector2;
} // namespace Toshi

class APhotoAnalyser;
class ASaveData;

namespace jpog
{
struct PhotoAlbumAccess;
} // namespace jpog

// The player's photos of dinosaurs, and those that the mission asks for (SimJP.exe). Photos have numbers from 1.
class APhotoAlbum : public Toshi::TObject
{
	friend struct jpog::PhotoAlbumAccess;
	JPOG_DECLARE_GAME_CLASS()

public:
	enum DinoImageState : int // what a dinosaur does in a photo; our names
	{
		DINO_IMAGE_IDLE,
		DINO_IMAGE_DRINKING,
		DINO_IMAGE_EATING,
		DINO_IMAGE_VIOLENT,
		DINO_IMAGE_PLAYING,
		DINO_IMAGE_HUNTING,
		DINO_IMAGE_SLEEPING
	};

	// Dinosaurs of a species that did the same in a photo. The names of the members and functions of these three
	// classes are ours, after the saved games.
	class DinoSeen : public Toshi::TObject, public Toshi::TNodeList<DinoSeen>::TNode
	{
		JPOG_DECLARE_GAME_CLASS()

	public:
		bool Deserialise(ASaveData& data);

		Toshi::TPCString m_sDinoName;
		Toshi::TPCString m_sDinoState; // a name of ADrivesEnumeration, or "CarnivoreHunting", "HerbivoreHunting"
		DinoImageState m_eDinoState = DINO_IMAGE_IDLE; // the original leaves it undefined
		int m_iCount = 0;
	};

	// Photos that the mission asks for.
	class DinoRequirementNode : public Toshi::TObject, public Toshi::TNodeList<DinoRequirementNode>::TNode
	{
		JPOG_DECLARE_GAME_CLASS()

	public:
		bool Deserialise(ASaveData& data);

		Toshi::TPCString m_sDinoName;
		Toshi::TPCString m_sDinoState;
		int m_iRequiredCount = 1000;
		int m_iCurrentCount = 0;
		bool m_bRequiresState = false;
		bool m_bRequirementsMet = false;
	};

	class APhoto : public Toshi::TObject, public Toshi::TNodeList<APhoto>::TNode
	{
		JPOG_DECLARE_GAME_CLASS()

	public:
		APhoto();
		~APhoto() override;

		bool Deserialise(ASaveData& data);

		// 128x128 pixels, 32 bits each.
		void CreateTexture(void* pixels);
		void DestroyTexture();

		void AddDinosaur(const Toshi::TCString& species, const Toshi::TCString& state, DinoImageState imageState);
		// Whether it is in the photo and how many of it, -1 if there are none. The last one leaves the count at 0 then.
		bool HasDinosaur(const Toshi::TCString& species, int& count);
		bool HasDinosaur(const Toshi::TCString& species, const Toshi::TCString& state, int& count);
		bool HasDinosaur(DinoImageState state, int& count);

		Toshi::TNodeList<DinoSeen> m_oDinosInScene;
		float m_fPhotoScore = 0.0f;
		int m_iPrice = 0;
		int m_iTextureID = -1; // of the GUI's texture factory
		int m_iPhotoID = -1;
		bool m_bSaveable = false;
		Toshi::TTextureResource* m_pTexture = nullptr;
	};

	APhotoAlbum();
	~APhotoAlbum() override;

	bool Create();

	// Saved games only keep the scores of this quarter.
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	bool CreateNewPhoto(int& photo); // gives its number
	void AnalyseTakenPhoto(const Toshi::TVector2& position, const Toshi::TVector2& direction,
	                       const float& fieldOfView); // the current one
	void AddDinosaurToCurrentPhoto(const Toshi::TCString& species, const Toshi::TCString& state,
	                               DinoImageState imageState);
	APhoto* GetCurrentPhoto(); // the last one, or null
	int PhotoCount();
	int MaxPhotoCount();
	void SetMaxPhotoCount(const int& count);
	void ResetAlbum(bool isDeletedNow); // otherwise by RunScheduledDeletions

	// Photos are deleted later, as widgets may still show them.
	bool ScheduleDeletePhoto(const int& photo);
	void RunScheduledDeletions();

	void CacheAllPhotosTextures(); // these two only remember it
	bool TexturesAreCached();
	short GetPhotoTextureID(const int& photo, bool); // -1 if there is none

	float GetPhotoCost(const int& photo);
	void SetPhotoPrice(const int& photo, const int& price);
	float GetPhotoScore(const int& photo);
	bool IsPhotoMarkedAsSaveable(const int& photo);
	void SetSaveable(const int& photo, bool isSaveable);

	int GetAccumulatedPhotoScores(); // the prices of all without the penalty
	void AdjustPenalty(const float& amount, bool isLess);
	void ResetPenalty();
	const float& GetPenalty();
	const int& GetObjectiveScore();
	void SetObjectiveScore(const int& score);
	void AddPlayerRewardScore(const int& score); // the best one of a quarter can win a prize

	// Photos that the mission asks for.
	bool AddPhotoObjective(const Toshi::TCString& species, const int& count);
	bool AddPhotoObjective(const Toshi::TCString& species, const Toshi::TCString& state, const int& count);
	bool RemovePhotoObjective(const Toshi::TCString& species); // with any state
	bool RemovePhotoObjective(const Toshi::TCString& species, const Toshi::TCString& state);
	bool HasMetRequirements();
	// How many dinosaurs of a kind are in the photos; the first only looks at those from `first` to `last` (from 0; -1
	// for all). The species "_ignore_type_" stands for any.
	bool HasTakenPhotoOfDinosaurType(const Toshi::TCString& species, int& count, int first, int last);
	bool HasTakenPhotoOfDinosaurType(const Toshi::TCString& species, const Toshi::TCString& state, int& count);
	bool HasTakenPhotoOfDinosaur(DinoImageState state, int& count);

	APhotoAnalyser* GetPhotoAnalyser();
	bool IsPhotoAlbumDialogEnabled();
	void SetEnablePhotoAlbumDialog(bool isEnabled);

private:
	enum Flags // our names
	{
		FLAG_NOT_CACHED = 1,
		FLAG_SCORE_CHANGED = 2
	};

	static bool TSTDCALL OnQuarterlyUpdate(APhotoAlbum* album, AParkStatistics* statistics,
	                                       AParkStatistics::ParkStatisticsEvent* event);
	APhoto* GetPhotoFromIndex(const int& photo);
	void CheckPhotoReward();
	void FreeCachedPhotoTextures();
	void SetPhotoScore(const float& score, const int& photo);

	int m_iMaxPhotos = 10;
	int m_iPhotosStored = 0;
	Toshi::TNodeList<APhoto> m_oPhotos;
	Toshi::TNodeList<APhoto> m_oDeletedPhotos;
	APhotoAnalyser* m_pAnalyser;
	int m_iNoTextureID = -1;
	int m_iAccumulatedScore = 0;
	int m_iObjectiveScore = 0;
	unsigned int m_uiFlags : 8 = FLAG_NOT_CACHED | FLAG_SCORE_CHANGED;
	Toshi::TNodeList<DinoRequirementNode> m_oRequirements;
	float m_fPenaltyScore = 0.0f;
	bool m_bDialogEnabled = true;
	Toshi::TArray<int> m_oRewardScores{10, 0};
	Toshi::TListener<APhotoAlbum, AParkStatistics, AParkStatistics::ParkStatisticsEvent> m_oStatisticsListener;
};

JPOG_ASSERT_SIZE(APhotoAlbum::DinoSeen, 0x20);
JPOG_ASSERT_SIZE(APhotoAlbum::DinoRequirementNode, 0x24);
JPOG_ASSERT_SIZE(APhotoAlbum::APhoto, 0x38);
JPOG_ASSERT_SIZE(APhotoAlbum, 0x7C);
