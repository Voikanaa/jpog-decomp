#include "game/AFossilHuntManager.h"

#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/AFossilHuntDigSite.h"
#include "game/AFossilHuntGround.h"
#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/ParkState.h"
#include "game/SaveSection.h"
#include "game/WeightedChoice.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(AFossilHuntManager, TTask, 0x20000)

namespace
{

constexpr int TEXT_QUALITIES = 0x3800; // the first of five texts

AFossilHuntGround* AsGround(AFossilHuntRegion* region)
{
	return static_cast<AFossilHuntGround*>(region);
}

void Select(int dino)
{
	const_cast<ADinoInfo*>(AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(dino))->PutInSelectedSet();
}

} // namespace

AFossilHuntManager::AFossilHuntManager()
    : m_iMaxTeams(AConstants::GetIntConstant(AConstantTypes::FossilHuntStartNumTeams)), m_iAllocatedTeams(0),
      m_iMaxDinos(-1), m_iBaseCRPLevel(1), m_fBaseDigTime(1.0f), m_bAlwaysHave5Star(false)
{
	for (int i = 0; i < static_cast<int>(std::size(m_aQualityNames)); ++i)
		m_aQualityNames[i] = TSystem::GetLocale()->Get(TEXT_QUALITIES + i);
}

AFossilHuntManager::~AFossilHuntManager()
{
	m_oGroundSets.DeleteAll();
	m_oGrounds.DeleteAll();
}

bool AFossilHuntManager::OnCreate()
{
	if (jpog::IsNewPark())
		Load("Data/FslHunt.ini");
	return true;
}

bool AFossilHuntManager::OnUpdate(float deltaTime)
{
	for (AFossilHuntRegion* ground = m_oGrounds.Begin(); ground != m_oGrounds.End(); ground = ground->Next())
		AsGround(ground)->OnUpdate(deltaTime);
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		set->OnUpdate(deltaTime);
	return TTask::OnUpdate(deltaTime);
}

Toshi::TNodeList<AFossilHuntRegion>& AFossilHuntManager::GetHuntGroundList()
{
	return m_oGrounds;
}

AFossilHuntGround* AFossilHuntManager::FindHuntingGround(const TPCString& name)
{
	for (AFossilHuntRegion* ground = m_oGrounds.Begin(); ground != m_oGrounds.End(); ground = ground->Next())
		if (AsGround(ground)->GetName() == name)
			return AsGround(ground);
	return nullptr;
}

int AFossilHuntManager::GetIndexForHuntingGround(AFossilHuntGround* ground)
{
	int index = 0;
	for (AFossilHuntRegion* other = m_oGrounds.Begin(); other != m_oGrounds.End(); other = other->Next(), ++index)
		if (other == ground)
			return index;
	return -1;
}

AFossilHuntGround* AFossilHuntManager::GetHuntingGroundForIndex(int index)
{
	for (AFossilHuntRegion* ground = m_oGrounds.Begin(); ground != m_oGrounds.End(); ground = ground->Next())
		if (index-- == 0)
			return AsGround(ground);
	return nullptr;
}

bool AFossilHuntManager::AreAllUnlockedSitesExhausted() const
{
	bool isAnyUnlocked = false;
	for (AFossilHuntRegion* ground = m_oGrounds.Begin(); ground != m_oGrounds.End(); ground = ground->Next())
		if (AsGround(ground)->IsUnlocked())
		{
			if (!AsGround(ground)->IsExhausted())
				return false;
			isAnyUnlocked = true;
		}
	return isAnyUnlocked;
}

void AFossilHuntManager::SetDiggingEnabled(bool isEnabled)
{
	for (AFossilHuntRegion* ground = m_oGrounds.Begin(); ground != m_oGrounds.End(); ground = ground->Next())
		AsGround(ground)->SetDiggingEnabled(isEnabled);
}

AFossilHuntGroundSet* AFossilHuntManager::FindHuntingGroundSet(const TPCString& name)
{
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		if (set->GetName() == name)
			return set;
	return nullptr;
}

AFossilHuntGroundSet* AFossilHuntManager::FindHuntingGroundSetForGround(AFossilHuntGround* ground)
{
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		if (set->IsGroundInSet(ground))
			return set;
	return nullptr;
}

bool AFossilHuntManager::IsAllHuntingGroundSetsUnlocked() const
{
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		if (set->GetStatus() != AFossilHuntGroundSet::STATUS_COMPLETE)
			return false;
	return true;
}

bool AFossilHuntManager::IsAnyHuntingGroundSetsWaitingForUser() const
{
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		if (set->GetStatus() == AFossilHuntGroundSet::STATUS_OPEN)
			return true;
	return false;
}

int AFossilHuntManager::GetHuntingGroundSetNumUnlocked() const
{
	int count = 0;
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		count += set->GetNumUnlocked();
	return count;
}

int AFossilHuntManager::GetHuntingGroundSetMaxUnlocked() const
{
	int count = 0;
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		count += set->GetMaxUnlocked();
	return count;
}

void AFossilHuntManager::ForceStatusOpen()
{
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		set->ForceStatusOpen();
}

void AFossilHuntManager::SetMaxTeams(int teams)
{
	m_iMaxTeams = teams;
}

int AFossilHuntManager::GetMaxTeams() const
{
	return m_iMaxTeams;
}

bool AFossilHuntManager::IsAtStartTeamSize()
{
	return m_iMaxTeams == AConstants::GetIntConstant(AConstantTypes::FossilHuntStartNumTeams);
}

void AFossilHuntManager::SetAllocatedTeams(int teams)
{
	m_iAllocatedTeams = teams;
}

int AFossilHuntManager::GetAllocatedTeams() const
{
	return m_iAllocatedTeams;
}

float AFossilHuntManager::GetBaseDigTime() const
{
	return m_fBaseDigTime;
}

int AFossilHuntManager::GetBaseCRPLevel() const
{
	return m_iBaseCRPLevel;
}

int AFossilHuntManager::GetMaxDinos() const
{
	return m_iMaxDinos;
}

float AFossilHuntManager::GetBonusCompensationFactor() const
{
	return 1.0f;
}

Toshi::TLString AFossilHuntManager::GetQualityString(float quality)
{
	return m_aQualityNames[std::clamp(static_cast<int>(quality * 5.0f), 0, 4)];
}

bool AFossilHuntManager::Load(const char* file)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(file, properties))
		return false;
	m_oGrounds.DeleteAll();
	Toshi::TCStringPool* pool = TSystem::GetCStringPool();
	const TPCString groundName = pool->Get("HuntingGround");
	const TPCString setName = pool->Get("HuntingGroundSet");
	const TPCString dataName = pool->Get("Data");
	for (auto it = properties.Begin(); it != properties.End(); ++it)
	{
		const TPCString& name = it->GetName().GetName();
		const PPropertyValue& value = *it->GetValue();
		if (name == dataName)
		{
			// Each edition of the game can have its own values (ARootTask::GetSkuString); this is the one for Windows.
			const PPropertyValue* data = value.GetProperties()->GetProperty(pool->Get("win"));
			if (!data)
				data = value.GetProperties()->GetProperty(pool->Get("all"));
			LoadData(data->GetProperties());
		}
		else if (name == groundName && value.IsType(PPropertyValue::TYPE_PROPS))
		{
			auto* ground = new AFossilHuntGround;
			ground->Load(it->GetName().GetSubName(), value.GetProperties(), this);
			m_oGrounds.InsertTail(ground);
		}
		else if (name == setName && value.IsType(PPropertyValue::TYPE_PROPS))
		{
			auto* set = new AFossilHuntGroundSet;
			set->Load(it->GetName().GetSubName(), value.GetProperties(), this);
			m_oGroundSets.InsertTail(set);
		}
	}
	AssignDinosaurs();
	return true;
}

void AFossilHuntManager::LoadData(const PProperties* properties)
{
	Toshi::TCStringPool* pool = TSystem::GetCStringPool();
	if (const PPropertyValue* value = properties->GetRequiredProperty(pool->Get("MaxDinos"), PPropertyValue::TYPE_INT))
		m_iMaxDinos = value->GetInteger();
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("BaseCRPLevel"), PPropertyValue::TYPE_INT))
		m_iBaseCRPLevel = value->GetInteger();
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("BaseDigTime"), PPropertyValue::TYPE_FLOAT))
		m_fBaseDigTime = value->GetFloat();
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("AlwaysHave5Star"), PPropertyValue::TYPE_INT))
		m_bAlwaysHave5Star = value->GetInteger() != 0;
}

void AFossilHuntManager::AssignDinosaurs()
{
	int dinoCount = 0;
	for (AFossilHuntRegion* region = m_oGrounds.Begin(); region != m_oGrounds.End(); region = region->Next())
	{
		AFossilHuntGround& ground = *AsGround(region);
		if (ground.IsLinkedToGroundSet())
			continue;
		for (int i = 0; i < ground.GetChosenDinos().GetNumElements(); ++i, ++dinoCount)
			Select(ground.GetChosenDinos()[i]);
	}
	// Each ground gets one more at a time.
	for (bool isAnyLeft = true; isAnyLeft && (dinoCount < m_iMaxDinos || m_iMaxDinos == -1);)
	{
		isAnyLeft = false;
		for (AFossilHuntRegion* region = m_oGrounds.Begin(); region != m_oGrounds.End(); region = region->Next())
		{
			AFossilHuntGround& ground = *AsGround(region);
			const Toshi::TArray<int>& dinos = ground.GetOptionalDinos();
			if (ground.IsLinkedToGroundSet() || dinos.GetNumElements() <= 0)
				continue;
			jpog::WeightedChoice<int> choice;
			for (int i = 0; i < dinos.GetNumElements(); ++i)
				choice.Add(1);
			const int index = choice.Choose();
			Select(dinos[index]);
			ground.AssignOptionalDinosaur(index);
			++dinoCount;
			isAnyLeft = true;
		}
	}
	const bool isSaveAsMission =
	    AParkManager::DoesParkManagerExist() && AParkManager::GetParkManager()->SaveAsMission();
	const bool isInitialSiteGiven = !jpog::IsMissionRunning() && !isSaveAsMission;
	for (AFossilHuntRegion* ground = m_oGrounds.Begin(); ground != m_oGrounds.End(); ground = ground->Next())
		AsGround(ground)->AssignDinosaursToDigSites();
	if (isInitialSiteGiven)
		for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
			set->GiveInitialSite();

	ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	if (m_bAlwaysHave5Star)
		for (int i = 0; i < dinos.GetNumDinoTypes(); ++i)
			if (dinos.GetDinoInfo(i)->GetWorth() == 5)
				Select(i);
	if (AMissionController::GetInstance()->IsMissionSiteB(-1) || isSaveAsMission)
	{
		dinos.CheatGiveValidFullDNA();
		ForceStatusOpen();
	}
	else
		dinos.AddInitialDNA();
}

bool AFossilHuntManager::Serialise(ASaveData& data)
{
	data.PutValue("MaxTeams", m_iMaxTeams);
	data.PutValue("AllocatedTeams", m_iAllocatedTeams);
	data.PutValue("MaxDinos", m_iMaxDinos);
	data.PutValue("BaseCRPLevel", m_iBaseCRPLevel);
	data.PutValue("BaseDigSiteTime", m_fBaseDigTime);
	data.PutValue("NumGrounds", m_oGrounds.Count());
	for (AFossilHuntRegion* ground = m_oGrounds.Begin(); ground != m_oGrounds.End(); ground = ground->Next())
		jpog::SerialiseSection(data, *AsGround(ground));
	data.PutValue("NumSets", m_oGroundSets.Count());
	for (AFossilHuntGroundSet* set = m_oGroundSets.Begin(); set != m_oGroundSets.End(); set = set->Next())
		jpog::SerialiseSection(data, *set);
	return true;
}

bool AFossilHuntManager::Deserialise(ASaveData& data)
{
	data.GetValue("MaxTeams", m_iMaxTeams);
	data.GetValue("AllocatedTeams", m_iAllocatedTeams);
	const int version = data.GetClassVersionMajor(m_sClass);
	int groundCount = 0;
	if (version < 2)
	{
		m_iMaxDinos = 15;
		m_iBaseCRPLevel = 2;
		m_fBaseDigTime = 300.0f;
		groundCount = 5;
	}
	else
	{
		data.GetValue("MaxDinos", m_iMaxDinos);
		data.GetValue("BaseCRPLevel", m_iBaseCRPLevel);
		data.GetValue("BaseDigSiteTime", m_fBaseDigTime);
		data.GetValue("NumGrounds", groundCount);
	}
	AFossilHuntGround::StartDeserialisation();
	AFossilHuntDigSite::StartDeserialisation();
	m_oGrounds.DeleteAll();
	m_oGroundSets.DeleteAll();
	for (int i = 0; i < groundCount; ++i)
	{
		auto* ground = new AFossilHuntGround;
		jpog::DeserialiseSection(data, *ground);
		m_oGrounds.InsertTail(ground);
		jpog::IncrementLoadingProgress(3.0f / static_cast<float>(groundCount));
	}
	int setCount = 0;
	if (version >= 2)
		data.GetValue("NumSets", setCount);
	for (int i = 0; i < setCount; ++i)
	{
		auto* set = new AFossilHuntGroundSet;
		jpog::DeserialiseSection(data, *set);
		m_oGroundSets.InsertTail(set);
	}
	return true;
}
