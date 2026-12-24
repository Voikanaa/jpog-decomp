#include "game/AFossilHuntGroundSet.h"

#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntManager.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/ParkState.h"
#include "ppropertyparser/PProperties.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <iterator>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(AFossilHuntGroundSet, TObject, 0x20000)

namespace
{

// What the player hears about in the park's messages.
enum : int
{
	EVENT_CAN_CHOOSE_FOR_RATING = 0x68,
	EVENT_CAN_CHOOSE_WHEN_EXHAUSTED
};

} // namespace

AFossilHuntGroundSet::AFossilHuntGroundSet()
    : m_aStarRatings(), m_eStatus(STATUS_LOCKED), m_aGrounds(0, 0), m_iNumChosen(0), m_iMaxChosen(1), m_aFirstChoices()
{
}

AFossilHuntGroundSet::~AFossilHuntGroundSet() = default;

TPCString AFossilHuntGroundSet::GetName() const
{
	return m_sName;
}

Toshi::TArray<AFossilHuntGround*>& AFossilHuntGroundSet::GetHuntingGrounds()
{
	return m_aGrounds;
}

bool AFossilHuntGroundSet::IsGroundInSet(AFossilHuntGround* ground) const
{
	return m_aGrounds.Find(ground) != -1;
}

AFossilHuntGroundSet::Status AFossilHuntGroundSet::GetStatus() const
{
	return m_eStatus;
}

int AFossilHuntGroundSet::GetNumUnlocked()
{
	return m_iNumChosen;
}

int AFossilHuntGroundSet::GetMaxUnlocked()
{
	return m_iMaxChosen;
}

bool AFossilHuntGroundSet::OnUpdate(float)
{
	if (m_eStatus != STATUS_LOCKED)
		return true;
	const int rating = AParkManager::GetParkInfo()->GetCurrent10Rating();
	AParkEventSystem& events = *AParkManager::GetParkEventSystem();
	if (m_aStarRatings[m_iNumChosen] * 2 <= rating)
	{
		m_eStatus = STATUS_OPEN;
		if (rating > 0)
			events.AddEvent(EVENT_CAN_CHOOSE_FOR_RATING, false, 0, 0.0f);
	}
	else if (m_iNumChosen == 1 && AParkManager::GetFossilHuntManager()->AreAllUnlockedSitesExhausted())
	{
		m_eStatus = STATUS_OPEN;
		events.AddEvent(EVENT_CAN_CHOOSE_WHEN_EXHAUSTED, false, 0, 0.0f);
	}
	return true;
}

void AFossilHuntGroundSet::Activate()
{
}

void AFossilHuntGroundSet::UserChosen(AFossilHuntGround* ground)
{
	++m_iNumChosen;
	if (m_iNumChosen < m_iMaxChosen)
	{
		m_eStatus = STATUS_LOCKED;
		return;
	}
	for (int i = 0; i < m_aGrounds.GetNumElements(); ++i)
		if (m_aGrounds[i] != ground && !m_aGrounds[i]->IsUnlocked())
			m_aGrounds[i]->DisableGround();
	m_eStatus = STATUS_COMPLETE;
}

void AFossilHuntGroundSet::ForceStatusOpen()
{
	if (m_eStatus == STATUS_LOCKED)
		m_eStatus = STATUS_OPEN;
	std::fill(std::begin(m_aStarRatings), std::end(m_aStarRatings), 0);
}

void AFossilHuntGroundSet::GiveInitialSite()
{
	OnUpdate(0.0f);
	if (m_eStatus != STATUS_OPEN)
		return;
	const int count = static_cast<int>(std::find(std::begin(m_aFirstChoices), std::end(m_aFirstChoices), nullptr) -
	                                   std::begin(m_aFirstChoices));
	if (count == 0)
		return;
	AFossilHuntGround* ground = m_aFirstChoices[jpog::GetGameRandom().GetInt(count)];
	ground->UnlockGround();
	UserChosen(ground);
}

bool AFossilHuntGroundSet::Load(const TPCString& name, PProperties* properties, AFossilHuntManager* manager)
{
	Toshi::TCStringPool* pool = TSystem::GetCStringPool();
	m_sName = name;
	if (const PPropertyValue* value = properties->GetRequiredProperty(pool->Get("grounds"), PPropertyValue::TYPE_ARRAY))
	{
		const Toshi::TArray<PPropertyValue>& names = value->GetArray()->GetValues();
		m_aGrounds.Clear();
		for (int i = 0; i < names.GetNumElements(); ++i)
		{
			if (!names[i].IsType(PPropertyValue::TYPE_TPCSTRING))
				return false;
			AFossilHuntGround* ground = manager->FindHuntingGround(names[i].GetTPCString());
			if (!ground)
				return false;
			m_aGrounds.Push(ground);
		}
	}
	if (const PPropertyValue* value = properties->GetRequiredProperty(pool->Get("maxchosen"), PPropertyValue::TYPE_INT))
		m_iMaxChosen = value->GetInteger();
	const TPCString starRating = pool->Get("starrating");
	for (int i = 0; i < static_cast<int>(std::size(m_aStarRatings)); ++i)
		if (const PPropertyValue* value = properties->GetRequiredProperty(starRating, i, PPropertyValue::TYPE_INT))
			m_aStarRatings[i] = value->GetInteger();
	if (const PPropertyValue* value =
	        properties->GetRequiredProperty(pool->Get("firstchoice"), PPropertyValue::TYPE_TPCSTRING))
		m_aFirstChoices[0] = manager->FindHuntingGround(value->GetTPCString());
	const TPCString firstChoices = pool->Get("firstchoices");
	for (int i = 0; i < static_cast<int>(std::size(m_aFirstChoices)); ++i)
		if (const PPropertyValue* value =
		        properties->GetRequiredProperty(firstChoices, i, PPropertyValue::TYPE_TPCSTRING))
			m_aFirstChoices[i] = manager->FindHuntingGround(value->GetTPCString());
	return true;
}

bool AFossilHuntGroundSet::Serialise(ASaveData& data)
{
	data.PutValue("Name", m_sName);
	data.PutValue("StarRatingToUnlock", m_aStarRatings, static_cast<int>(std::size(m_aStarRatings)));
	data.PutValue("Status", static_cast<int>(m_eStatus));
	data.PutValue("NumGrounds", m_aGrounds.GetNumElements());
	for (int i = 0; i < m_aGrounds.GetNumElements(); ++i)
		data.PutValue("Ground", AParkManager::GetFossilHuntManager()->GetIndexForHuntingGround(m_aGrounds[i]));
	data.PutValue("ChosenNumber", m_iNumChosen);
	data.PutValue("MaxChosen", m_iMaxChosen);
	return true;
}

bool AFossilHuntGroundSet::Deserialise(ASaveData& data)
{
	const int version = data.GetClassVersionMajor(m_sClass);
	data.GetValue("Name", m_sName);
	if (version == 1)
		data.GetValue("StarRatingToUnlock", m_aStarRatings[0]);
	else
		data.GetValue("StarRatingToUnlock", m_aStarRatings, static_cast<int>(std::size(m_aStarRatings)));
	int status = 0;
	data.GetValue("Status", status);
	m_eStatus = static_cast<Status>(status);
	int count = 0;
	data.GetValue("NumGrounds", count);
	for (int i = 0; i < count; ++i)
	{
		int ground = 0;
		data.GetValue("Ground", ground);
		m_aGrounds.Push(AParkManager::GetFossilHuntManager()->GetHuntingGroundForIndex(ground));
	}
	if (version > 1)
	{
		data.GetValue("ChosenNumber", m_iNumChosen);
		data.GetValue("MaxChosen", m_iMaxChosen);
	}
	return true;
}
