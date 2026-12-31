#pragma once

#include "toshi/kernel/strings/TCString.h"

class AParams;

// Rates photos of dinosaurs (SimJP.exe). Not written yet: only what finished code uses.
class APhotoAnalyser
{
public:
	void SetParam(const AParams& arguments, AParams& variables); // virtual in the original
};

// The player's photos of dinosaurs (SimJP.exe). Not written yet: only what finished code uses.
class APhotoAlbum
{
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

	class APhoto
	{
	public:
		bool HasDinosaur(const Toshi::TCString& species, int& count); // our name
	};

	bool IsPhotoAlbumDialogEnabled();
	void AdjustPenalty(const float& amount, bool isAdded);
	void ResetAlbum(bool);
	void SetMaxPhotoCount(const int& count);
	int PhotoCount();
	APhoto* GetCurrentPhoto();
	APhotoAnalyser* GetPhotoAnalyser();
	int GetAccumulatedPhotoScores();
	void SetObjectiveScore(const int& score);
	void CacheAllPhotosTextures();

	// Photos that the mission asks for.
	bool AddPhotoObjective(const Toshi::TCString& species, const int& count);
	bool AddPhotoObjective(const Toshi::TCString& species, const Toshi::TCString& state, const int& count);
	bool RemovePhotoObjective(const Toshi::TCString& species);
	bool RemovePhotoObjective(const Toshi::TCString& species, const Toshi::TCString& state);
	bool HasMetRequirements();
	bool HasTakenPhotoOfDinosaurType(const Toshi::TCString& species, int& count, int, int);
	bool HasTakenPhotoOfDinosaurType(const Toshi::TCString& species, const Toshi::TCString& state, int& count);
	bool HasTakenPhotoOfDinosaur(DinoImageState state, int& count);
};
