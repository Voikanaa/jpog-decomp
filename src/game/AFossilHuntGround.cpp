#include "game/AFossilHuntGround.h"

#include "game/AConstants.h"
#include "game/ADNAItem.h"
#include "game/ADNAManager.h"
#include "game/AFossilHuntDigSite.h"
#include "game/AMaterialLibraryFiles.h"
#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/ASaveData.h"
#include "game/ParkState.h"
#include "game/SaveSection.h"
#include "game/UnitLink.h"
#include "game/WeightedChoice.h"
#include "ppropertyparser/PProperties.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(AFossilHuntGround, AFossilHuntRegion, 0x40000)

namespace
{

// What the player hears about in the park's messages.
enum : int
{
	EVENT_FOUND_COMPLETE_SPECIES = 0x62, // sold at once
	EVENT_FOUND_FOSSIL,
	EVENT_FOUND_TREASURE,
	EVENT_FOUND_NOTHING = 0x66,
	EVENT_FOUND_AMBER
};

int s_iDeserialised = 0; // so far, for files that lack some values

int GetConstant(AConstantTypes::eIntConstants constant)
{
	return AConstants::GetIntConstant(constant);
}

float GetConstant(AConstantTypes::eFloatConstants constant)
{
	return AConstants::GetFloatConstant(constant);
}

ADinoInfo& GetDino(int index)
{
	return const_cast<ADinoInfo&>(*AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(index));
}

AFossilHuntDigSite& AsDigSite(AFossilHuntRegion& region)
{
	return static_cast<AFossilHuntDigSite&>(region);
}

// The base pairs of DNA that a ground has of a species.
int GetGroundCRP(ADinoConstants::DinoWorth worth)
{
	switch (static_cast<int>(worth))
	{
	case 2:
		return GetConstant(AConstantTypes::DinoFossilHunt2StarCRP);
	case 3:
		return GetConstant(AConstantTypes::DinoFossilHunt3StarCRP);
	case 4:
		return GetConstant(AConstantTypes::DinoFossilHunt4StarCRP);
	case 5:
		return GetConstant(AConstantTypes::DinoFossilHunt5StarCRP);
	default:
		return GetConstant(AConstantTypes::DinoFossilHunt1StarCRP);
	}
}

// How much of a species is found at once, of what is left. Larger amounts are likelier at rich sites.
int ChooseAmount(int min, int max, int left)
{
	const int equiprobable = GetConstant(AConstantTypes::FossilHuntEquiprobableCRP);
	const float oneStep = 1.0f / static_cast<float>(max - min);
	const float slope = static_cast<float>((left - equiprobable) / equiprobable) * oneStep;
	jpog::WeightedChoice<float> steps;
	for (int i = 0; i <= max - min; ++i)
		steps.Add(static_cast<float>(i) * slope + 1.0f);
	return min + steps.Choose();
}

} // namespace

AFossilHuntGround::AFossilHuntGround()
    : m_pBackground(nullptr), m_ePeriod(ADinoConstants::PERIOD_CRETACEOUS),
      m_eLocation(ADinoConstants::LOCATION_NORTH_AMERICA), m_aChosenDinos(10, 0), m_aOptionalDinos(10, 0),
      m_aAuxiliaryDinos(10, 0), m_bEnabled(false), m_bUnlocked(false), m_bLinkedToSet(false), m_iGold(0),
      m_iUnlockCost(0), m_iMaterialLibrary(AMaterialLibraryFiles::COUNT)
{
}

AFossilHuntGround::~AFossilHuntGround()
{
	m_oDigSites.DeleteAll();
	if (m_bUnlocked)
		UndoUnlockGround();
}

TPCString AFossilHuntGround::GetName() const
{
	return m_sName;
}

Toshi::TLString AFossilHuntGround::GetDescription() const
{
	return m_sDescription;
}

const Toshi::TVector2& AFossilHuntGround::GetPosition() const
{
	return m_oPosition;
}

ADinoConstants::Location AFossilHuntGround::GetLocation() const
{
	return m_eLocation;
}

ADinoConstants::Period AFossilHuntGround::GetPeriod() const
{
	return m_ePeriod;
}

Toshi::TGUITextureSection* AFossilHuntGround::GetBackground() const
{
	return m_pBackground;
}

Toshi::TNodeList<AFossilHuntRegion>& AFossilHuntGround::GetDigSites()
{
	return m_oDigSites;
}

Toshi::TArray<int>& AFossilHuntGround::GetChosenDinos()
{
	return m_aChosenDinos;
}

Toshi::TArray<int>& AFossilHuntGround::GetOptionalDinos()
{
	return m_aOptionalDinos;
}

void AFossilHuntGround::AssignOptionalDinosaur(int index)
{
	m_aChosenDinos.Push(m_aOptionalDinos[index]);
	m_aOptionalDinos.RemoveUnordered(index);
}

void AFossilHuntGround::AssignDinosaursToDigSites()
{
	for (int i = 0; i < m_aAuxiliaryDinos.GetNumElements(); ++i)
		if (GetDino(m_aAuxiliaryDinos[i]).IsSelectedSet())
			m_aChosenDinos.Push(m_aAuxiliaryDinos[i]);
	m_aOptionalDinos.Resize(0);

	const int dinoCount = m_aChosenDinos.GetNumElements();
	for (AFossilHuntRegion* site = m_oDigSites.Begin(); site != m_oDigSites.End(); site = site->Next())
		AsDigSite(*site).StartAssignContent(dinoCount);
	// Everything is spread in small amounts; the last turn is for the things to sell.
	for (int i = 0; i <= dinoCount; ++i)
	{
		int left = i < dinoCount ? GetGroundCRP(GetDino(m_aChosenDinos[i]).GetWorth()) : m_iGold;
		while (left > 0)
		{
			jpog::WeightedChoice<int> sites;
			for (int j = 0; j < m_oDigSites.Count(); ++j)
				sites.Add(1);
			AFossilHuntRegion* site = m_oDigSites.Begin();
			for (int j = sites.Choose(); j > 0; --j)
				site = site->Next();
			const int amount = std::min(GetConstant(AConstantTypes::DinoAllocateCRPChunk), left);
			if (i < dinoCount)
				AsDigSite(*site).AssignContent(i, amount);
			else
				AsDigSite(*site).AssignGold(amount);
			left -= amount;
		}
	}
	for (AFossilHuntRegion* site = m_oDigSites.Begin(); site != m_oDigSites.End(); site = site->Next())
		AsDigSite(*site).EndAssignContent();
}

void AFossilHuntGround::UnlockGround()
{
	if (m_bUnlocked)
		return;
	m_bUnlocked = true;
	if (m_iMaterialLibrary != AMaterialLibraryFiles::COUNT)
		jpog::LoadMaterialLibrary(m_iMaterialLibrary);
	for (int i = 0; i < m_aChosenDinos.GetNumElements(); ++i)
	{
		ADinoInfo& dino = GetDino(m_aChosenDinos[i]);
		dino.PutInSelectedSet();
		dino.SetExposed();
		dino.PreCacheModel();
	}
}

void AFossilHuntGround::UndoUnlockGround()
{
	m_bUnlocked = false;
}

bool AFossilHuntGround::IsUnlocked() const
{
	return m_bUnlocked;
}

int AFossilHuntGround::GetUnlockCost() const
{
	return m_iUnlockCost;
}

void AFossilHuntGround::DisableGround()
{
	m_bEnabled = false;
}

bool AFossilHuntGround::IsEnabled() const
{
	return m_bEnabled;
}

bool AFossilHuntGround::CanEnter() const
{
	return m_bEnabled && m_bUnlocked;
}

bool AFossilHuntGround::IsLinkedToGroundSet() const
{
	return m_bLinkedToSet;
}

bool AFossilHuntGround::OnUpdate(float)
{
	const float time = AParkManager::GetParkTime()->GetTotalParkTime();
	ADNAManager& dna = *AParkManager::GetDNAManager();
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	for (AFossilHuntRegion* region = m_oDigSites.Begin(); region != m_oDigSites.End(); region = region->Next())
	{
		AFossilHuntDigSite& site = AsDigSite(*region);
		if (!site.IsDiggingEnabled() || site.GetAllocatedTeams() <= 0 || time < site.GetCompletionTime())
			continue;
		site.ResetDig();
		ADNAItem* item = ExtractMaterial(&site);
		if (!item)
		{
			events.AddEvent(EVENT_FOUND_NOTHING, PPropertyValue(m_sTitle), false, 0, 0.0f);
			continue;
		}
		if (item->GetType() == ADinoConstants::ITEM_TYPE_AMBER)
			events.AddEvent(EVENT_FOUND_AMBER, PPropertyValue(m_sTitle), false, 0, 0.0f);
		else if (item->GetType() == ADinoConstants::ITEM_TYPE_FOSSIL)
		{
			const ADinoInfo& dino = GetDino(item->GetDinoIndex());
			if (dino.GetDNALevel() == 100)
			{
				events.AddEvent(EVENT_FOUND_COMPLETE_SPECIES, PPropertyValue(dino.GetScreenName()),
				                PPropertyValue(item->GetSellValue()), false, 0, 0.0f);
				AParkManager::GetPlayerInfo()->EarnProfit(item->GetSellValue(), APlayerInfo::MONEY_FOSSILS_SOLD);
				delete item;
				continue;
			}
			events.AddEvent(EVENT_FOUND_FOSSIL, PPropertyValue(dino.GetScreenName()), false, 0, 0.0f);
		}
		else
			events.AddEvent(EVENT_FOUND_TREASURE, PPropertyValue(ADinoConstants::GetItemTypeNameLong(item->GetType())),
			                false, 0, 0.0f);
		if (!dna.AddStoredItem(item))
			delete item;
	}
	return true;
}

void AFossilHuntGround::SetDiggingEnabled(bool isEnabled)
{
	for (AFossilHuntRegion* site = m_oDigSites.Begin(); site != m_oDigSites.End(); site = site->Next())
		AsDigSite(*site).SetDiggingEnabled(isEnabled);
}

int AFossilHuntGround::GetTotalAllocatedTeams() const
{
	int teams = 0;
	for (AFossilHuntRegion* site = m_oDigSites.Begin(); site != m_oDigSites.End(); site = site->Next())
		teams += AsDigSite(*site).GetAllocatedTeams();
	return teams;
}

bool AFossilHuntGround::IsExhausted() const
{
	for (AFossilHuntRegion* site = m_oDigSites.Begin(); site != m_oDigSites.End(); site = site->Next())
		if (!AsDigSite(*site).IsExhausted())
			return false;
	return true;
}

ADNAItem* AFossilHuntGround::ExtractMaterial(AFossilHuntDigSite* site)
{
	Toshi::TRandom random; // a new one, so not the game's own order
	const bool isAmber = random.GetFloat() <= GetConstant(AConstantTypes::FossilHuntChanceAmber);
	const int min =
	    GetConstant(isAmber ? AConstantTypes::FossilHuntMinAmberCRP : AConstantTypes::FossilHuntMinFossilCRP);
	const int max =
	    GetConstant(isAmber ? AConstantTypes::FossilHuntMaxAmberCRP : AConstantTypes::FossilHuntMaxFossilCRP);

	// Species with fewer stars are found more easily.
	const int dinoCount = m_aChosenDinos.GetNumElements();
	int* ratings = site->GetContentRatings();
	jpog::WeightedChoice<float> contents;
	int total = 0;
	for (int i = 0; i <= dinoCount; ++i)
	{
		if (ratings[i] > 0)
			total += ratings[i] - 1;
		float weight = static_cast<float>(ratings[i]);
		if (i < dinoCount)
		{
			const float worth = static_cast<float>(GetDino(m_aChosenDinos[i]).GetWorth() - 1) / 4.0f;
			weight *= (1.0f - worth) * 2.0f + 1.0f;
		}
		contents.Add(weight);
	}
	// An emptier site often gives nothing.
	const float minFail = GetConstant(AConstantTypes::FossilHuntMinFailProb);
	const float failChance =
	    (GetConstant(AConstantTypes::FossilHuntMaxFailProb) - minFail) /
	        (static_cast<float>(total) * GetConstant(AConstantTypes::FossilHuntFailCRPScale) + 1.0f) +
	    minFail;
	if (jpog::GetGameRandom().GetFloat() < failChance)
		return nullptr;
	const int content = contents.Choose();
	if (content > dinoCount)
		return nullptr;

	if (content < dinoCount)
	{
		const int amount = ChooseAmount(min, max, ratings[content]);
		ratings[content] =
		    std::max(ratings[content] - amount, GetConstant(AConstantTypes::FossilHuntMinSpeciesDepositCRP));
		return new ADNAItem(isAmber ? ADinoConstants::ITEM_TYPE_AMBER : ADinoConstants::ITEM_TYPE_FOSSIL,
		                    m_aChosenDinos[content], amount, m_eLocation);
	}
	--ratings[content];
	const float choice = random.GetFloat();
	ADinoConstants::ItemType type = ADinoConstants::ITEM_TYPE_SILVER;
	if (choice < 0.33f)
		type = ADinoConstants::ITEM_TYPE_GOLD;
	else if (choice < 0.67f)
		type = ADinoConstants::ITEM_TYPE_OPALS;
	ratings[content] = std::max(ratings[content], GetConstant(AConstantTypes::FossilHuntMinGoldDepositCRP));
	return new ADNAItem(type, 0, 1, m_eLocation);
}

bool AFossilHuntGround::Load(const TPCString& name, PProperties* properties, AFossilHuntManager* manager)
{
	Toshi::TCStringPool* pool = TSystem::GetCStringPool();
	m_sName = name;
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("period"), PPropertyValue::TYPE_TPCSTRING))
	{
		m_ePeriod = ADinoConstants::TranslatePeriodName(value->GetTPCString());
		if (static_cast<int>(m_ePeriod) == -1)
			return false;
	}
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("location"), PPropertyValue::TYPE_TPCSTRING))
	{
		m_eLocation = ADinoConstants::TranslateLocationName(value->GetTPCString());
		if (static_cast<int>(m_eLocation) == -1)
			return false;
	}
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("matlib"), PPropertyValue::TYPE_TPCSTRING))
	{
		m_sMaterialLibraryName = value->GetTPCString();
		m_iMaterialLibrary = jpog::FindMaterialLibrary(m_sMaterialLibraryName.GetCString().GetString(0));
	}
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("title"), PPropertyValue::TYPE_TLSTRING))
		m_sTitle = value->GetTLString();
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("description"), PPropertyValue::TYPE_TLSTRING))
		m_sDescription = value->GetTLString();
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("position"), PPropertyValue::TYPE_ARRAY))
		if (!value->GetArray()->GetTVector2(m_oPosition))
			return false;
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("texture"), PPropertyValue::TYPE_TPCSTRING))
	{
		m_sTextureName = value->GetTPCString();
		m_pBackground = jpog::FindTextureSection(m_sTextureName);
		if (!m_pBackground)
			return false;
	}
	if (const PPropertyValue* value = properties->GetOptionalProperty(pool->Get("gold"), PPropertyValue::TYPE_INT))
		m_iGold = value->GetInteger();
	if (const PPropertyValue* value = properties->GetOptionalProperty(pool->Get("cost"), PPropertyValue::TYPE_INT))
		m_iUnlockCost = value->GetInteger();
	if (const PPropertyValue* value =
	        properties->GetOptionalProperty(pool->Get("linkedtoset"), PPropertyValue::TYPE_INT))
		m_bLinkedToSet = value->GetInteger() != 0;
	LoadDinoList(pool->Get("reqdinos"), m_aChosenDinos, properties);
	LoadDinoList(pool->Get("optdinos"), m_aOptionalDinos, properties);
	LoadDinoList(pool->Get("auxdinos"), m_aAuxiliaryDinos, properties);

	const TPCString digSite = pool->Get("DigSite");
	for (auto it = properties->Begin(); it != properties->End(); ++it)
	{
		if (!(it->GetName().GetName() == digSite))
			continue;
		if (!it->GetValue()->IsType(PPropertyValue::TYPE_PROPS))
			return false;
		auto* site = new AFossilHuntDigSite(this);
		site->Load(it->GetName().GetSubName(), it->GetValue()->GetProperties(), manager);
		m_oDigSites.InsertTail(site);
		m_bEnabled = true;
	}
	return true;
}

bool AFossilHuntGround::LoadDinoList(const TPCString& name, Toshi::TArray<int>& dinos, PProperties* properties)
{
	const PPropertyValue* value = properties->GetRequiredProperty(name, PPropertyValue::TYPE_ARRAY);
	if (!value)
		return false;
	const Toshi::TArray<PPropertyValue>& names = value->GetArray()->GetValues();
	dinos.Clear();
	for (int i = 0; i < names.GetNumElements(); ++i)
	{
		if (!names[i].IsType(PPropertyValue::TYPE_TPCSTRING))
			return false;
		const int dino = AParkManager::GetDNAManager()->GetDinoList()->FindDinosaur(names[i].GetTPCString());
		if (dino == -1)
			return false;
		dinos.Push(dino);
	}
	return true;
}

bool AFossilHuntGround::Serialise(ASaveData& data)
{
	data.PutValue("Title", m_sTitle);
	data.PutValue("Position", m_oPosition);
	data.PutValue("Name", m_sName);
	data.PutValue("TextureName", m_sTextureName);
	data.PutValue("Period", static_cast<int>(m_ePeriod));
	data.PutValue("Location", static_cast<int>(m_eLocation));
	data.PutValue("Description", m_sDescription.GetIdentifierString());
	data.PutValue("Enabled", m_bEnabled);
	data.PutValue("LinkedToSet", m_bLinkedToSet);
	data.PutValue("Unlocked", m_bUnlocked);
	data.PutValue("UnlockCost", m_iUnlockCost);
	data.PutValue("MaterialLibary", m_iMaterialLibrary);
	data.PutValue("MaterialLibaryName", m_sMaterialLibraryName);
	data.StartSubSection("SimpleArray");
	data.PutValue("ArrayLength", m_aChosenDinos.GetNumElements());
	for (int i = 0; i < m_aChosenDinos.GetNumElements(); ++i)
		data.PutValue("Node", m_aChosenDinos[i]);
	data.EndSubSection("SimpleArray");
	data.PutValue("NumDigSites", m_oDigSites.Count());
	for (AFossilHuntRegion* site = m_oDigSites.Begin(); site != m_oDigSites.End(); site = site->Next())
		jpog::SerialiseSection(data, AsDigSite(*site));
	return true;
}

bool AFossilHuntGround::Deserialise(ASaveData& data)
{
	Toshi::TCStringPool* pool = TSystem::GetCStringPool();
	if (m_bUnlocked)
		UndoUnlockGround();
	m_iMaterialLibrary = AMaterialLibraryFiles::COUNT;
	const int version = data.GetClassVersionMajor(m_sClass);
	if (version < 2)
	{
		// Such files have these five grounds.
		static const struct
		{
			const char* title;
			float x;
			float y;
			const char* texture;
			ADinoConstants::Location location;
		} GROUNDS[] = {
		    {"FossilHunt_Morrison_Title", 50.0f, 99.0f, "FoslHunt/fossil6.ppm", ADinoConstants::LOCATION_NORTH_AMERICA},
		    {"FossilHunt_JudithRiver_Title", 48.0f, 70.0f, "FoslHunt/fossil1.ppm",
		     ADinoConstants::LOCATION_NORTH_AMERICA},
		    {"FossilHunt_TendegaruBeds_Title", 130.0f, 109.0f, "FoslHunt/fossil2.ppm", ADinoConstants::LOCATION_ASIA},
		    {"FossilHunt_Chenini_Title", 151.0f, 147.0f, "FoslHunt/fossil5.ppm", ADinoConstants::LOCATION_ASIA},
		    {"FossilHunt_FlamingCliffs_Title", 189.0f, 78.0f, "FoslHunt/fossil3.ppm", ADinoConstants::LOCATION_ASIA}};
		if (s_iDeserialised < static_cast<int>(std::size(GROUNDS)))
		{
			const auto& ground = GROUNDS[s_iDeserialised];
			m_sTitle = TSystem::GetLocale()->Get(ground.title);
			m_oPosition = Toshi::TVector2(ground.x, ground.y);
			m_sTextureName = pool->Get(ground.texture);
			m_ePeriod = ADinoConstants::PERIOD_JURASSIC;
			m_eLocation = ground.location;
		}
		m_bEnabled = true;
		m_bUnlocked = false;
		m_bLinkedToSet = false;
		m_iUnlockCost = 60000;
	}
	else
	{
		data.GetValue("Title", m_sTitle);
		data.GetValue("Position", m_oPosition);
		m_sName = TPCString();
		if (!data.IsASCII() || data.IsLabelValid("Name"))
			data.GetValue("Name", m_sName);
		data.GetValue("TextureName", m_sTextureName);
		int period = 0;
		data.GetValue("Period", period);
		m_ePeriod = static_cast<ADinoConstants::Period>(period);
		int location = 0;
		data.GetValue("Location", location);
		m_eLocation = static_cast<ADinoConstants::Location>(location);
		TCString description;
		data.GetValue("Description", description);
		if (!description.IsEmpty())
			m_sDescription = TSystem::GetLocale()->Get(description.GetString(0));
		data.GetValue("Enabled", m_bEnabled);
		data.GetValue("LinkedToSet", m_bLinkedToSet);
		data.GetValue("Unlocked", m_bUnlocked);
		data.GetValue("UnlockCost", m_iUnlockCost);
		if (version >= 3)
			data.GetValue("MaterialLibary", m_iMaterialLibrary);
		if (version >= 4)
		{
			data.GetValue("MaterialLibaryName", m_sMaterialLibraryName);
			m_iMaterialLibrary = jpog::FindMaterialLibrary(m_sMaterialLibraryName.GetCString().GetString(0));
		}
		else if (m_iMaterialLibrary != -1 && m_iMaterialLibrary != AMaterialLibraryFiles::COUNT)
			m_sMaterialLibraryName = pool->Get(jpog::GetMaterialLibraryName(m_iMaterialLibrary));
	}
	if (AMissionController::GetInstance()->IsFossilGroundUnlocked(m_sName))
		m_bUnlocked = true;
	TCString textureName(m_sTextureName.GetCString());
	ConvertTextureName(textureName);
	m_sTextureName = pool->Get(textureName);
	m_pBackground = jpog::FindTextureSection(m_sTextureName);

	m_aChosenDinos.Resize(0);
	data.StartSubSection("SimpleArray");
	int count = 0;
	data.GetValue("ArrayLength", count);
	for (int i = 0; i < count; ++i)
	{
		int dino = 0;
		data.GetValue("Node", dino);
		m_aChosenDinos.Push(dino);
	}
	data.EndSubSection("SimpleArray");

	int siteCount = 3;
	if (!data.IsASCII() || data.IsLabelValid("NumDigSites"))
		data.GetValue("NumDigSites", siteCount);
	for (int i = 0; i < siteCount; ++i)
	{
		auto* site = new AFossilHuntDigSite(this);
		jpog::DeserialiseSection(data, *site);
		m_oDigSites.InsertTail(site);
	}
	if (version == 1)
		data.GetValue("Unlocked", m_bUnlocked);
	++s_iDeserialised;
	if (m_bUnlocked)
	{
		m_bUnlocked = false;
		UnlockGround();
	}
	return true;
}

void AFossilHuntGround::StartDeserialisation()
{
	s_iDeserialised = 0;
}
