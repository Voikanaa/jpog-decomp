#include "game/AFossilHuntDigSite.h"

#include "game/AConstants.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntManager.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASaveData.h"
#include "ppropertyparser/PProperties.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <memory>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

namespace
{

int s_iDeserialised = 0; // so far, for files that lack some values

float GetTime()
{
	return AParkManager::GetParkTime()->GetTotalParkTime();
}

} // namespace

JPOG_DEFINE_NO_STATICS(AFossilHuntDigSite)
JPOG_DEFINE_CLASS_COMMON_WITH_VERSION(AFossilHuntDigSite, AFossilHuntRegion, 0x40000)

const char* AFossilHuntDigSite::sm_aLocationNames[] = {"river", "plains", "mountain"};
const int AFossilHuntDigSite::sm_aLocationStrings[] = {0x3807, 0x3808, 0x3809};

// They need a ground.
TObject* AFossilHuntDigSite::CreateObject()
{
	return nullptr;
}

TObject* AFossilHuntDigSite::CreateObjectInPlace(void*)
{
	return nullptr;
}

AFossilHuntDigSite::AFossilHuntDigSite(AFossilHuntGround* ground)
    : m_pTexture(nullptr), m_pGround(ground), m_iNumContentRatings(0), m_iMaxTeams(2), m_iAllocatedTeams(0),
      m_bHaveDug(false), m_fSiteCost(100.0f), m_fDigStartTime(0.0f), m_fDigEndTime(0.0f), m_fDigProgress(0.0f),
      m_eLocationType(LOCATION_TYPE_COUNT), m_iGold(0), m_bDiggingEnabled(true)
{
}

AFossilHuntDigSite::~AFossilHuntDigSite() = default;

AFossilHuntGround* AFossilHuntDigSite::GetHuntGround() const
{
	return m_pGround;
}

TPCString AFossilHuntDigSite::GetName() const
{
	return m_sName;
}

AFossilHuntDigSite::LocationType AFossilHuntDigSite::GetLocationType() const
{
	return m_eLocationType;
}

Toshi::TGUITextureSection* AFossilHuntDigSite::GetDigTexture() const
{
	return m_pTexture;
}

void AFossilHuntDigSite::SetAllocatedTeams(int teams)
{
	if (teams != m_iAllocatedTeams && m_bDiggingEnabled)
	{
		if (m_iAllocatedTeams == 0)
		{
			m_bHaveDug = true;
			const float duration = m_fSiteCost / static_cast<float>(teams);
			m_fDigStartTime = GetTime() - m_fDigProgress * duration;
			m_fDigEndTime = duration + m_fDigStartTime;
		}
		else if (teams == 0)
			m_fDigProgress = GetCurrentProgress();
		else
		{
			// The progress stays the same.
			const float duration = m_fSiteCost / static_cast<float>(teams);
			const float oldDuration = m_fSiteCost / static_cast<float>(m_iAllocatedTeams);
			m_fDigStartTime = (oldDuration - duration) * (GetTime() - m_fDigStartTime) / oldDuration + m_fDigStartTime;
			m_fDigEndTime = duration + m_fDigStartTime;
		}
	}
	m_iAllocatedTeams = teams;
}

int AFossilHuntDigSite::GetAllocatedTeams() const
{
	return m_iAllocatedTeams;
}

int AFossilHuntDigSite::GetMaxTeams() const
{
	return m_iMaxTeams;
}

void AFossilHuntDigSite::SetDiggingEnabled(bool isEnabled)
{
	if (isEnabled == m_bDiggingEnabled)
		return;
	if (isEnabled)
	{
		const int teams = m_iAllocatedTeams;
		m_iAllocatedTeams = 0;
		m_bDiggingEnabled = true;
		SetAllocatedTeams(teams);
	}
	else
	{
		m_fDigProgress = GetCurrentProgress();
		m_bDiggingEnabled = false;
	}
}

bool AFossilHuntDigSite::IsDiggingEnabled() const
{
	return m_bDiggingEnabled;
}

bool AFossilHuntDigSite::HaveDug() const
{
	return m_bHaveDug;
}

void AFossilHuntDigSite::ResetDig()
{
	m_fDigProgress = 0.0f;
	if (m_iAllocatedTeams > 0)
	{
		m_fDigStartTime = GetTime();
		m_fDigEndTime = m_fDigStartTime + m_fSiteCost / static_cast<float>(m_iAllocatedTeams);
	}
}

float AFossilHuntDigSite::GetCurrentProgress() const
{
	if (m_iAllocatedTeams == 0 || !m_bDiggingEnabled)
		return m_fDigProgress;
	return (GetTime() - m_fDigStartTime) / (m_fDigEndTime - m_fDigStartTime);
}

float AFossilHuntDigSite::GetCompletionTime() const
{
	return m_fDigEndTime;
}

void AFossilHuntDigSite::StartAssignContent(int dinoCount)
{
	m_iNumContentRatings = dinoCount + 1;
	m_pContentRatings = std::make_unique<int[]>(m_iNumContentRatings);
	m_pContentRatings[dinoCount] = m_iGold;
}

void AFossilHuntDigSite::AssignContent(int dino, int amount)
{
	m_pContentRatings[dino] += amount;
}

void AFossilHuntDigSite::AssignGold(int amount)
{
	m_pContentRatings[m_iNumContentRatings - 1] += amount;
}

void AFossilHuntDigSite::EndAssignContent()
{
	const int least = AParkManager::GetFossilHuntManager()->GetBaseCRPLevel();
	for (int i = 0; i < m_iNumContentRatings - 1; ++i)
		m_pContentRatings[i] = std::max(m_pContentRatings[i], least);
}

int* AFossilHuntDigSite::GetContentRatings()
{
	return m_pContentRatings.get();
}

float AFossilHuntDigSite::GetQuality() const
{
	int total = 0;
	for (int i = 0; i < m_pGround->GetChosenDinos().GetNumElements(); ++i)
		if (m_pContentRatings[i] > 1)
			total += m_pContentRatings[i];
	return static_cast<float>(total) /
	       static_cast<float>(AConstants::GetIntConstant(AConstantTypes::FossilHuntDepositThresholdGood));
}

bool AFossilHuntDigSite::IsExhausted() const
{
	return std::none_of(m_pContentRatings.get(), m_pContentRatings.get() + m_iNumContentRatings,
	                    [](int rating) { return rating > 0; });
}

bool AFossilHuntDigSite::Load(const TPCString& name, PProperties* properties, AFossilHuntManager*)
{
	Toshi::TCStringPool* pool = TSystem::GetCStringPool();
	m_sName = name;
	if (const PPropertyValue* value = properties->GetOptionalProperty(pool->Get("gold"), PPropertyValue::TYPE_INT))
		m_iGold = value->GetInteger();
	if (const PPropertyValue* value = properties->GetOptionalProperty(pool->Get("teams"), PPropertyValue::TYPE_INT))
		m_iMaxTeams = value->GetInteger();
	if (const PPropertyValue* value = properties->GetOptionalProperty(pool->Get("digtime"), PPropertyValue::TYPE_FLOAT))
		m_fSiteCost = value->GetFloat() * AParkManager::GetFossilHuntManager()->GetBaseDigTime();
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("type"), PPropertyValue::TYPE_TPCSTRING))
	{
		const TCString& type = value->GetTPCString().GetCString();
		const auto* found = std::find_if(std::begin(sm_aLocationNames), std::end(sm_aLocationNames),
		                                 [&type](const char* s) { return type.CompareNoCase(s, -1) == 0; });
		if (found == std::end(sm_aLocationNames))
			return false;
		m_eLocationType = static_cast<LocationType>(found - std::begin(sm_aLocationNames));
		m_sTitle = TSystem::GetLocale()->Get(sm_aLocationStrings[m_eLocationType]);
	}
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("texture"), PPropertyValue::TYPE_TPCSTRING))
	{
		m_sTextureName = value->GetTPCString();
		m_pTexture = nullptr;
	}
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("position"), PPropertyValue::TYPE_ARRAY))
		return value->GetArray()->GetTVector2(m_oPosition);
	return true;
}

bool AFossilHuntDigSite::Serialise(ASaveData& data)
{
	data.PutValue("ContentRatings", m_pContentRatings.get(), m_iNumContentRatings);
	data.PutValue("AllocatedTeams", m_iAllocatedTeams);
	data.PutValue("DigStartTime", m_fDigStartTime);
	data.PutValue("DigEndTime", m_fDigEndTime);
	data.PutValue("HaveDug", m_bHaveDug);
	data.PutValue("Position", m_oPosition);
	data.PutValue("m_psTextureName", m_sTextureName);
	data.PutValue("m_iMaxTeams", m_iMaxTeams);
	data.PutValue("m_fSiteCost", m_fSiteCost);
	data.PutValue("m_eLocationType", static_cast<int>(m_eLocationType));
	data.PutValue("DigProgress", m_fDigProgress);
	data.PutValue("DiggingEnabled", m_bDiggingEnabled);
	return true;
}

bool AFossilHuntDigSite::Deserialise(ASaveData& data)
{
	const int version = data.GetClassVersionMajor(m_sClass);
	m_iNumContentRatings = m_pGround->GetChosenDinos().GetNumElements() + 1;
	m_pContentRatings = std::make_unique<int[]>(m_iNumContentRatings);
	data.GetValue("ContentRatings", m_pContentRatings.get(), m_iNumContentRatings);
	data.GetValue("AllocatedTeams", m_iAllocatedTeams);
	data.GetValue("DigStartTime", m_fDigStartTime);
	data.GetValue("DigEndTime", m_fDigEndTime);
	m_bHaveDug = false;
	if (!data.IsASCII() || data.IsLabelValid("HaveDug"))
		data.GetValue("HaveDug", m_bHaveDug);
	m_fDigProgress = 0.0f;
	m_bDiggingEnabled = true;
	if (version < 2)
	{
		// Such files don't say what kind of place it is.
		static const char* const TEXTURES[] = {"FslHunt_DigSite_1", "FslHunt_DigSite_2", "FslHunt_DigSite_3",
		                                       "FslHunt_DigSite_4", "FslHunt_DigSite_5", "FslHunt_DigSite_6"};
		m_eLocationType = static_cast<LocationType>(s_iDeserialised % LOCATION_TYPE_COUNT);
		m_sTextureName = TSystem::GetCStringPool()->Get(TEXTURES[s_iDeserialised % 6]);
		m_iMaxTeams = 4;
		m_fSiteCost = 300.0f;
		m_oPosition.x = static_cast<float>(s_iDeserialised % 4 * 65 + 50);
		m_oPosition.y = static_cast<float>((s_iDeserialised + 3) % 5 * 35 + 50);
	}
	else
	{
		data.GetValue("Position", m_oPosition);
		data.GetValue("m_psTextureName", m_sTextureName);
		data.GetValue("m_iMaxTeams", m_iMaxTeams);
		data.GetValue("m_fSiteCost", m_fSiteCost);
		int type = 0;
		data.GetValue("m_eLocationType", type);
		m_eLocationType = static_cast<LocationType>(type);
		if (version >= 3)
			data.GetValue("DigProgress", m_fDigProgress);
		if (version >= 4)
			data.GetValue("DiggingEnabled", m_bDiggingEnabled);
	}
	TCString textureName(m_sTextureName.GetCString());
	ConvertTextureName(textureName);
	m_sTextureName = TSystem::GetCStringPool()->Get(textureName);
	m_pTexture = nullptr;
	m_sTitle = TSystem::GetLocale()->Get(sm_aLocationStrings[m_eLocationType]);
	++s_iDeserialised;
	return true;
}

void AFossilHuntDigSite::StartDeserialisation()
{
	s_iDeserialised = 0;
}
