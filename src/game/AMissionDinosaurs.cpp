#include "game/ADNAManager.h"
#include "game/ADinoInfo.h"
#include "game/ADinoList.h"
#include "game/ADiseaseManager.h"
#include "game/AHatcheryComponent.h"
#include "game/AMission.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AVisitorInterface.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"

using Toshi::TPCString;
using Toshi::TSystem;

// The functions of missions for dinosaurs and visitors.

namespace
{

constexpr float RAMPAGE_TIME = 10.0f;
constexpr unsigned int NO_ATTACK_CARNIVORE = 1;
constexpr unsigned int NO_ATTACK_HERBIVORE = 2;
constexpr int CHEAT_NO_COMA = 14;

enum SpeciesSet : int
{
	SPECIES_EXHIBITION, // seven famous ones
	SPECIES_TREX = 3,
	SPECIES_CARNIVORES,
	SPECIES_HERBIVORES,
	SPECIES_ALL
};

TPCString GetPooled(const char* name)
{
	return TSystem::GetCStringPool()->Get(name);
}

TPCString GetPooled(const AParam& name)
{
	return TSystem::GetCStringPool()->Get(name.GetString());
}

ADinoList& GetSpecies()
{
	return *AParkManager::GetDNAManager()->GetDinoList();
}

bool IsCarnivore(const ADinoInfo& species)
{
	return species.GetFoodGroup() == static_cast<ADinoConstants::DinoClassEatGroup>(1);
}

AUnit* GetUnit(const AUnitProxyNode& node)
{
	return node.m_pUnit ? node.m_pUnit->GetUnit() : nullptr;
}

// Calls the function for each dinosaur until it gives false.
template <typename Function> void ForEachDinosaur(Function function)
{
	Toshi::TNodeList<AUnitProxyNode>& nodes =
	    AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_DINOSAURS);
	for (AUnitProxyNode* node = nodes.Begin(); node != nodes.End();)
	{
		AUnitProxyNode* next = node->Next();
		if (AUnit* unit = GetUnit(*node))
		{
			if (!function(static_cast<AUnitDinosaur&>(*unit)))
				return;
		}
		node = next;
	}
}

int CountSpecies(bool carnivores)
{
	const ADinoList& species = GetSpecies();
	int count = 0;
	for (int i = 0; i < species.GetNumDinoTypes(); ++i)
	{
		if (IsCarnivore(*species.GetDinoInfo(i)) == carnivores)
			++count;
	}
	return count;
}

template <typename Predicate> int CountDinosaurUnits(Predicate predicate)
{
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	int count = 0;
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && unit->IsDinosaur() && unit->IsA(AActiveUnit::m_sClass) &&
		    predicate(static_cast<const AActiveUnit&>(*unit)))
			++count;
	}
	return count;
}

} // namespace

bool AMission::IsSpeciesInSet(int set, const ADinoInfo* species) const
{
	switch (set)
	{
	case SPECIES_EXHIBITION:
		for (const char* name : {"trex", "raptor", "brach", "tricera", "dilopho", "para", "galli"})
		{
			if (species->GetTypeName() == GetPooled(name))
				return true;
		}
		return false;
	case SPECIES_TREX:
		// Quirk `mission-trex`: the species has a small name.
		return species->GetTypeName() == GetPooled("TRex");
	case SPECIES_CARNIVORES:
		return IsCarnivore(*species);
	case SPECIES_HERBIVORES:
		return !IsCarnivore(*species);
	case SPECIES_ALL:
		return true;
	default:
		return false;
	}
}

// Sets a variable to the bits of the species that live in the park and gives their number.
AParam AMission::SetupSpeciesArray(const AParams& arguments, AParams& variables)
{
	const ADinoList& species = GetSpecies();
	int mask = 0;
	int count = 0;
	for (int i = 0; i < species.GetNumDinoTypes(); ++i)
	{
		if (species.GetDinoInfo(i)->GetPopulation() > 0)
		{
			mask |= 1 << (i & 31);
			++count;
		}
	}
	variables.SetParam(arguments.GetParam(0).GetInt32(), mask);
	return count;
}

// The bits of the species of a set.
AParam AMission::SetupRequiredSpecies(const AParams& arguments, AParams&)
{
	const int set = arguments.GetParam(0).GetInt32();
	const ADinoList& species = GetSpecies();
	int mask = 0;
	for (int i = 0; i < species.GetNumDinoTypes(); ++i)
	{
		if (IsSpeciesInSet(set, species.GetDinoInfo(i)))
			mask |= 1 << (i & 31);
	}
	return mask;
}

// Those of a variable's species that live in the park.
AParam AMission::SpeciesExhibited(const AParams& arguments, AParams& variables)
{
	const int wanted = jpog::MissionHelpers::GetVarInt(arguments, 0, variables);
	const ADinoList& species = GetSpecies();
	int mask = 0;
	for (int i = 0; i < species.GetNumDinoTypes(); ++i)
	{
		const int bit = 1 << (i & 31);
		if ((bit & wanted) != 0 && species.GetDinoInfo(i)->GetPopulation() > 0)
			mask |= bit;
	}
	return mask;
}

AParam AMission::GetDinoCount(const AParams&, AParams&)
{
	return GetSpecies().GetDinoPop();
}

// Quirk `mission-carnivore-types`: of all species in the game.
AParam AMission::GetCarnivoreTypeCount(const AParams&, AParams&)
{
	return CountSpecies(true);
}

AParam AMission::GetHerbivoreTypeCount(const AParams&, AParams&)
{
	return CountSpecies(false);
}

AParam AMission::GetSpeciesCount(const AParams& arguments, AParams&)
{
	ADinoList& species = GetSpecies();
	const int index = species.FindDinosaur(GetPooled(arguments.GetParam(0)));
	return index != -1 ? static_cast<int>(species.GetDinoInfo(index)->GetPopulation()) : 0;
}

// Quirk `mission-unit-dying`: also if it is dying.
AParam AMission::UnitExists(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (type == unit->GetTypeInfo()->GetTypeName())
			return true;
	}
	return false;
}

// How many dinosaurs of the species the first hatchery that hatches it still makes.
AParam AMission::CurrentHatching(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsBuilding() || unit->IsDying() || GetPooled("hatchery") != unit->GetTypeInfo()->GetTypeName())
			continue;
		const auto* hatchery = static_cast<const AHatcheryComponent*>(
		    static_cast<AUnitBuilding*>(unit)->GetComponent(AHatcheryComponent::m_sClass));
		if (!hatchery || hatchery->GetCurrentDinoType() < 0 || hatchery->GetNumberDemanded() <= 0)
			continue;
		if (GetSpecies().GetDinoInfo(hatchery->GetCurrentDinoType())->GetTypeName() == type)
			return hatchery->GetNumberDemanded();
	}
	return 0;
}

AParam AMission::GetSickDinoCount(const AParams&, AParams&)
{
	return CountDinosaurUnits([](const AActiveUnit& dinosaur) { return dinosaur.IsSick(); });
}

AParam AMission::GetEnragedDinoCount(const AParams&, AParams&)
{
	return CountDinosaurUnits([](const AActiveUnit& dinosaur) { return dinosaur.IsEnraged(); });
}

AParam AMission::SetDinoDNA(const AParams& arguments, AParams&)
{
	GetSpecies().SetDNA(GetPooled(arguments.GetParam(0)), arguments.GetParam(1).GetInt32());
	return true;
}

AParam AMission::SetAllSpeciesDinoDNA(const AParams& arguments, AParams&)
{
	const int percent = arguments.GetParam(0).GetInt32();
	ADinoList& species = GetSpecies();
	for (int i = 0; i < species.GetNumDinoTypes(); ++i)
		species.SetDNA(species.GetDinoInfo(i)->GetTypeName(), percent);
	return 0;
}

AParam AMission::GetDinoDNA(const AParams& arguments, AParams&)
{
	ADinoList& species = GetSpecies();
	const int index = species.FindDinosaur(GetPooled(arguments.GetParam(0)));
	return index != -1 ? static_cast<int>(species.GetDinoInfo(index)->GetDNALevel()) : 0;
}

AParam AMission::SetDinoLysineLevel(const AParams&, AParams&)
{
	return true;
}

AParam AMission::CheckDinoLysineLevels(const AParams&, AParams&)
{
	return false;
}

// The set of species and the stress. Only for the set of the T-Rex, the carnivores and all.
AParam AMission::SetDinoStress(const AParams& arguments, AParams&)
{
	const int set = arguments.GetParam(0).GetInt32();
	const float stress = arguments.GetParam(1).GetFloat();
	if (set != SPECIES_TREX && set != SPECIES_CARNIVORES && set != SPECIES_ALL)
		return true;
	ForEachDinosaur(
	    [&](AUnitDinosaur& dinosaur)
	    {
		    const ADinoInfo& species = *dinosaur.GetDinoInfo();
		    if (set == SPECIES_TREX && species.GetTypeName() != GetPooled("trex"))
			    return true;
		    if (set == SPECIES_CARNIVORES && !IsCarnivore(species))
			    return true;
		    dinosaur.SetVar(AActiveUnit::VAR_STRESS, stress);
		    if (dinosaur.IsRampaging())
			    dinosaur.AUnitDinosaur::SetRampageTime(RAMPAGE_TIME);
		    return true;
	    });
	return true;
}

AParam AMission::GetDinoTypeCount(const AParams& arguments, AParams&)
{
	const int set = arguments.GetParam(0).GetInt32();
	int count = 0;
	ForEachDinosaur(
	    [&](const AUnitDinosaur& dinosaur)
	    {
		    if (!dinosaur.IsUnitDead() && IsSpeciesInSet(set, dinosaur.GetDinoInfo()))
			    ++count;
		    return true;
	    });
	return count;
}

AParam AMission::SetAllCarnivoresHungry(const AParams&, AParams&)
{
	ForEachDinosaur(
	    [](AUnitDinosaur& dinosaur)
	    {
		    if (dinosaur.IsCarnivore())
			    dinosaur.SetVar(AActiveUnit::VAR_FOOD_ENERGY, 0.0f);
		    return true;
	    });
	return true;
}

AParam AMission::VaccinateAllDinosaurs(const AParams&, AParams&)
{
	ForEachDinosaur(
	    [](AUnitDinosaur& dinosaur)
	    {
		    for (unsigned int disease = 0; disease < DISEASE_COUNT; ++disease)
			    dinosaur.Vaccinate(disease);
		    dinosaur.SetVar(AActiveUnit::VAR_AGE, 0.0f);
		    return true;
	    });
	return true;
}

// Those of a set don't need anything and leave each other alone.
AParam AMission::SetDinoTypeToMissionMode(const AParams& arguments, AParams&)
{
	const int set = arguments.GetParam(0).GetInt32();
	ForEachDinosaur(
	    [&](AUnitDinosaur& dinosaur)
	    {
		    if (dinosaur.IsUnitDead() || !IsSpeciesInSet(set, dinosaur.GetDinoInfo()))
			    return true;
		    dinosaur.SetDisallowRestState(true);
		    dinosaur.SetVar(AActiveUnit::VAR_FOOD_ENERGY, 1.0f);
		    dinosaur.SetVar(AActiveUnit::VAR_WATER, 1.0f);
		    dinosaur.SetVar(AActiveUnit::VAR_WASTE, 0.0f);
		    dinosaur.SetVar(AActiveUnit::VAR_SLEEPYNESS, 0.0f);
		    dinosaur.SetVar(AActiveUnit::VAR_USABLE_ENERGY, 1.0f);
		    dinosaur.SetNoAttackEnable(true);
		    dinosaur.SetNoAttackFlags(dinosaur.IsCarnivore() ? NO_ATTACK_CARNIVORE : NO_ATTACK_HERBIVORE);
		    return true;
	    });
	return 0;
}

AParam AMission::SetDinoTypeToIdle(const AParams& arguments, AParams&)
{
	const int set = arguments.GetParam(0).GetInt32();
	ForEachDinosaur(
	    [&](AUnitDinosaur& dinosaur)
	    {
		    if (dinosaur.IsUnitDead() || !IsSpeciesInSet(set, dinosaur.GetDinoInfo()))
			    return true;
		    dinosaur.SetVar(AActiveUnit::VAR_FOOD_ENERGY, 1.0f);
		    dinosaur.SetVar(AActiveUnit::VAR_WATER, 1.0f);
		    dinosaur.SetVar(AActiveUnit::VAR_USABLE_ENERGY, 1.0f);
		    for (const unsigned int variable :
		         {AActiveUnit::VAR_WASTE, AActiveUnit::VAR_SLEEPYNESS, AActiveUnit::VAR_SEDATE,
		          AActiveUnit::VAR_SOCIALIZE, AActiveUnit::VAR_STRESS, AActiveUnit::VAR_SICKNESS,
		          AActiveUnit::VAR_TERRITORY, AActiveUnit::VAR_HUNT})
			    dinosaur.SetVar(variable, 0.0f);
		    if (dinosaur.IsComatose())
			    dinosaur.ClearComatose();
		    return true;
	    });
	return 0;
}

// The variable, its value and how often.
AParam AMission::SetRandomDinosToState(const AParams& arguments, AParams& variables)
{
	const int count = arguments.GetParam(2).GetInt32();
	for (int i = 0; i < count; ++i)
		SetRandomDinoToState(arguments, variables);
	return true;
}

AParam AMission::SetRandomDinoToState(const AParams& arguments, AParams&)
{
	const int variable = arguments.GetParam(0).GetInt32();
	const float value = arguments.GetParam(1).GetFloat();
	const int count = AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_DINOSAURS).Count();
	if (count == 0)
		return true;
	const int chosen = jpog::GetGameRandom().GetInt(0, count);
	int index = 0;
	Toshi::TNodeList<AUnitProxyNode>& nodes =
	    AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_DINOSAURS);
	for (AUnitProxyNode* node = nodes.Begin(); node != nodes.End(); node = node->Next(), ++index)
	{
		AUnit* unit = GetUnit(*node);
		if (index == chosen && unit)
		{
			unit->SetVar(static_cast<unsigned int>(variable), value);
			break;
		}
	}
	return true;
}

// Whether any dinosaur of the species is.
AParam AMission::IsSedated(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	bool isSedated = false;
	ForEachDinosaur(
	    [&](const AUnitDinosaur& dinosaur)
	    {
		    isSedated =
		        dinosaur.GetDinoInfo()->GetTypeName() == type && dinosaur.GetCurrentDrive() == AActiveUnit::VAR_SEDATE;
		    return !isSedated;
	    });
	return isSedated;
}

AParam AMission::DisableDinoComatose(const AParams&, AParams&)
{
	jpog::ActivateCheat(CHEAT_NO_COMA);
	return true;
}

AParam AMission::GetVisitorFatalities(const AParams&, AParams&)
{
	PPropertyValue count;
	AParkManager::GetParkInfo()->GetVisFatalityTotal(count);
	return count.GetInteger();
}

// Whether a larger part than argument 1 of the visitors in a variable died.
AParam AMission::CheckVisitorFatalities(const AParams& arguments, AParams& variables)
{
	PPropertyValue count;
	AParkManager::GetParkInfo()->GetVisFatalityTotal(count);
	const int visitors = jpog::MissionHelpers::GetVarInt(arguments, 0, variables);
	return static_cast<float>(count.GetInteger()) / static_cast<float>(visitors) > arguments.GetParam(1).GetFloat();
}

AParam AMission::GetVisitorSatisfaction(const AParams& arguments, AParams&)
{
	return arguments.GetParam(0).GetInt32() == 0 ? AParkManager::GetParkInfo()->GetCurrentESAT() : 0.0f;
}

// A visitor's number in a variable, the flags and whether to set them.
AParam AMission::SetVisitorFlag(const AParams& arguments, AParams& variables)
{
	Toshi::TManagedPtr<AUnitProxy> proxy;
	AUnitManager::GetUnitManager()->UnitRetrieveByUID(
	    static_cast<unsigned int>(jpog::MissionHelpers::GetVarInt(arguments, 0, variables)), proxy);
	AUnit* unit = proxy ? proxy->GetUnit() : nullptr;
	if (unit && unit->IsVisitor())
		static_cast<AVisitorInterface*>(unit)->SetVisitorFlag(
		    static_cast<AVisitorInterface::VisitorFlags>(arguments.GetParam(1).GetInt32()),
		    arguments.GetParam(2).GetBool());
	return AParam();
}

AParam AMission::SetAllVisitorFlags(const AParams& arguments, AParams&)
{
	const auto flags = static_cast<AVisitorInterface::VisitorFlags>(arguments.GetParam(0).GetInt32());
	const bool isSet = arguments.GetParam(1).GetBool();
	Toshi::TNodeList<AUnitProxyNode>& nodes =
	    AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_VISITORS);
	for (AUnitProxyNode* node = nodes.Begin(); node != nodes.End(); node = node->Next())
	{
		if (AUnit* unit = GetUnit(*node))
			static_cast<AVisitorInterface*>(unit)->SetVisitorFlag(flags, isSet);
	}
	return AParam();
}
