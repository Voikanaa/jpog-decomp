#pragma once

#include "game/APhotoAnalyserComponent.h"
#include "game/DeclareClass.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TArray.h"

namespace Toshi
{
class TPlane;
class TVector3;
} // namespace Toshi

class AUnitDinosaur;

// Points for the dinosaurs in a photo, more for those that do something and for species without a photo (SimJP.exe).
class ADinoAnalyserComponent : public APhotoAnalyserComponent
{
	JPOG_DECLARE_GAME_CLASS()

public:
	class DinoInfo // the members' names are ours
	{
	public:
		Toshi::TLString sName;
		int iScore; // of all with the name
		int iCount;
	};

	ADinoAnalyserComponent();
	ADinoAnalyserComponent(float range, APhotoAnalyser* owner);
	~ADinoAnalyserComponent() override;

	// Also adds the dinosaurs to the current photo of the album.
	float DetermineScore(const Toshi::TVector2& position, const Toshi::TVector2& direction,
	                     const float& fieldOfView) override;
	// "FlashRange" with a distance, "AddBias" or "RemoveBias" with "Violence".
	void SetParam(const AParams& params, AParams& result) override;
	void LoadAnalyserSettings() override;

	const Toshi::TArray<DinoInfo>& GetDinoScoreArray() const; // of the last photo

private:
	enum Flags // our names
	{
		FLAG_VIOLENCE = 1, // only carnivores count, and most when they fight
		FLAG_2 = 2         // never used
	};

	enum ScoreBias // after the names in Data/PhtScore.ini; only four are used
	{
		BIAS_FULL_SCORE,
		BIAS_CHEW_OR_EAT,
		BIAS_HUNTING,
		BIAS_TERRITORY,
		BIAS_ATTACK_JEEP,
		BIAS_DINO_STRESSED,
		BIAS_NON_VIOLENT,
		BIAS_ALREADY_SEEN,
		BIAS_DINO_IDLE,
		BIAS_COUNT
	};

	static constexpr int PLANE_COUNT = 6;
	static constexpr int FLOAT_COUNT = 3;

	bool IsDinoDrinking(AUnitDinosaur* dinosaur);
	bool IsDinoEating(AUnitDinosaur* dinosaur);
	bool IsDinoViolent(AUnitDinosaur* dinosaur);
	bool IsDinoPlaying(AUnitDinosaur* dinosaur);
	bool IsDinoHunting(AUnitDinosaur* dinosaur);
	bool IsDinoSleeping(AUnitDinosaur* dinosaur);
	bool IsDinosaurVisible(AUnitDinosaur* dinosaur, Toshi::TPlane* planes);
	void AddDinoScoreInfo(Toshi::TLString& name, int score);
	// The sides of what the camera sees; everything between them is behind all of the planes.
	void CreateViewPlanes(Toshi::TPlane* planes, const Toshi::TVector3& position, float nearDistance, float farDistance,
	                      float fieldOfView, const Toshi::TVector3& up, const Toshi::TVector3& facing);

	unsigned int m_uiFlags = FLAG_2;
	float m_fFlashRange = 5.0f; // how near the flash disturbs a dinosaur
	Toshi::TArray<DinoInfo> m_oDinoScores{10, 0};

	static float sm_afScoreBias[BIAS_COUNT];
	static float sm_fRandomScoreScale;
	// Never used.
	static float sm_fFOVTolerance;
	static float sm_fFloatLife;
	static float sm_fFloatDriftRate;
	static Toshi::TVector3 sm_avFloatOffets[FLOAT_COUNT];
	static Toshi::TGUIColour sm_oFloatColour;
};

JPOG_ASSERT_SIZE(ADinoAnalyserComponent, 0x28);
