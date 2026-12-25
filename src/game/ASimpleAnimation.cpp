#include "game/ASimpleAnimation.h"

#include "game/AUnitFactoryUnitType.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ASimpleAnimation, ABuildingAnimation)

ASimpleAnimation::ASimpleAnimation() = default;

ASimpleAnimation::~ASimpleAnimation() = default;

void ASimpleAnimation::Create(AUnitBuilding& building, int index, const PProperties* properties)
{
	ABuildingAnimation::Create(building, index, properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_sName, "Name", properties);
	int flags = 0;
	AUnitFactoryUnitType::GetUnitAttribute(flags, "Flags", properties);
	m_uiFlags = static_cast<unsigned char>(flags);
	if (!m_sName.GetCString().IsEmpty() && m_sName.GetCString().Find("_lp", 0) != -1)
		m_uiFlags |= FLAG_LOOP;
	if (m_uiFlags & FLAG_PLAY)
		Play();
}

bool ASimpleAnimation::DoesMatchAnimationName(const TCString& name)
{
	return m_sName.GetCString().CompareNoCase(name.GetString(0), -1) == 0;
}

void ASimpleAnimation::Play()
{
	PlayAnimation(m_sName, (m_uiFlags & FLAG_LOOP) != 0, false);
}

void ASimpleAnimation::Stop()
{
	StopAnimation(m_sName);
}
