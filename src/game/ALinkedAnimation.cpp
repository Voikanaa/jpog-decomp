#include "game/ALinkedAnimation.h"

#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ALinkedAnimation, ABuildingAnimation)

ALinkedAnimation::ALinkedAnimation() = default;

ALinkedAnimation::~ALinkedAnimation() = default;

// The original also reads "EnterLock", but does nothing with it.
void ALinkedAnimation::Create(AUnitBuilding& building, int index, const PProperties* properties)
{
	ABuildingAnimation::Create(building, index, properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_sName, "Name", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_sEndName, "EndName", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fEndDelay, "EndWaitPeriod", properties);
}

void ALinkedAnimation::Update(float)
{
	if (m_fEndTime < 0.0f || m_fEndTime > AParkManager::GetParkTime()->GetTotalParkTime())
		return;
	m_fEndTime = -1.0f;
	if (!m_sEndName.GetCString().IsEmpty() && !IsAnimationPlaying(m_sEndName))
		PlayAnimation(m_sEndName, false, true);
}

bool ALinkedAnimation::DoesMatchAnimationName(const TCString& name)
{
	return m_sName.GetCString().CompareNoCase(name.GetString(0), -1) == 0;
}

bool ALinkedAnimation::CanPathUserEnter(AUnit&, int)
{
	return true;
}

bool ALinkedAnimation::CanPathUserExit(AUnit&, int)
{
	return !IsAnimationPlaying(m_sName);
}

void ALinkedAnimation::PathUserEnter(AUnit&, int)
{
	if (!IsAnimationPlaying(m_sName))
		PlayAnimation(m_sName, false, true);
}

void ALinkedAnimation::PathUserExit(AUnit&, int)
{
	if (m_fEndDelay > 0.0f)
		m_fEndTime = AParkManager::GetParkTime()->GetTotalParkTime() + m_fEndDelay;
	else if (!m_sEndName.GetCString().IsEmpty() && !IsAnimationPlaying(m_sEndName))
		PlayAnimation(m_sEndName, false, false);
}
