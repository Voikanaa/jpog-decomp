#include "game/AInteriorAnimatingPathData.h"

#include "game/AAnimatableObjectType.h"
#include "game/AInteriorAnimatingPath.h"
#include "game/AUnitFactoryUnitType.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/render/DefineClass.h"

#include <cstdlib>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TQList;
using Toshi::TQuaternion;
using Toshi::TVector3;
using Type = AUnitFactoryUnitType;

JPOG_DEFINE_CLASS(AInteriorAnimatingPathData, AInteriorSpecialPathData)

namespace
{

template <class T> void DeleteAll(TQList<T>& list)
{
	while (!list.IsEmpty())
	{
		T* element = list.Begin().Get();
		list.Remove(element);
		delete element;
	}
}

TPCString GetPooled(const TCString& name)
{
	return Toshi::TSystem::GetCStringPool()->Get(name);
}

// "x y z".
TVector3 ReadVector(const char* text)
{
	TVector3 vector;
	char* end = nullptr;
	vector.x = std::strtof(text, &end);
	vector.y = std::strtof(end, &end);
	vector.z = std::strtof(end, &end);
	return vector;
}

bool IsSet(const char* name, const PProperties* properties)
{
	int value = 0;
	return Type::GetUnitAttribute(value, name, properties) && value > 0;
}

// The files give directions with x and y on the ground. One for each direction of the building.
void ReadFacings(TVector3 (&facings)[4], const char* name, const PProperties* properties)
{
	TVector3 facing = TVector3::VEC_POSX; // the original leaves it unset
	Type::GetUnitAttribute(facing, name, properties);
	facing.Normalise();
	TQuaternion rotation;
	rotation.SetRotation(TVector3::VEC_POSX, TMath::PI / 2.0f);
	rotation.RotateAroundAxis(TVector3::VEC_POSZ, TMath::PI / 2.0f);
	for (int i = 0; i < 4; ++i)
	{
		TQuaternion::RotateVector(facings[i], rotation, facing);
		facings[i].RotateY(-TMath::PI / 2.0f * static_cast<float>(i));
	}
}

} // namespace

AInteriorAnimatingPathData::AInteriorAnimatingPathData() : m_vUserEndFacing(TVector3::VEC_POSX)
{
}

AInteriorAnimatingPathData::~AInteriorAnimatingPathData()
{
	DeleteAll(m_oHeadAnimations);
	DeleteAll(m_oQueuedAnimations);
	DeleteAll(m_oEntireAnimations);
}

void AInteriorAnimatingPathData::Create(AUnitBuilding& building, const PProperties* properties, int network,
                                        AInteriorNetworkNames::NetworkTypes type, int path, int numPaths)
{
	AInteriorSpecialPathData::Create(building, properties, network, type, path, numPaths);

	Type::GetUnitAttribute(m_iAnimatingFlags, "AnimatingFlags", properties);
	Type::GetUnitAttribute(m_fUserEndSnapDist, "UserEndSnapDist", properties);
	TPCString text;
	if (Type::GetUnitAttribute(text, "UserEndAnim", properties))
	{
		TCString name(text.GetCString());
		m_eUserEndState = AAnimatableObjectType::FindState(name);
		m_sUserEndAnim = GetPooled(name);
	}
	if (Type::GetUnitAttribute(text, "UserEndFacing", properties))
	{
		m_vUserEndFacing = ReadVector(text.GetCString().GetString(0));
		m_vUserEndFacing.Normalise();
	}
	if (const PPropertyValue* value = Type::GetUnitAttribute("AnimationHead", properties))
		LoadAnimationList(building, m_oHeadAnimations, value);
	if (const PPropertyValue* value = Type::GetUnitAttribute("AnimationQueued", properties))
		LoadAnimationList(building, m_oQueuedAnimations, value);
	if (const PPropertyValue* value = Type::GetUnitAttribute("AnimationEntire", properties))
		LoadAnimationList(building, m_oEntireAnimations, value);
	Type::GetUnitAttribute(m_fHeadChance, "HeadAnimChance", properties);
	Type::GetUnitAttribute(m_fQueuedChance, "QueuedAnimChance", properties);
	Type::GetUnitAttribute(m_fEntireChance, "EntireAnimChance", properties);
	Type::GetUnitAttribute(m_fStartDelay, "StartDelayPeriod", properties);
	Type::GetUnitAttribute(m_fEndDelay, "EndDelayPeriod", properties);
	Type::GetUnitAttribute(m_fHeadTurnRate, "HeadAnimTurnRate", properties);
	Type::GetUnitAttribute(m_fQueuedTurnRate, "QueuedAnimTurnRate", properties);
	Type::GetUnitAttribute(m_fStartMessageDelay, "StartAnimMessageDelay", properties);
	Type::GetUnitAttribute(m_fEndMessageDelay, "EndAnimMessageDelay", properties);
	ReadFacings(m_avStartFacing, "AnimStartFacing", properties);
	ReadFacings(m_avEndFacing, "AnimEndFacing", properties);
	ReadFacings(m_avFinishFacing, "AnimFinishFacing", properties);
}

void AInteriorAnimatingPathData::LoadAnimationList(AUnitBuilding&, TQList<AAnimationItem>& animations,
                                                   const PPropertyValue* value)
{
	const PProperties* list = value->GetProperties();
	for (int i = 0; const PProperties* section = Type::GetSubSection("Anim", i, list); ++i)
	{
		TPCString start;
		Type::GetUnitAttribute(start, "StartAnim", section);
		TPCString ends[3];
		if (Type::GetUnitAttribute(ends[0], "EndAnim", section))
			ends[1] = ends[2] = ends[0];
		Type::GetUnitAttribute(ends[AUnitComponent::AESTHETIC_NORMAL], "EndAnimGeneral", section);
		Type::GetUnitAttribute(ends[AUnitComponent::AESTHETIC_IMPRESSED], "EndAnimGood", section);
		Type::GetUnitAttribute(ends[AUnitComponent::AESTHETIC_DISAPPOINTED], "EndAnimBad", section);
		int weight = 1;
		Type::GetUnitAttribute(weight, "Weight", section);
		int flags = 0;
		if (IsSet("PlayGeneral", section))
			flags |= AAnimationItem::ANIMATION_NORMAL;
		if (IsSet("PlayGood", section))
			flags |= AAnimationItem::ANIMATION_GOOD;
		if (IsSet("PlayBad", section))
			flags |= AAnimationItem::ANIMATION_BAD;
		int isLooping = 0;
		Type::GetUnitAttribute(isLooping, "LoopForever", section);
		int goesOn = 0;
		Type::GetUnitAttribute(goesOn, "DontStopAnimAtEnd", section);
		Type::GetUnitAttribute(flags, "Flags", section); // instead of the three above
		if (isLooping != 0)
			flags |= AAnimationItem::ANIMATION_LOOPS;
		if (goesOn != 0)
			flags |= AAnimationItem::ANIMATION_GOES_ON;

		auto* item = new AAnimationItem();
		TCString name(start.GetCString());
		item->m_eState = AAnimatableObjectType::FindState(name);
		item->m_sStart = GetPooled(name);
		for (int end = 0; end < 3; ++end)
		{
			TCString endName(ends[end].GetCString());
			if (AAnimatableObjectType::FindState(endName) != OBJECT_ANIM_COUNT)
				item->m_asEnd[end] = GetPooled(endName);
		}
		item->m_iWeight = static_cast<signed char>(weight);
		item->m_uiFlags = static_cast<unsigned char>(flags);
		animations.PushBack(item);
	}
}

const TClass& AInteriorAnimatingPathData::GetPathClass()
{
	return AInteriorAnimatingPath::m_sClass;
}
