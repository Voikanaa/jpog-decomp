#include "game/AInteriorSpecialPath.h"

#include "game/AAnimatableObject.h"
#include "game/AInteriorSpecialPathData.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitComponent.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSceneObject.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

AInteriorSpecialPathData& GetData(AInteriorPathData* data)
{
	return static_cast<AInteriorSpecialPathData&>(*data);
}

AAttachedTransform& GetTransform(AUnit& unit)
{
	return static_cast<AVisibleUnit&>(unit).GetAnimatableObject()->AttachedTransform();
}

} // namespace

JPOG_DEFINE_CLASS(AInteriorSpecialPath, AInteriorPath)

AInteriorSpecialPath::AInteriorSpecialPath() = default;

AInteriorSpecialPath::~AInteriorSpecialPath() = default;

void AInteriorSpecialPath::Create(AUnitBuilding& building, AInteriorPathData* data)
{
	AInteriorPath::Create(building, data);
	m_pBuilding = jpog::GetUnitProxy(building);
}

bool AInteriorSpecialPath::IsPathAllowed(AUnit& unit, AUserData& user)
{
	if (AUnitComponent* component = GetComponent())
		return component->IsPathAllowed(unit, GetData(m_pData).m_iCode);
	return AInteriorPath::IsPathAllowed(unit, user);
}

bool AInteriorSpecialPath::IsPathEntryUnlocked(AUnit& unit, AUserData& user)
{
	if (AUnitComponent* component = GetComponent())
		return component->IsPathEntryUnlocked(unit, GetData(m_pData).m_iCode);
	return AInteriorPath::IsPathEntryUnlocked(unit, user);
}

bool AInteriorSpecialPath::IsPathExitUnlocked(AUnit& unit, AUserData& user)
{
	AUnitComponent* component = GetComponent();
	const AInteriorSpecialPathData& data = GetData(m_pData);
	const float time = AParkManager::GetParkTime()->GetTotalParkTime();
	if (m_fExitTime < 0.0f)
	{
		float delay = data.m_fWaitPeriod;
		if (component)
			delay = component->GetPathExitDelay(unit, data.m_iCode) + delay;
		if (delay > jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta())
		{
			m_fExitTime = delay + time;
			return false;
		}
	}
	else if (time < m_fExitTime)
		return false;
	return component ? component->IsPathExitUnlocked(unit, data.m_iCode)
	                 : AInteriorPath::IsPathExitUnlocked(unit, user);
}

void AInteriorSpecialPath::UnitEnteredPath(AUnit& unit, AUserData& user)
{
	AInteriorPath::UnitEnteredPath(unit, user);
	AInteriorSpecialPathData& data = GetData(m_pData);
	if (AUnitComponent* component = GetComponent())
		component->UnitEnteredPath(unit, data.m_iCode);
	if (!data.m_oTransform.TransformExists())
		return;
	GetTransform(unit) = data.m_oTransform;
	if (!data.GetFlag(AInteriorPathData::PATH_RANDOM_TRANSFORM_OFFSET))
		return;
	const TVector3& translate = GetTransform(unit).Transform().GetTranslate();
	Toshi::TRandom& random = jpog::GetGameRandom();
	TVector3 offset;
	offset.x = random.GetFloat() * translate.x;
	offset.y = random.GetFloat() * translate.y;
	offset.z = random.GetFloat() * translate.z;
	GetTransform(unit).Transform().SetTranslate(offset);
}

void AInteriorSpecialPath::UnitExitedPath(AUnit& unit, AUserData& user)
{
	AInteriorPath::UnitExitedPath(unit, user);
	m_fExitTime = -1.0f;
	AInteriorSpecialPathData& data = GetData(m_pData);
	if (AUnitComponent* component = GetComponent())
		component->UnitExitedPath(unit, data.m_iCode);
	if (data.m_oTransform.TransformExists())
		GetTransform(unit).RemoveTransform();
}

void AInteriorSpecialPath::UnitEnqueue(AUnit& unit, AUserData&)
{
	if (AUnitComponent* component = GetComponent())
		component->UnitEnqueuedPath(unit, GetData(m_pData).m_iCode);
}

void AInteriorSpecialPath::UnitDequeue(AUnit& unit, AUserData&)
{
	if (AUnitComponent* component = GetComponent())
		component->UnitDequeuedPath(unit, GetData(m_pData).m_iCode);
}

// Of a building and its linked one, only the master has components with paths.
AUnitComponent* AInteriorSpecialPath::GetComponent()
{
	const int index = GetData(m_pData).m_iComponent;
	if (index == -1)
		return nullptr;
	return static_cast<AUnitBuilding*>(m_pBuilding->GetUnit())->GetMasterBuilding()->GetComponent(index);
}
