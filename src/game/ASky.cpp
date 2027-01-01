#include "game/ASky.h"

#include "game/AOptionLogic.h"
#include "game/AOptions.h"
#include "game/StateLink.h"
#include "game/WeatherLink.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TTextureResource.h"

using namespace Toshi;
using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ASky, TObject)

namespace
{

const char* const TEXTURE_NAMES[AWeatherManager::NUM_WEATHERTYPES] = {"skynorm", "skyrainl", "skyrain", "skytorn",
                                                                      "skyheat"};

TTextureResource* LoadSkyTexture(const char* name, bool isLowQuality)
{
	auto* factory = static_cast<TTextureFactory*>(
	    jpog::GetRenderInterface()->GetSystemResource(TRenderInterface::SYSRESOURCE_TEXTUREFACTORY));
	TCString fileName;
	fileName.Format("Data/%s%s.dds", name, isLowQuality ? "_16" : "");
	return factory->CreateTextureFromFile(fileName, 0);
}

} // namespace

// The first colours are never seen.
ASky::ASky()
    : m_oColours{TVector3(1.0f, 1.0f, 1.0f), TVector3(1.0f, 0.0f, 0.0f), TVector3::VEC_ZERO,
                 TVector3(0.0f, 1.0f, 0.0f)},
      m_oNewColours(m_oColours)
{
	AOptionLogic logic;
	int depth = 0; // the original doesn't set it
	AOptionLogic::LMH quality = AOptionLogic::LMH_LOW;
	AOptions::GetOptions()->GetOption("ScreenDepth", depth);
	logic.GetOption(AOptionLogic::OPTION_TEXTUREQUALITY, quality);
	m_bLowQuality =
	    !jpog::GetRenderInterface()->Supports32BitTextures() || depth == 16 || quality != AOptionLogic::LMH_HIGH;
}

ASky::~ASky()
{
	DestroyAllMeshes();
	for (int i = 0; i < AWeatherManager::NUM_WEATHERTYPES; ++i)
	{
		jpog::SetSkyTexture(i, nullptr);
		if (m_apTextures[i] != nullptr)
			m_apTextures[i]->DestroyResource();
	}
}

// The original also computes the points of a dome, which it doesn't use.
void ASky::Create(float radius, float, unsigned int, unsigned int)
{
	m_fRadius = radius;
	for (int i = 0; i < AWeatherManager::NUM_WEATHERTYPES; ++i)
		jpog::SetSkyTexture(i, nullptr);
	CreateStaticMeshes(AWeatherManager::WEATHER_NORMAL);
}

void ASky::Destroy()
{
}

void ASky::Render()
{
	if (!m_bIsFading)
		return;
	const float share = m_fFadeTime / m_fFadeLength;
	if (jpog::HasSkyTextures())
	{
		jpog::BlendSkyTextures(m_eWeather, m_eOldWeather, share);
		return;
	}
	const auto mix = [share](const TVector3& from, const TVector3& to)
	{
		TVector3 colour;
		colour.Lerp(from, to, share);
		return colour;
	};
	RenderStreamingMeshes(
	    mix(m_oColours.frontBottom, m_oNewColours.frontBottom), mix(m_oColours.frontTop, m_oNewColours.frontTop),
	    mix(m_oColours.backBottom, m_oNewColours.backBottom), mix(m_oColours.backTop, m_oNewColours.backTop), 0, 0.0f);
}

bool ASky::Update(float deltaTime)
{
	if (!m_bIsFading)
		return true;
	m_fFadeTime += deltaTime;
	if (m_fFadeTime < m_fFadeLength)
		return true;
	m_bIsFading = false;
	m_oColours = m_oNewColours;
	DestroyAllMeshes();
	CreateStaticMeshes(m_eWeather);
	return true;
}

void ASky::FadeToNewColour(float length, const TVector3& frontBottom, const TVector3& frontTop,
                           const TVector3& backBottom, const TVector3& backTop, AWeatherManager::WEATHERTYPE weather)
{
	m_fFadeLength = length;
	m_fFadeTime = 0.0f;
	m_oNewColours = {frontBottom, frontTop, backBottom, backTop};
	m_bIsFading = true;
	DestroyAllMeshes();
	m_eOldWeather = m_eWeather;
	m_eWeather = weather;
	LoadTextures(m_eOldWeather, m_eWeather);
	if (m_fFadeTime < m_fFadeLength)
	{
		CreateStreamingMeshes();
		return;
	}
	m_bIsFading = false;
	m_oColours = m_oNewColours;
	CreateStaticMeshes(m_eWeather);
}

void ASky::ReadValsFromFile()
{
}

// The terrain's shader has the mesh, so these functions only tell it what it looks like.
void ASky::CreateStaticMeshes(int weather)
{
	if (jpog::HasSkyTextures())
		jpog::BlendSkyTextures(weather, weather, 0.0f);
	else
		jpog::SetSkyColours(m_oColours.frontBottom, m_oColours.frontTop, m_oColours.backTop, m_oColours.backBottom);
}

void ASky::CreateStreamingMeshes()
{
}

void ASky::RenderStreamingMeshes(const TVector3& frontBottom, const TVector3& frontTop, const TVector3& backBottom,
                                 const TVector3& backTop, int, float)
{
	if (!jpog::HasSkyTextures())
		jpog::SetSkyColours(frontBottom, frontTop, backTop, backBottom);
}

void ASky::DestroyAllMeshes()
{
}

void ASky::LoadTextures(AWeatherManager::WEATHERTYPE first, AWeatherManager::WEATHERTYPE second)
{
	for (int i = 0; i < AWeatherManager::NUM_WEATHERTYPES; ++i)
	{
		TTextureResource*& texture = m_apTextures[i];
		if (i == first || i == second)
		{
			if (texture == nullptr)
				texture = LoadSkyTexture(TEXTURE_NAMES[i], m_bLowQuality);
			jpog::SetSkyTexture(i, texture);
		}
		else if (texture != nullptr)
		{
			jpog::SetSkyTexture(i, nullptr);
			texture->DestroyResource();
			texture = nullptr;
		}
	}
}

float ASky::GetSkyRadius() const
{
	return m_fRadius;
}

ACloudParticles* ASky::GetClouds()
{
	return nullptr;
}

const TVector3& ASky::GetFrontBotColour()
{
	return m_oColours.frontBottom;
}

const TVector3& ASky::GetFrontTopColour()
{
	return m_oColours.frontTop;
}

const TVector3& ASky::GetBackBotColour()
{
	return m_oColours.backBottom;
}

const TVector3& ASky::GetBackTopColour()
{
	return m_oColours.backTop;
}
