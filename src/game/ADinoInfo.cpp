#include "game/ADinoInfo.h"

#include "game/AAnimationSystem.h"
#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitTraits.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(ADinoInfo, TObject, 0x20000)

const signed char ADinoInfo::INDEX_NONE = -1;
signed char ADinoInfo::s_iShownIndexCount = 0;

namespace
{

constexpr int MIN_DNA_TO_CREATE = 50;
constexpr int FULL_DNA = 100;

// The classes of dinosaurs: small and large herbivores, small and large carnivores.
enum : unsigned int
{
	CLASS_SMALL_HERBIVORE,
	CLASS_LARGE_HERBIVORE,
	CLASS_SMALL_CARNIVORE,
	CLASS_LARGE_CARNIVORE
};

// A flag that old saved games do not have.
int ReadFlag(ASaveData& data, const char* name)
{
	int value = 1;
	if (!data.IsASCII() || data.IsLabelValid(name))
		data.GetValue(name, value);
	return value;
}

int ReadNumber(const char* name, const PProperties* section)
{
	int value = 0;
	AUnitFactoryUnitType::GetUnitAttribute(value, name, section);
	return value;
}

signed char ReadGene(const char* name, const PProperties* section)
{
	float value = 0.0f;
	AUnitFactoryUnitType::GetUnitAttribute(value, name, section);
	return static_cast<signed char>(static_cast<int>(value * 4.0f));
}

} // namespace

void jpog::SerialiseMod(const AGeneticMod& mod, ASaveData& data)
{
	data.StartSubSection("DNAModification");
	data.PutValue("Version", mod.m_uiVersion);
	for (int i = 0; i < AGeneticMod::GENE_COUNT; ++i)
	{
		TCString name;
		name.Format("Genome%2d", i);
		data.PutValue(name.GetString(0), mod.m_aGenes[i]);
	}
	data.EndSubSection("DNAModification");
}

void jpog::DeserialiseMod(AGeneticMod& mod, ASaveData& data)
{
	data.StartSubSection("DNAModification");
	data.GetValue("Version", mod.m_uiVersion);
	for (int i = 0; i < AGeneticMod::GENE_COUNT; ++i)
	{
		TCString name;
		name.Format("Genome%2d", i);
		data.GetValue(name.GetString(0), mod.m_aGenes[i]);
	}
	data.EndSubSection("DNAModification");
}

ADinoInfo::ADinoInfo()
    : m_pUnitType(nullptr), m_uiRarity(0), m_uiPeriod(0), m_uiWorth(0), m_uiIsRequired(0), m_uiLocation1(0),
      m_uiLocation2(0), m_uiLocation3(0), m_uiClass(0), m_uiIsSpecial(0), m_uiIsSelected(0), m_uiIsExposed(0),
      m_iCRP(0), m_iDNALevel(0), m_fLifespan(1.0f), m_i20(0), m_iIndex(INDEX_NONE), m_iShownIndex(INDEX_NONE),
      m_uiPopulation(0), m_iBatchPopulation(1), m_bBeenInPark(false), m_iCreationVO(0), m_pModel(nullptr)
{
}

// Copies neither the population nor the kind of units, and the genes stay as they are at the start.
ADinoInfo::ADinoInfo(const ADinoInfo& other)
    : TObject(other), m_sTypeName(other.m_sTypeName), m_pUnitType(nullptr), m_uiRarity(other.m_uiRarity),
      m_uiPeriod(other.m_uiPeriod), m_uiWorth(other.m_uiWorth), m_uiIsRequired(other.m_uiIsRequired),
      m_uiLocation1(other.m_uiLocation1), m_uiLocation2(other.m_uiLocation2), m_uiLocation3(other.m_uiLocation3),
      m_uiClass(other.m_uiClass), m_uiIsSpecial(other.m_uiIsSpecial), m_uiIsSelected(other.m_uiIsSelected),
      m_uiIsExposed(other.m_uiIsExposed), m_iCRP(other.m_iCRP), m_iDNALevel(other.m_iDNALevel),
      m_fLifespan(other.m_fLifespan), m_i20(0), m_iIndex(other.m_iIndex), m_iShownIndex(other.m_iShownIndex),
      m_uiPopulation(0), m_iBatchPopulation(other.m_iBatchPopulation), m_bBeenInPark(other.m_bBeenInPark),
      m_iCreationVO(0), m_pModel(other.m_pModel)
{
}

ADinoInfo& ADinoInfo::operator=(const ADinoInfo& other)
{
	m_sTypeName = other.m_sTypeName;
	m_uiRarity = other.m_uiRarity;
	m_uiPeriod = other.m_uiPeriod;
	m_uiWorth = other.m_uiWorth;
	m_uiIsRequired = other.m_uiIsRequired;
	m_uiLocation1 = other.m_uiLocation1;
	m_uiLocation2 = other.m_uiLocation2;
	m_uiLocation3 = other.m_uiLocation3;
	m_uiClass = other.m_uiClass;
	m_uiIsSpecial = other.m_uiIsSpecial;
	m_uiIsSelected = other.m_uiIsSelected;
	m_uiIsExposed = other.m_uiIsExposed;
	std::copy(std::begin(other.m_oDNAMod.m_aGenes), std::end(other.m_oDNAMod.m_aGenes), m_oDNAMod.m_aGenes);
	m_iCRP = other.m_iCRP;
	m_iDNALevel = other.m_iDNALevel;
	m_fLifespan = other.m_fLifespan;
	m_iIndex = other.m_iIndex;
	m_iShownIndex = other.m_iShownIndex;
	m_iBatchPopulation = other.m_iBatchPopulation;
	m_bBeenInPark = other.m_bBeenInPark;
	m_pModel = other.m_pModel;
	return *this;
}

ADinoInfo::~ADinoInfo() = default;

const TPCString& ADinoInfo::GetTypeName() const
{
	return m_sTypeName;
}

const AUnitFactoryUnitType* ADinoInfo::GetUnitTypeInfo() const
{
	return m_pUnitType;
}

const TLString& ADinoInfo::GetScreenName() const
{
	return m_pUnitType->GetScreenName();
}

TLString ADinoInfo::GetPeriodName() const
{
	return ADinoConstants::GetPeriodName(GetPeriod());
}

TLString ADinoInfo::GetDietName() const
{
	return ADinoConstants::GetDinoClassEatGroupName(GetFoodGroup());
}

ADinoConstants::DinoWorth ADinoInfo::GetWorth() const
{
	return static_cast<ADinoConstants::DinoWorth>(m_uiWorth);
}

ADinoConstants::Period ADinoInfo::GetPeriod() const
{
	return static_cast<ADinoConstants::Period>(m_uiPeriod);
}

ADinoConstants::Rarity ADinoInfo::GetRarity() const
{
	return static_cast<ADinoConstants::Rarity>(m_uiRarity);
}

ADinoConstants::DinoClass ADinoInfo::GetDinoClass() const
{
	return static_cast<ADinoConstants::DinoClass>(m_uiClass);
}

ADinoConstants::DinoClassEatGroup ADinoInfo::GetFoodGroup() const
{
	const bool isCarnivore = m_uiClass == CLASS_SMALL_CARNIVORE || m_uiClass == CLASS_LARGE_CARNIVORE;
	return static_cast<ADinoConstants::DinoClassEatGroup>(isCarnivore ? 1 : 0);
}

ADinoConstants::DinoClassSizeGroup ADinoInfo::GetSizeGroup() const
{
	const bool isLarge = m_uiClass == CLASS_LARGE_HERBIVORE || m_uiClass == CLASS_LARGE_CARNIVORE;
	return static_cast<ADinoConstants::DinoClassSizeGroup>(isLarge ? 1 : 0);
}

float ADinoInfo::GetCommonRatingFromWorth() const
{
	return -(static_cast<float>(static_cast<int>(m_uiWorth) - 1) / 4.0f) + 1.0f;
}

bool ADinoInfo::IsRequired() const
{
	return m_uiIsRequired != 0;
}

bool ADinoInfo::IsSpecial() const
{
	return m_uiIsSpecial != 0;
}

void ADinoInfo::PutInSelectedSet()
{
	if (m_uiIsSelected)
		return;
	m_uiIsSelected = 1;
	ASoundManager::GetInstance()->LoadSection(ASample::CLASS_DINO, m_sTypeName.GetCString().GetString(0));
}

void ADinoInfo::RemoveFromSelectedSet()
{
	m_uiIsSelected = 0;
	m_uiIsExposed = 0;
	SetCRP(0);
}

bool ADinoInfo::IsSelectedSet() const
{
	return m_uiIsSelected != 0;
}

void ADinoInfo::SetExposed()
{
	m_uiIsExposed = 1;
}

bool ADinoInfo::IsExposed() const
{
	return m_uiIsExposed != 0;
}

void ADinoInfo::AddCRP(int amount)
{
	m_iCRP = std::min(m_iCRP + amount, AConstants::GetIntConstant(AConstantTypes::DinoCompleteGenomeCRP));
	UpdateDNAPercent();
}

void ADinoInfo::SetCRP(int crp)
{
	if (crp == m_iCRP)
		return;
	m_iCRP = std::max(std::min(crp, AConstants::GetIntConstant(AConstantTypes::DinoCompleteGenomeCRP)), 0);
	UpdateDNAPercent();
}

int ADinoInfo::GetCRP() const
{
	return m_iCRP;
}

// The more DNA there is, the less another base pair adds (UpdateDNAPercent the other way round).
void ADinoInfo::SetDNA(int percent)
{
	const float curve = AConstants::GetFloatConstant(AConstantTypes::CRP2DNAConstant);
	const int complete = AConstants::GetIntConstant(AConstantTypes::DinoCompleteGenomeCRP);
	float crp;
	if (curve == 0.0f)
		crp = static_cast<float>(complete) * static_cast<float>(percent) / 100.0f;
	else
	{
		const float rest = -TMath::Exp(-curve) + 1.0f;
		crp =
		    TMath::Log(1.0f + -(static_cast<float>(percent) / 100.0f * rest)) * -(static_cast<float>(complete) / curve);
	}
	m_iCRP = std::min(TMath::TruncToInt(crp) + 1, complete);
	UpdateDNAPercent();
}

void ADinoInfo::UpdateDNAPercent()
{
	const float curve = AConstants::GetFloatConstant(AConstantTypes::CRP2DNAConstant);
	const auto complete = static_cast<float>(AConstants::GetIntConstant(AConstantTypes::DinoCompleteGenomeCRP));
	const auto crp = static_cast<float>(m_iCRP);
	float percent;
	if (curve == 0.0f)
		percent = crp * 100.0f / complete;
	else
	{
		const float missing = TMath::Exp(crp * -curve / complete);
		percent = (-missing + 1.0f) * 100.0f / (1.0f + -TMath::Exp(-curve));
	}
	m_iDNALevel = static_cast<signed char>(TMath::RoundToInt(percent));
}

int ADinoInfo::GetAmountDNA() const
{
	return m_iDNALevel;
}

signed char ADinoInfo::GetDNALevel() const
{
	return m_iDNALevel;
}

bool ADinoInfo::CanCreateDino() const
{
	return !m_uiIsSpecial && m_iDNALevel >= MIN_DNA_TO_CREATE;
}

const AGeneticMod& ADinoInfo::GetDNAMod() const
{
	return m_oDNAMod;
}

AGeneticMod& ADinoInfo::GetDNAMod()
{
	return m_oDNAMod;
}

const AGeneticMod& ADinoInfo::GetDefaultDNAMod() const
{
	return m_oDefaultDNAMod;
}

AGeneticMod& ADinoInfo::GetDefaultDNAMod()
{
	return m_oDefaultDNAMod;
}

float ADinoInfo::GetIncubationPeriod(bool isSuper) const
{
	float period = 0.0f;
	switch (m_uiClass)
	{
	case CLASS_SMALL_HERBIVORE:
		period = AConstants::GetFloatConstant(AConstantTypes::DinoIncubationPeriodSH);
		break;
	case CLASS_LARGE_HERBIVORE:
		period = AConstants::GetFloatConstant(AConstantTypes::DinoIncubationPeriodLH);
		break;
	case CLASS_SMALL_CARNIVORE:
		period = AConstants::GetFloatConstant(AConstantTypes::DinoIncubationPeriodSC);
		break;
	case CLASS_LARGE_CARNIVORE:
		period = AConstants::GetFloatConstant(AConstantTypes::DinoIncubationPeriodLC);
		break;
	}
	return isSuper ? period * AConstants::GetFloatConstant(AConstantTypes::DinoIncubationPeriodSuperRate) : period;
}

int ADinoInfo::GetProductionCost(bool isBatch) const
{
	float base = 0.0f;
	switch (m_uiClass)
	{
	case CLASS_SMALL_HERBIVORE:
		base = AConstants::GetFloatConstant(AConstantTypes::DinoCostBaseSH);
		break;
	case CLASS_LARGE_HERBIVORE:
		base = AConstants::GetFloatConstant(AConstantTypes::DinoCostBaseLH);
		break;
	case CLASS_SMALL_CARNIVORE:
		base = AConstants::GetFloatConstant(AConstantTypes::DinoCostBaseSC);
		break;
	case CLASS_LARGE_CARNIVORE:
		base = AConstants::GetFloatConstant(AConstantTypes::DinoCostBaseLC);
		break;
	}
	float cost =
	    base + static_cast<float>(m_uiWorth) * AConstants::GetFloatConstant(AConstantTypes::DinoCostStarRating);
	if (isBatch)
	{
		const float extra = static_cast<float>(m_iBatchPopulation - 1) * cost *
		                    AConstants::GetFloatConstant(AConstantTypes::DinoCostExtraBatchRate);
		cost += static_cast<float>(static_cast<int>(extra));
	}
	const int step = AConstants::GetIntConstant(AConstantTypes::DinoCostRoundTo);
	return static_cast<int>(cost) / step * step;
}

int ADinoInfo::GetBatchPopulation() const
{
	return m_iBatchPopulation;
}

float ADinoInfo::GetLifeSpan(signed char dnaLevel) const
{
	if (m_uiIsSpecial)
		return AParkManager::GAMEMONTHS_TO_ACTUALSECONDS;
	if (dnaLevel < MIN_DNA_TO_CREATE)
		return 0.0f;
	const float longest = m_fLifespan * 3600.0f;
	if (dnaLevel >= FULL_DNA)
		return longest;
	// The last percent makes a jump.
	const float shortest = AConstants::GetFloatConstant(AConstantTypes::DinoLifespanMin);
	const float share = TMath::Pow(static_cast<float>(dnaLevel - MIN_DNA_TO_CREATE) / 50.0f,
	                               AConstants::GetFloatConstant(AConstantTypes::DinoLifespanNonLinearScale));
	return share * (-shortest + longest) *
	           (-AConstants::GetFloatConstant(AConstantTypes::DinoLifespanFullJumpProp) + 1.0f) +
	       shortest;
}

float ADinoInfo::GetLifeSpan() const
{
	return GetLifeSpan(m_iDNALevel);
}

ADinoConstants::Location ADinoInfo::GetRandAcqLocation() const
{
	const int locations[] = {static_cast<int>(m_uiLocation1), static_cast<int>(m_uiLocation2),
	                         static_cast<int>(m_uiLocation3),
	                         static_cast<int>(100 - m_uiLocation1 - m_uiLocation2 - m_uiLocation3)};
	const int choice = jpog::GetGameRandom().GetInt(1, 100);
	int location = 0;
	for (int sum = locations[0]; sum < choice; sum += locations[location])
		++location;
	return static_cast<ADinoConstants::Location>(location);
}

int ADinoInfo::GetPopulation() const
{
	return m_uiPopulation;
}

void ADinoInfo::IncreasePopulation(int count)
{
	m_bBeenInPark = true;
	m_uiPopulation = static_cast<unsigned char>(m_uiPopulation + count);
}

void ADinoInfo::DecreasePopulation(int count)
{
	m_uiPopulation = static_cast<unsigned char>(m_uiPopulation - count);
}

bool ADinoInfo::BeenInPark() const
{
	return m_bBeenInPark;
}

int ADinoInfo::GetCreationVO() const
{
	return m_iCreationVO;
}

void ADinoInfo::SetCreationVO(int sound)
{
	m_iCreationVO = sound;
}

void ADinoInfo::SetIndex(int index)
{
	m_iIndex = static_cast<signed char>(index);
}

bool ADinoInfo::LoadData(const TPCString& type)
{
	m_sTypeName = type;
	m_pUnitType = AUnitManager::GetUnitManager()->GetUnitType(type);
	if (!m_pUnitType)
		return false;
	const PProperties* info = m_pUnitType->GetSubSection("DinoInfo");
	const PProperties* traits = info ? m_pUnitType->GetSubSection("Traits") : nullptr;
	const PProperties* genes = traits ? m_pUnitType->GetSubSection("DNATraits") : nullptr;
	const PProperties* unit = genes ? m_pUnitType->GetSubSection("Unit") : nullptr;
	if (!unit)
		return false;

	const int rarity = ReadNumber("Rarity", info);
	if (rarity < 0 || rarity >= ADinoConstants::RARITY_COUNT)
		return false;
	m_uiRarity = static_cast<unsigned int>(rarity);
	const int flags = ReadNumber("Flags", info);
	m_uiIsRequired = (flags & 1) != 0 ? 1 : 0;
	m_uiIsSpecial = (flags & 2) != 0 ? 1 : 0;
	const int period = ReadNumber("Period", info);
	if (period < 0 || period >= ADinoConstants::PERIOD_COUNT)
		return false;
	m_uiPeriod = static_cast<unsigned int>(period) & 1;
	const int worth = ReadNumber("Worth", info);
	if (worth < 0 || worth > 5)
		return false;
	m_uiWorth = static_cast<unsigned int>(worth) & 7;

	// In percent; together they must be 100.
	int locations[ADinoConstants::LOCATION_COUNT];
	const char* const names[] = {"Loc1", "Loc2", "Loc3", "Loc4"};
	int sum = 0;
	for (int i = 0; i < ADinoConstants::LOCATION_COUNT; ++i)
	{
		locations[i] = ReadNumber(names[i], info);
		if (locations[i] < 0 || locations[i] > 100)
			return false;
		sum += locations[i];
	}
	m_uiLocation1 = static_cast<unsigned int>(locations[0]) & 0x7F;
	m_uiLocation2 = static_cast<unsigned int>(locations[1]) & 0x7F;
	m_uiLocation3 = static_cast<unsigned int>(locations[2]) & 0x7F;
	if (sum != 100)
		return false;

	int batch = 1;
	AUnitFactoryUnitType::GetUnitAttribute(batch, "Batch", info);
	m_iBatchPopulation = static_cast<signed char>(batch);
	const int dinoClass = ReadNumber("Class", info);
	if (dinoClass < 0 || dinoClass >= ADinoConstants::DINO_CLASS_COUNT)
		return false;
	m_uiClass = static_cast<unsigned int>(dinoClass) & 3;

	AUnitFactoryUnitType::GetUnitAttribute(m_fLifespan, AUnitTraits::GetTraitString(TRAIT_LIFE_SPAN), traits);
	const char* const geneNames[] = {"Aggression", "Playfulness", "Appetite", "Energy", "Speed", "LethalGene"};
	for (int i = 0; i < AGeneticMod::GENE_COUNT; ++i)
		m_oDNAMod.m_aGenes[i] = ReadGene(geneNames[i], genes);
	m_oDNAMod.m_uiVersion = 1;
	m_oDefaultDNAMod = m_oDNAMod;

	TPCString sound;
	AUnitFactoryUnitType::GetUnitAttribute(sound, "VOCreation", unit);
	m_iCreationVO = ASoundManager::FindSampleByEnumName(sound);
	return true;
}

void ADinoInfo::PreCacheModel()
{
	TPCString model;
	m_pUnitType->GetUnitAttribute(model, "Model", "Animations");
	if (model.GetCString().IsEmpty())
		return;
	TCString path;
	path.Format("%s%s", "Data/Models/", model.GetCString().GetString(0));
	m_pModel = jpog::GetAnimationSystem()->LoadModel(path);
}

void ADinoInfo::UnloadModel()
{
	if (!m_pModel)
		return;
	jpog::GetAnimationSystem()->UnloadModel(m_pModel);
	m_pModel = nullptr;
}

bool ADinoInfo::Serialise(ASaveData& data)
{
	data.PutValue("DinoTypeName", m_sTypeName);
	data.PutValue("DinoDNACRP", m_iCRP);
	data.PutValue("Selected", static_cast<int>(m_uiIsSelected));
	data.PutValue("Exposed", static_cast<int>(m_uiIsExposed));
	data.PutValue("BeenInPark", m_bBeenInPark);
	jpog::SerialiseMod(m_oDNAMod, data);
	return true;
}

// As in the original, whether the species was selected is read but not used.
bool ADinoInfo::Deserialise(ASaveData& data)
{
	RemoveFromSelectedSet();
	const unsigned short version = data.GetClassVersionMajor(m_sClass);
	data.GetValue("DinoTypeName", m_sTypeName);
	LoadData(m_sTypeName);
	data.GetValue("DinoDNACRP", m_iCRP);
	ReadFlag(data, "Selected");
	if (ReadFlag(data, "Exposed") != 0)
		m_uiIsExposed = 1;
	if (version > 1)
		data.GetValue("BeenInPark", m_bBeenInPark);
	UpdateDNAPercent();
	jpog::DeserialiseMod(m_oDNAMod, data);
	return true;
}
