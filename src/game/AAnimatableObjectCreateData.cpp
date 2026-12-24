#include "game/AAnimatableObjectCreateData.h"

using Toshi::TCString;

AAnimatableObjectCreateData::AAnimatableObjectCreateData() : m_uiFlags(0), m_eFadeType(AFadeDist::TYPE_BUILDING)
{
	SetModelSize(1.0f);
	SetWalkAnimSpeed(1.0f);
	SetRunAnimSpeed(1.0f);
	SetCached(true);
}

AAnimatableObjectCreateData::~AAnimatableObjectCreateData() = default;

void AAnimatableObjectCreateData::SetUnitName(const TCString& name)
{
	m_sUnitName = name.GetString(0);
}

void AAnimatableObjectCreateData::SetModelName(const TCString& name)
{
	m_sModelName = name.GetString(0);
}

void AAnimatableObjectCreateData::AddAnimName(const TCString& name)
{
	auto* node = new jpog::AnimName;
	node->m_sName = name.GetString(0);
	m_oAnimNames.InsertTail(node);
}

void AAnimatableObjectCreateData::SetModelSize(float size)
{
	m_fModelSize = size;
}

void AAnimatableObjectCreateData::SetWalkAnimSpeed(float speed)
{
	m_fWalkAnimSpeed = speed;
}

void AAnimatableObjectCreateData::SetRunAnimSpeed(float speed)
{
	m_fRunAnimSpeed = speed;
}

void AAnimatableObjectCreateData::SetCached(bool cached)
{
	m_uiFlags = cached ? m_uiFlags | FLAG_CACHED : m_uiFlags & ~FLAG_CACHED;
}

void AAnimatableObjectCreateData::SetFadeType(AFadeDist::Type type)
{
	m_eFadeType = type;
}
