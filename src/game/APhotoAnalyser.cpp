#include "game/APhotoAnalyser.h"

#include "game/ADinoAnalyserComponent.h"
#include "game/AParam.h"
#include "game/ATerrainAnalyserComponent.h"
#include "game/ATreeAnalyserComponent.h"
#include "game/AWildLifeAnalyserComponent.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(APhotoAnalyser, TObject)

APhotoAnalyser::APhotoAnalyser() = default;

APhotoAnalyser::~APhotoAnalyser()
{
	for (APhotoAnalyserComponent* component : m_apComponents)
		delete component;
}

bool APhotoAnalyser::Initiliase(float range, APhotoAlbum* album)
{
	m_fRange = range;
	m_pAlbum = album;
	m_apComponents[COMPONENT_TERRAIN] = new ATerrainAnalyserComponent(m_fRange, this);
	m_apComponents[COMPONENT_DINO] = new ADinoAnalyserComponent(m_fRange, this);
	m_apComponents[COMPONENT_TREE] = new ATreeAnalyserComponent(m_fRange, this);
	m_apComponents[COMPONENT_WILDLIFE] = new AWildLifeAnalyserComponent(m_fRange, this);
	for (APhotoAnalyserComponent* component : m_apComponents)
		component->Initialise();
	SetDefaultScoreWeights();
	return true;
}

float APhotoAnalyser::DeterminePhotoScore(const TVector2& position, const TVector2& direction, const float& fieldOfView)
{
	return m_apComponents[COMPONENT_DINO]->DetermineScore(position, direction, fieldOfView);
}

float APhotoAnalyser::GetAccumlatedWeights()
{
	float sum = 0.0f;
	for (const float weight : m_afWeights)
		sum += weight;
	return sum;
}

void APhotoAnalyser::SetParam(const AParams& arguments, AParams& variables)
{
	const Toshi::TCString& name = arguments.GetParam(0).GetString();
	if (name.CompareNoCase("Weights", -1) == 0)
	{
		for (int i = 0; i < COMPONENT_COUNT; ++i)
			m_afWeights[i] = arguments.GetParam(i + 1).GetFloat();
	}
	else if (name.CompareNoCase("Multiplier", -1) == 0)
	{
		for (APhotoAnalyserComponent* component : m_apComponents)
			component->SetScoreMultiplier(arguments.GetParam(1).GetFloat());
	}
	else
	{
		for (APhotoAnalyserComponent* component : m_apComponents)
			component->SetParam(arguments, variables);
	}
}

void APhotoAnalyser::ReloadAllSettings()
{
	for (APhotoAnalyserComponent* component : m_apComponents)
		component->LoadAnalyserSettings();
}

const float& APhotoAnalyser::GetAnalyserRange()
{
	return m_fRange;
}

void APhotoAnalyser::SetDefaultScoreWeights()
{
	m_afWeights[COMPONENT_DINO] = 0.7f;
	m_afWeights[COMPONENT_TERRAIN] = 0.1f;
	m_afWeights[COMPONENT_TREE] = 0.1f;
	m_afWeights[COMPONENT_WILDLIFE] = 0.1f;
}

void APhotoAnalyser::SetScoreWeightsFromConstants()
{
}

const ADinoAnalyserComponent& APhotoAnalyser::GetDinoAnalyser() const
{
	return *static_cast<ADinoAnalyserComponent*>(m_apComponents[COMPONENT_DINO]);
}

APhotoAlbum* APhotoAnalyser::GetParentAlbum()
{
	return m_pAlbum;
}
