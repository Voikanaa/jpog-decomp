#pragma once

#include "game/AWeatherManager.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TTextureResource;
} // namespace Toshi

class ACloudParticles;

namespace jpog
{

struct SkyColours
{
	Toshi::TVector3 frontBottom;
	Toshi::TVector3 frontTop;
	Toshi::TVector3 backBottom;
	Toshi::TVector3 backTop;
};

} // namespace jpog

// The sky over the park (SimJP.exe), which the terrain's shader draws: good hardware blends two pictures, one for each
// kind of weather, and the rest has four colours.
class ASky : public Toshi::TObject
{
	JPOG_DECLARE_GAME_CLASS()

public:
	ASky();
	~ASky() override;

	void Create(float radius, float height, unsigned int pointsAround, unsigned int pointsUp);
	void Destroy();
	void Render();
	bool Update(float deltaTime);
	// With a length of 0 at once.
	void FadeToNewColour(float length, const Toshi::TVector3& frontBottom, const Toshi::TVector3& frontTop,
	                     const Toshi::TVector3& backBottom, const Toshi::TVector3& backTop,
	                     AWeatherManager::WEATHERTYPE weather);
	void ReadValsFromFile(); // does nothing

	float GetSkyRadius() const;
	ACloudParticles* GetClouds(); // always null: nothing creates them
	const Toshi::TVector3& GetFrontBotColour();
	const Toshi::TVector3& GetFrontTopColour();
	const Toshi::TVector3& GetBackBotColour();
	const Toshi::TVector3& GetBackTopColour();

private:
	void CreateStaticMeshes(int weather);
	void CreateStreamingMeshes();
	void RenderStreamingMeshes(const Toshi::TVector3& frontBottom, const Toshi::TVector3& frontTop,
	                           const Toshi::TVector3& backBottom, const Toshi::TVector3& backTop, int, float);
	void DestroyAllMeshes();
	void LoadTextures(AWeatherManager::WEATHERTYPE first, AWeatherManager::WEATHERTYPE second); // drops the others

	float m_fRadius = 0.0f;
	jpog::SkyColours m_oColours;
	jpog::SkyColours m_oNewColours;
	AWeatherManager::WEATHERTYPE m_eWeather = AWeatherManager::WEATHER_NORMAL;
	AWeatherManager::WEATHERTYPE m_eOldWeather = AWeatherManager::WEATHER_NORMAL;
	float m_fFadeLength = 0.0f;
	float m_fFadeTime = 0.0f;
	bool m_bIsFading = false;
	bool m_bLowQuality = false; // the pictures
	Toshi::TTextureResource* m_apTextures[AWeatherManager::NUM_WEATHERTYPES] = {};
};
