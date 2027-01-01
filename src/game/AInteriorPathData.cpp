#include "game/AInteriorPathData.h"

#include "game/AAnimatableObject.h"
#include "game/ABuildingAnimation.h"
#include "game/AInteriorPath.h"
#include "game/AModel.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/StringParsing.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <cstdlib>
#include <string>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;

namespace
{

constexpr int NUM_FLAGS = 13;

constexpr const char* FLAG_NAMES[NUM_FLAGS] = {
    "OnGround",           "CantQueue", "Invisible",           "Instant",       "ToLinkedBuilding", "HookedToAnimation",
    "ExplicitTransforms", "DieAtEnd",  "RandTransformOffset", "ExitEmergency", "NoShadow",         "SmoothStart",
    "SmoothEnd",
};

} // namespace

JPOG_DEFINE_CLASS(AInteriorPathData, AUnitStaticData)

AInteriorPathData::AInteriorPathData() = default;

AInteriorPathData::~AInteriorPathData() = default;

void AInteriorPathData::Create(AUnitBuilding& building, const PProperties* properties, int network,
                               AInteriorNetworkNames::NetworkTypes type, int path, int numPaths)
{
	using Type = AUnitFactoryUnitType;

	m_iNetwork = static_cast<signed char>(network);
	m_iPath = path;

	TPCString text;
	TCString sequence;
	if (Type::GetUnitAttribute(text, "Name", properties))
		sequence = text.GetCString();
	else if (type != AInteriorNetworkNames::NETWORK_NONE && numPaths == 1)
		sequence.Format("Path_%s", jpog::GetNetworkTypeName(type));
	else if (type != AInteriorNetworkNames::NETWORK_NONE)
		sequence.Format("Path_%s%i", jpog::GetNetworkTypeName(type), path + 1);
	if (!sequence.IsEmpty())
	{
		TCString bone("PathHook");
		int number = 0;
		if (Type::GetUnitAttribute(text, "PathHookName", properties))
			bone = text.GetCString();
		else if (Type::GetUnitAttribute(number, "PathHookNum", properties) && number != 0)
			bone.Format("PathHook%i", number);
		SetAnimation(building, sequence, bone);
	}

	int value = 0;
	if (Type::GetUnitAttribute(value, "MaxUsers", properties))
		m_uiMaxUsers = static_cast<unsigned char>(value);
	if (Type::GetUnitAttribute(value, "Flags", properties))
		m_uiFlags = static_cast<unsigned short>(value);
	for (int i = 0; i < NUM_FLAGS; ++i)
	{
		value = 0;
		if (Type::GetUnitAttribute(value, FLAG_NAMES[i], properties) && value > 0)
			SetFlag(static_cast<PathFlags>(1 << i), true);
	}

	// One number, or a text with several.
	TPCString nextPaths;
	Type::GetUnitAttribute(nextPaths, "ToPath", properties);
	int nextPath = -1;
	if (!nextPaths.GetCString().IsEmpty())
	{
		std::string list(nextPaths.GetCString().GetString(0));
		SetNextPathList(list.data());
	}
	else if (Type::GetUnitAttribute(nextPath, "ToPath", properties) && nextPath >= 0)
		m_aiNextPaths[m_iNumNextPaths++] = static_cast<signed char>(nextPath);

	Type::GetUnitAttribute(m_iFromExit, "FromExit", properties);
	value = -1;
	Type::GetUnitAttribute(value, "ToExit", properties);
	m_iToExit = static_cast<signed char>(value);
	value = -1;
	Type::GetUnitAttribute(value, "ToLinkedBuildingPath", properties);
	if (value != -1)
	{
		m_iToExit = static_cast<signed char>(value);
		SetFlag(PATH_TO_LINKED_BUILDING, true);
	}

	int animation = -1;
	Type::GetUnitAttribute(animation, "Anim", properties);
	if (animation >= 0)
	{
		int code = 0;
		Type::GetUnitAttribute(code, "AnimCode", properties);
		TPCString codeName;
		if (Type::GetUnitAttribute(codeName, "AnimCode", properties))
			code = building.GetBuildingAnimation(animation).GetPathCodeForName(codeName);
		m_iAnimation = static_cast<signed char>(animation);
		m_iAnimationCode = static_cast<signed char>(code);
	}

	value = -1;
	Type::GetUnitAttribute(value, "CountRefPath", properties);
	if (value >= 0)
		m_iCountPath = static_cast<signed char>(value);
	Type::GetUnitAttribute(m_fSpacedDelta, "SpacedDelta", properties);
}

const TClass& AInteriorPathData::GetPathClass()
{
	return AInteriorPath::m_sClass;
}

bool AInteriorPathData::DoesHaveAnimation()
{
	return m_pSequence != nullptr;
}

void AInteriorPathData::SetFlag(PathFlags flag, bool isSet)
{
	m_uiFlags = static_cast<unsigned short>(isSet ? m_uiFlags | flag : m_uiFlags & ~flag);
}

bool AInteriorPathData::GetFlag(PathFlags flag)
{
	return (m_uiFlags & flag) != 0;
}

// Unlike the original, this ignores what isn't a number and more paths than there is room for.
void AInteriorPathData::SetNextPathList(char* list)
{
	char* rest = list;
	for (; BreakWhitespacedString(list, rest) && m_iNumNextPaths < MAX_NEXT_PATHS; list = rest)
	{
		char* end = nullptr;
		const long path = std::strtol(list, &end, 10);
		m_aiNextPaths[m_iNumNextPaths++] = static_cast<signed char>(end == list ? -1 : path);
	}
}

void AInteriorPathData::SetAnimation(AUnitBuilding& building, const TCString& sequence, const TCString& bone)
{
	AModelInstanceData* model = building.GetAnimatableObject()->GetModelInstance();
	if (!model || !model->GetSequence() || !model->GetSequence()->GetModelInstance())
		return;
	Toshi::TSkeleton* skeleton = model->GetSequence()->GetModelInstance()->GetSkeletonInstance()->GetSkeleton();
	const int sequenceID = skeleton->GetSequenceID(sequence.GetString(0), 0);
	if (sequenceID != -1)
	{
		m_pSequence = skeleton->GetSequence(sequenceID);
		m_iSequence = sequenceID;
	}
	if (!m_pSequence)
		return;
	const int boneID = skeleton->GetBoneID(bone.GetString(0), 0);
	if (boneID != -1)
		m_iBone = boneID;
	if (m_iBone == -1)
	{
		m_pSequence = nullptr;
		m_iSequence = -1;
	}
}
