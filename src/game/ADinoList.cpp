#include "game/ADinoList.h"

#include "game/AConstants.h"
#include "game/ADNAItem.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/ASoundManager.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "game/SaveSection.h"
#include "game/WeightedChoice.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>
#include <utility>

using jpog::WeightedChoice;
using Toshi::TArray;
using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(ADinoList, TObject, 0x10000)

namespace
{

constexpr int FULL_DNA = 100;

// The music for the first dinosaur of a species.
enum : int
{
	MUSIC_BRACHIOSAURUS = 0x1,
	MUSIC_HERBIVORE = 0xF,
	MUSIC_CARNIVORE = 0x10,
	MUSIC_TYRANNOSAURUS = 0x16,
	MUSIC_SPINOSAURUS = 0x17
};

// Which species the park starts with: cheap ones rather than valuable ones, and small ones rather than large ones.
int GetInitialWeight(const ADinoInfo& dino, int preferredEatGroup)
{
	const auto stars = static_cast<float>(5 - dino.GetWorth());
	int weight = TMath::RoundToInt(TMath::Pow(stars, 3.0f));
	if (dino.GetFoodGroup() == preferredEatGroup)
		weight *= 2;
	return dino.GetSizeGroup() == 0 ? weight * 2 : weight;
}

bool CanFindFossils(const ADinoInfo& dino)
{
	return !dino.IsSpecial() && dino.IsSelectedSet();
}

} // namespace

ADinoList::ADinoList() : m_iNumDinoTypes(0), m_iPopulation(0), m_aClassPopulation()
{
}

ADinoList::~ADinoList() = default;

void ADinoList::Create()
{
	LoadDinoList();
}

void ADinoList::LoadDinoList()
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load("Data/DinoList.ini", properties))
		return;
	const PPropertyValue* types = properties.GetProperty(TSystem::GetCStringPool()->Get("DinoList"));
	const PPropertyValueArray* array = types ? types->GetArray() : nullptr;
	if (!array || !array->CanBeTypeArray(PPropertyValue::TYPE_TPCSTRING, -1))
		return;
	const TArray<PPropertyValue>& names = array->GetValues();
	m_iNumDinoTypes = std::min(names.GetNumElements(), static_cast<int>(std::size(m_aDinos)));
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		m_aDinos[i].LoadData(names[i].GetTPCString());
}

int ADinoList::GetNumDinoTypes() const
{
	return m_iNumDinoTypes;
}

const ADinoInfo* ADinoList::GetDinoInfo(int index) const
{
	return &m_aDinos[index];
}

int ADinoList::FindDinosaur(const TPCString& type)
{
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		if (m_aDinos[i].GetTypeName().GetCString().CompareNoCase(type.GetCString().GetString(0), -1) == 0)
			return i;
	return -1;
}

int ADinoList::FindDinosaur(const char* type)
{
	return FindDinosaur(TSystem::GetCStringPool()->Get(type));
}

int ADinoList::GetDinoPop() const
{
	return m_iPopulation;
}

int ADinoList::GetMaxDinoPop() const
{
	return AConstants::GetIntConstant(AConstantTypes::MaxDinoPopulation);
}

bool ADinoList::AtMaximumDinoCapacity() const
{
	return GetMaxDinoPop() <= m_iPopulation;
}

int ADinoList::GetDinoPopForClass(ADinoConstants::DinoClass dinoClass) const
{
	return m_aClassPopulation[dinoClass];
}

int ADinoList::GetDinoPopForGroup(ADinoConstants::DinoClassEatGroup group) const
{
	if (group == 0)
		return m_aClassPopulation[0] + m_aClassPopulation[1];
	return group == 1 ? m_aClassPopulation[2] + m_aClassPopulation[3] : 0;
}

int ADinoList::GetDinoPopForGroup(ADinoConstants::DinoClassSizeGroup group) const
{
	if (group == 0)
		return m_aClassPopulation[0] + m_aClassPopulation[2];
	return group == 1 ? m_aClassPopulation[1] + m_aClassPopulation[3] : 0;
}

int ADinoList::GetNumIncompleteDinoTypes() const
{
	return static_cast<int>(std::count_if(m_aDinos, m_aDinos + m_iNumDinoTypes, [](const ADinoInfo& dino)
	                                      { return dino.IsSelectedSet() && dino.GetDNALevel() < FULL_DNA; }));
}

int ADinoList::GetNumExistingPopulationDinoTypes() const
{
	return static_cast<int>(std::count_if(m_aDinos, m_aDinos + m_iNumDinoTypes,
	                                      [](const ADinoInfo& dino) { return dino.GetPopulation() > 0; }));
}

int ADinoList::GetNumCanCreateDinoTypes() const
{
	return static_cast<int>(std::count_if(m_aDinos, m_aDinos + m_iNumDinoTypes,
	                                      [](const ADinoInfo& dino) { return dino.CanCreateDino(); }));
}

int ADinoList::GetTotalDNALevelOfAllDinos() const
{
	int total = 0;
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		total += m_aDinos[i].GetDNALevel();
	return total;
}

int ADinoList::GetTotalDinoStarRatingInPark()
{
	int total = 0;
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		if (m_aDinos[i].GetPopulation() > 0)
			total += m_aDinos[i].GetWorth();
	return total;
}

void ADinoList::RefreshDinoSpeciesCounts()
{
	AParkManager::GetParkStats()->SetStatistic(AParkStatistics::STATISTIC_DINO_SPECIES,
	                                           static_cast<float>(GetNumExistingPopulationDinoTypes()));
}

int ADinoList::GetDinoTypeForAcquisition(ADinoConstants::ItemType itemType) const
{
	WeightedChoice<float> choice;
	for (int i = 0; i < m_iNumDinoTypes; ++i)
	{
		const ADinoInfo& dino = m_aDinos[i];
		float weight = 0.0f;
		if (CanFindFossils(dino))
		{
			weight = 1.0f + dino.GetCommonRatingFromWorth() *
			                    AConstants::GetFloatConstant(AConstantTypes::FossilItemSpeciesCommonModifier);
			if (dino.GetDNALevel() >= FULL_DNA)
				weight *= AConstants::GetFloatConstant(AConstantTypes::FossilItemFullDNAModifier);
			if (itemType != ADinoConstants::ITEM_TYPE_AMBER && dino.IsExposed())
				weight *= AConstants::GetFloatConstant(AConstantTypes::FossilItemExposedModifier);
		}
		choice.Add(weight);
	}
	return choice.GetTotal() == 0.0f ? -1 : choice.Choose();
}

int ADinoList::GetRandomDinoType()
{
	WeightedChoice<int> choice;
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		choice.Add(m_aDinos[i].CanCreateDino() ? 1 : 0);
	return choice.Choose();
}

AUnit* ADinoList::SpawnNewDinosaur(int index, const TVector3& position, const TVector3& facing)
{
	return AUnitManager::GetUnitManager()->CreateUnit(m_aDinos[index].GetTypeName(), position, facing);
}

AUnit* ADinoList::SpawnNewDinosaur(int index)
{
	return SpawnNewDinosaur(index, TVector3::VEC_ZERO, TVector3::VEC_POSX);
}

void ADinoList::HaveCreatedDinosaur(int index)
{
	ADinoInfo& dino = m_aDinos[index];
	++m_iPopulation;
	++m_aClassPopulation[dino.GetDinoClass()];
	if (!dino.BeenInPark())
	{
		ASoundManager::GetInstance()->PlaySound(dino.GetCreationVO());
		Toshi::TCStringPool& strings = *TSystem::GetCStringPool();
		const TPCString& type = dino.GetTypeName();
		int music = MUSIC_HERBIVORE;
		if (type.Compare(strings.Get("trex")) == 0)
			music = MUSIC_TYRANNOSAURUS;
		else if (type.Compare(strings.Get("spino")) == 0)
			music = MUSIC_SPINOSAURUS;
		else if (type.Compare(strings.Get("brach")) == 0)
			music = MUSIC_BRACHIOSAURUS;
		else if (dino.GetFoodGroup() == 1)
			music = MUSIC_CARNIVORE;
		// The quiet ones don't interrupt other music.
		const bool isQuiet = music == MUSIC_BRACHIOSAURUS || music == MUSIC_HERBIVORE;
		if (!isQuiet || !jpog::IsMusicPlaying())
			jpog::PlayMusic(music, 0.25f);
	}
	dino.IncreasePopulation(1);
}

void ADinoList::HaveDestroyedDinosaur(AUnit* unit)
{
	ADinoInfo& dino = m_aDinos[static_cast<AUnitDinosaur*>(unit)->GetDinoIndex()];
	--m_iPopulation;
	--m_aClassPopulation[dino.GetDinoClass()];
	dino.DecreasePopulation(1);
}

void ADinoList::ProcessDNAItem(ADNAItem& item)
{
	m_aDinos[item.GetDinoIndex()].AddCRP(item.GetCRP());
}

void ADinoList::SetDNA(const TPCString& type, int percent)
{
	const int index = FindDinosaur(type);
	if (index != -1)
		m_aDinos[index].SetDNA(percent);
}

// Two species, first rather a herbivore and then rather a carnivore, and a little of the others.
void ADinoList::AddInitialDNA()
{
	if (jpog::IsMissionRunning())
		return;
	const int firstDNA = AConstants::GetIntConstant(AConstantTypes::DinoGiveInitialDNA);
	if (jpog::IsCheatMode())
	{
		CheatGiveAllDNA(firstDNA);
		return;
	}
	WeightedChoice<int> firstChoice;
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		firstChoice.Add(CanFindFossils(m_aDinos[i]) ? GetInitialWeight(m_aDinos[i], 0) : 0);
	if (firstChoice.GetTotal() == 0)
		return;
	const int first = firstChoice.Choose();
	m_aDinos[first].SetDNA(firstDNA);

	int second = -1;
	const int secondDNA = AConstants::GetIntConstant(AConstantTypes::DinoGive2ndInitialDNA);
	if (secondDNA > 0)
	{
		WeightedChoice<int> secondChoice;
		for (int i = 0; i < m_iNumDinoTypes; ++i)
			secondChoice.Add(i != first && CanFindFossils(m_aDinos[i]) ? GetInitialWeight(m_aDinos[i], 1) : 0);
		if (secondChoice.GetTotal() == 0)
			return;
		second = secondChoice.Choose();
		m_aDinos[second].SetDNA(secondDNA);
	}
	const int restDNA = AConstants::GetIntConstant(AConstantTypes::DinoGiveRestInitialDNA);
	if (restDNA <= 0)
		return;
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		if (i != first && i != second && CanFindFossils(m_aDinos[i]))
			m_aDinos[i].SetDNA(restDNA);
}

void ADinoList::CheatGiveAllDNA(int percent)
{
	for (int i = 0; i < m_iNumDinoTypes; ++i)
	{
		m_aDinos[i].PutInSelectedSet();
		m_aDinos[i].SetDNA(percent);
	}
}

void ADinoList::CheatGiveAllInitialDNA()
{
	CheatGiveAllDNA(AConstants::GetIntConstant(AConstantTypes::DinoMinimumHatchableDNA));
}

void ADinoList::CheatGiveAllFullDNA()
{
	CheatGiveAllDNA(FULL_DNA);
}

void ADinoList::CheatGiveValidDNA(int percent)
{
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		if (m_aDinos[i].IsSelectedSet())
			m_aDinos[i].SetDNA(percent);
}

void ADinoList::CheatGiveValidInitialDNA()
{
	CheatGiveValidDNA(50);
}

void ADinoList::CheatGiveValidFullDNA()
{
	CheatGiveValidDNA(FULL_DNA);
}

bool ADinoList::ExpandDinoMask(unsigned int mask, TArray<int>& indices)
{
	indices.Clear();
	for (int i = 0; i < std::min(m_iNumDinoTypes, 32); ++i)
		if ((mask & (1u << i)) != 0)
			indices.Push(i);
	return indices.GetNumElements() > 0;
}

void ADinoList::SortDinoArray(TArray<int>& indices, CompareFunction compare, CompareFunction compareEqual)
{
	const int count = indices.GetNumElements();
	for (int i = 0; i < count; ++i)
	{
		int first = i;
		for (int j = i + 1; j < count; ++j)
		{
			const ADinoInfo* dino = &m_aDinos[indices[j]];
			int order = compare(dino, &m_aDinos[indices[first]]);
			if (order == 0 && compareEqual)
				order = compareEqual(dino, &m_aDinos[indices[first]]);
			if (order < 0)
				first = j;
		}
		if (first != i)
			std::swap(indices[i], indices[first]);
	}
}

int ADinoList::DinoCompareName(const ADinoInfo* a, const ADinoInfo* b)
{
	return a->GetScreenName().GetLocalisedString().Compare(b->GetScreenName().GetLocalisedString().GetString(0), -1);
}

int ADinoList::DinoCompareNameReverse(const ADinoInfo* a, const ADinoInfo* b)
{
	return -DinoCompareName(a, b);
}

int ADinoList::DinoCompareWorth(const ADinoInfo* a, const ADinoInfo* b)
{
	return a->GetWorth() - b->GetWorth();
}

int ADinoList::DinoCompareWorthReverse(const ADinoInfo* a, const ADinoInfo* b)
{
	return -DinoCompareWorth(a, b);
}

void ADinoList::UnloadAllModels()
{
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		m_aDinos[i].UnloadModel();
}

bool ADinoList::Serialise(ASaveData& data)
{
	data.PutValue("NumDinoTypes", m_iNumDinoTypes);
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		jpog::SerialiseSection(data, m_aDinos[i]);
	return true;
}

bool ADinoList::Deserialise(ASaveData& data)
{
	data.GetValue("NumDinoTypes", m_iNumDinoTypes);
	for (int i = 0; i < m_iNumDinoTypes; ++i)
		jpog::DeserialiseSection(data, m_aDinos[i]);
	return true;
}
