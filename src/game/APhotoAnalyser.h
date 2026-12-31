#pragma once

#include "common/layout.h"
#include "game/DeclareClass.h"

namespace Toshi
{
class TVector2;
} // namespace Toshi

class ADinoAnalyserComponent;
class AParams;
class APhotoAlbum;
class APhotoAnalyserComponent;

// Gives photos points (SimJP.exe). It has a component for each thing that can be in them, but only the one for the
// dinosaurs counts.
class APhotoAnalyser : public Toshi::TObject
{
	JPOG_DECLARE_GAME_CLASS()

public:
	APhotoAnalyser();
	~APhotoAnalyser() override;

	// From the scripts of missions: "Weights" with four numbers, "Multiplier" with one, or something for the
	// components.
	virtual void SetParam(const AParams& arguments, AParams& variables);

	bool Initiliase(float range, APhotoAlbum* album); // the original's spelling
	float DeterminePhotoScore(const Toshi::TVector2& position, const Toshi::TVector2& direction,
	                          const float& fieldOfView);
	float GetAccumlatedWeights();
	void ReloadAllSettings();
	const ADinoAnalyserComponent& GetDinoAnalyser() const;
	APhotoAlbum* GetParentAlbum();

private:
	enum Component
	{
		COMPONENT_TERRAIN,
		COMPONENT_DINO,
		COMPONENT_TREE,
		COMPONENT_WILDLIFE,
		COMPONENT_COUNT
	};

	const float& GetAnalyserRange();
	void SetDefaultScoreWeights();
	void SetScoreWeightsFromConstants(); // does nothing

	APhotoAlbum* m_pAlbum = nullptr;
	float m_fRange = 56.0f;
	float m_afWeights[COMPONENT_COUNT] = {}; // the original leaves them undefined until Initiliase
	APhotoAnalyserComponent* m_apComponents[COMPONENT_COUNT] = {};
};

JPOG_ASSERT_SIZE(APhotoAnalyser, 0x2C);
