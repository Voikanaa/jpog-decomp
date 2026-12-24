#include "game/ADiseaseManager.h"

#include "game/AActiveUnit.h"
#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/AResearchManager.h"
#include "game/ASaveData.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <vector>

using jpog::DiseasedUnit;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TManagedPtr;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(ADiseaseManager, TObject, 0x10000)

const TCString ADiseaseManager::m_aoIconName[DISEASE_COUNT] = {TCString("ResearchIcon_VaccFlu"),
                                                               TCString("ResearchIcon_VaccDinoBelly"),
                                                               TCString("ResearchIcon_VaccTicks"),
                                                               TCString("ResearchIcon_VaccFlu"),
                                                               TCString("ResearchIcon_VaccRabies"),
                                                               TCString("ResearchIcon_VaccBumblefoot"),
                                                               TCString("ResearchIcon_VaccGastricPoisoning")};

namespace
{

constexpr int CHEAT_NO_DISEASES = 11;

struct Disease
{
	float chance; // that a dinosaur gets it at a check
	float unused1;
	float minSeverity;
	float maxSeverity;
	float unused2;
	float vaccineCost;
	float unused3;
};

const Disease DISEASES[DISEASE_COUNT] = {
    {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},     {0.6f, 0.5f, 0.1f, 0.7f, 1.0f, 300.0f, -1.0f},
    {0.4f, 0.6f, 0.1f, 0.7f, 1.0f, 400.0f, -1.0f},  {0.5f, 0.6f, 0.5f, 0.5f, 2.0f, 300.0f, -1.0f},
    {0.3f, 0.0f, 1.0f, 1.0f, 1.0f, 1000.0f, -1.0f}, {0.7f, 0.7f, 0.1f, 0.1f, 1.0f, 400.0f, -1.0f},
    {0.5f, 0.1f, 0.8f, 0.8f, 1.0f, 800.0f, -1.0f}};

bool IsSaved(const DiseasedUnit& node)
{
	AUnit* unit = AUnit::GetUnitFromProxy(node.m_pUnit);
	return unit && !unit->IsDying() && unit->IsSerialiseable();
}

} // namespace

DISEASE_TYPES jpog::ReadDisease(const PPropertyValue& name)
{
	static const char* const NAMES[DISEASE_COUNT] = {"None",   "DINO_BELLY", "TICK_INFESTATION", "DINO_FLU",
	                                                 "RABIES", "BUMBLEFOOT", "GASTRIC_POISON"};
	if (name.IsType(PPropertyValue::TYPE_TPCSTRING))
		for (int i = 0; i < DISEASE_COUNT; ++i)
			if (name.GetTPCString().GetCString().CompareNoCase(NAMES[i], -1) == 0)
				return static_cast<DISEASE_TYPES>(i);
	return static_cast<DISEASE_TYPES>(0);
}

ADiseaseManager::ADiseaseManager()
    : m_fLastCheck(AParkManager::GetParkTime()->GetTotalGameMonths()), m_abDiseaseFound(), m_abVaccineFound(),
      m_iNumDiseasesFound(0), m_iNumVaccinesFound(0), m_apIcons()
{
}

ADiseaseManager::~ADiseaseManager() = default;

bool ADiseaseManager::Create()
{
	for (int i = 0; i < DISEASE_COUNT; ++i)
		m_apIcons[i] = jpog::FindTextureSection(TSystem::GetCStringPool()->Get(m_aoIconName[i].GetString(0)));
	return true;
}

void ADiseaseManager::Update(float time)
{
	const float now = AParkManager::GetParkTime()->GetTotalGameMonths();
	if (now + -m_fLastCheck >= AConstants::GetFloatConstant(AConstantTypes::DiseasePeriodCheck))
	{
		DiseaseCheck();
		m_fLastCheck = now;
	}
	for (DiseasedUnit *node = m_oUnits.Begin(), *next; node != m_oUnits.End(); node = next)
	{
		next = node->Next();
		AUnit* unit = AUnit::GetUnitFromProxy(node->m_pUnit);
		if (unit && unit->IsSick())
		{
			unit->UpdateSickness(time);
			continue;
		}
		m_oUnits.Remove(node);
		delete node;
		if (unit && unit->IsActiveUnit())
			static_cast<AActiveUnit*>(unit)->SetSick(false);
	}
}

bool ADiseaseManager::DiseaseCheck()
{
	if (jpog::IsCheatActive(CHEAT_NO_DISEASES))
		return true;
	const ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	const int numChecks = GetNumDinosToCheck();
	Toshi::TRandom& random = jpog::GetGameRandom();
	const int type = random.GetInt(1, DISEASE_COUNT);
	const Disease& disease = DISEASES[type];
	const float severity = disease.minSeverity + random.GetFloat() * (-disease.minSeverity + disease.maxSeverity);
	std::vector<int> chosen;
	for (int i = 0; i < dinos.GetNumDinoTypes(); ++i)
	{
		const ADinoInfo& dino = *dinos.GetDinoInfo(i);
		if (dino.GetPopulation() <= 0)
			continue;
		int numSick = 0;
		for (int j = 0; j < numChecks; ++j)
			if (random.GetFloat() < disease.chance)
				++numSick;
		numSick = std::min(numSick, dino.GetPopulation());
		if (numSick <= 0)
			continue;

		chosen.clear();
		while (static_cast<int>(chosen.size()) < numSick)
		{
			const int index = random.GetInt(dino.GetPopulation());
			if (!InArray(chosen.data(), static_cast<int>(chosen.size()), index))
				chosen.push_back(index);
		}
		int index = 0; // among the units of the species
		Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
		for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		{
			if (unit->IsDying() || unit->GetTypeInfo() != dino.GetUnitTypeInfo())
				continue;
			if (InArray(chosen.data(), numSick, index) && unit->MakeSick(static_cast<unsigned int>(type), severity))
				AddDiseasedUnit(unit->GetUID());
			++index;
		}
	}
	return true;
}

int ADiseaseManager::GetNumDinosToCheck()
{
	const float years = AParkManager::GetParkTime()->GetTotalGameYears();
	if (years >= 11.0f)
		return 5;
	if (years >= 7.0f)
		return 4;
	if (years >= 2.0f)
		return 3;
	return years >= 1.0f ? 2 : 0;
}

bool ADiseaseManager::AddDiseasedUnit(unsigned int id)
{
	auto* node = new DiseasedUnit;
	AUnitManager::GetUnitManager()->UnitRetrieveByUID(id, node->m_pUnit);
	m_oUnits.InsertTail(node);
	return true;
}

void ADiseaseManager::FoundDisease(DISEASE_TYPES disease)
{
	if (m_abDiseaseFound[disease])
		return;
	m_abDiseaseFound[disease] = true;
	++m_iNumDiseasesFound;
	AParkManager::GetResearchManager()->UpdateItems();
}

bool ADiseaseManager::IsDiseaseFound(DISEASE_TYPES disease) const
{
	return m_abDiseaseFound[disease];
}

int ADiseaseManager::NumDiseasesFound() const
{
	return m_iNumDiseasesFound;
}

void ADiseaseManager::FoundVaccine(DISEASE_TYPES disease)
{
	if (m_abVaccineFound[disease])
		return;
	m_abVaccineFound[disease] = true;
	++m_iNumVaccinesFound;
	AParkManager::GetResearchManager()->UpdateItems();
}

bool ADiseaseManager::IsVaccineFound(DISEASE_TYPES disease) const
{
	return m_abVaccineFound[disease];
}

int ADiseaseManager::NumVaccinesFound() const
{
	return m_iNumVaccinesFound;
}

float ADiseaseManager::GetVaccineCost(DISEASE_TYPES disease) const
{
	return DISEASES[disease].vaccineCost;
}

Toshi::TGUITextureSection* ADiseaseManager::GetDiseaseIconTexture(DISEASE_TYPES disease)
{
	return m_apIcons[disease];
}

bool ADiseaseManager::InArray(const int* values, int count, int value)
{
	return std::find(values, values + count, value) != values + count;
}

bool ADiseaseManager::Serialise(ASaveData& data)
{
	int count = 0;
	for (DiseasedUnit* node = m_oUnits.Begin(); node != m_oUnits.End(); node = node->Next())
		if (IsSaved(*node))
			++count;
	data.PutValue("SickUnits", count);
	for (DiseasedUnit* node = m_oUnits.Begin(); node != m_oUnits.End(); node = node->Next())
		if (IsSaved(*node))
			AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, node->m_pUnit);
	data.PutValue("LastCheck", m_fLastCheck);
	data.PutValue("NumberOfDiseases", static_cast<int>(DISEASE_COUNT));
	// As in the original, the vaccines are not saved: both values are about the disease.
	for (const bool& isFound : m_abDiseaseFound)
	{
		data.PutValue("DiseaseFound", isFound);
		data.PutValue("VaccineFound", isFound);
	}
	data.PutValue("NumDiseasesFound", m_iNumDiseasesFound);
	data.PutValue("NumVaccinesFound", m_iNumVaccinesFound);
	return true;
}

bool ADiseaseManager::Deserialise(ASaveData& data)
{
	int count = 0;
	data.GetValue("SickUnits", count);
	for (int i = 0; i < count; ++i)
	{
		TManagedPtr<AUnitProxy> proxy;
		AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, proxy);
		const AUnit* unit = AUnit::GetUnitFromProxy(proxy);
		if (unit)
			AddDiseasedUnit(unit->GetUID());
	}
	data.GetValue("LastCheck", m_fLastCheck);
	int numDiseases = 0;
	data.GetValue("NumberOfDiseases", numDiseases);
	for (bool& isFound : m_abDiseaseFound)
	{
		data.GetValue("DiseaseFound", isFound);
		data.GetValue("VaccineFound", isFound);
	}
	data.GetValue("NumDiseasesFound", m_iNumDiseasesFound);
	data.GetValue("NumVaccinesFound", m_iNumVaccinesFound);
	return true;
}
