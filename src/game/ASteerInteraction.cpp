#include "game/ASteerInteraction.h"

#include "game/ASteer.h"
#include "game/ASteerKinematics.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;

JPOG_DEFINE_ABSTRACT_CLASS(ASteerInteraction, TObject)
JPOG_DEFINE_CLASS(ASteerInteractionNode, TObject)
JPOG_DEFINE_CLASS(ASteerInteractionManager, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(AManualInteraction, ASteerInteraction)

ASteerInteraction::ASteerInteraction(ASteerInteractionNode* node, ASteer*) : m_iUnknown(0), m_pNode(node)
{
}

ASteerInteraction::~ASteerInteraction()
{
	if (m_pNode != nullptr)
		m_pNode->InteractionDestroyed(this);
}

bool ASteerInteraction::UpdateCheckFinished(float time, ASteer* steer)
{
	if (IsFinished(steer))
	{
		CancelInteraction(steer);
		return true;
	}
	Update(time, steer);
	return false;
}

void ASteerInteraction::CancelInteraction(ASteer* steer)
{
	steer->CancelSteerInteraction();
}

ASteerInteractionNode::ASteerInteractionNode() = default;
ASteerInteractionNode::ASteerInteractionNode(const ASteerInteractionNode& other) = default;
ASteerInteractionNode::~ASteerInteractionNode() = default;

bool ASteerInteractionNode::Initialise(const PProperties*)
{
	return false;
}

ASteerInteraction* ASteerInteractionNode::CheckForNewInteraction(ASteer*)
{
	return nullptr;
}

void ASteerInteractionNode::InteractionDestroyed(ASteerInteraction*)
{
}

ASteerInteractionManager::ASteerInteractionManager() : m_fCheckPeriod(0.0f), m_fTime(0.0f)
{
}

ASteerInteractionManager::~ASteerInteractionManager() = default;

bool ASteerInteractionManager::Create()
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString("Data/IntnList.ini"), properties))
		return false;

	Toshi::TCStringPool* pool = Toshi::TSystem::GetCStringPool();
	const TPCString interactionName = pool->Get("Interaction");
	const TPCString className = pool->Get("Class");
	const TPCString typeName = pool->Get("Type");
	auto position = properties.Begin();
	while (const PProperties::PProperty* property = properties.FindProperty(interactionName, position))
	{
		const PProperties* interaction = property->GetValue()->GetProperties();
		// The original doesn't check whether there is a class.
		const PPropertyValue* cls = interaction->GetProperty(className);
		const TClass* found = cls == nullptr ? nullptr
		                                     : TClass::Find(cls->GetTPCString().GetCString().GetString(0),
		                                                    &ASteerInteractionNode::m_sClass);
		if (found == nullptr)
			continue;
		const PPropertyValue* type = interaction->GetProperty(typeName);
		const bool isAtRoadPoint =
		    type != nullptr && type->GetTPCString().GetCString().CompareNoCase("AtRoadPoint", -1) == 0;
		auto* node = static_cast<ASteerInteractionNode*>(found->CreateObject());
		if (node->Initialise(interaction))
			(isAtRoadPoint ? m_oAtRoadPoint : m_oAnywhere).InsertTail(node);
		else
			delete node;
	}
	return true;
}

void ASteerInteractionManager::Update(float time)
{
	if (m_fTime > m_fCheckPeriod)
		m_fTime = 0.0f;
	m_fTime += time;
}

bool ASteerInteractionManager::CheckForNewInteraction(ASteer* steer)
{
	return m_fTime > m_fCheckPeriod && CheckForNewInteractionAux(m_oAnywhere, steer);
}

bool ASteerInteractionManager::CheckForNewInteractionAtRoadPoint(ASteer* steer)
{
	return CheckForNewInteractionAux(m_oAtRoadPoint, steer);
}

bool ASteerInteractionManager::CheckForNewInteractionAux(Nodes& nodes, ASteer* steer)
{
	for (ASteerInteractionNode* node = nodes.Begin(); node != nodes.End(); node = node->Next())
	{
		if (ASteerInteraction* interaction = node->CheckForNewInteraction(steer))
		{
			if (steer->AssignSteerInteraction(interaction))
				return true;
			delete interaction;
			return false;
		}
	}
	return false;
}

AManualInteraction::AManualInteraction(ASteer* steer) : ASteerInteraction(nullptr, steer), m_bIsFinished(false)
{
	steer->GetSteerKinematics()->SetDesiredSpeed(0.0f);
}

AManualInteraction::~AManualInteraction() = default;

void AManualInteraction::Update(float, ASteer*)
{
}

bool AManualInteraction::IsFinished(ASteer* steer)
{
	if (steer->GetCurrentSteerInteraction() == nullptr)
		m_bIsFinished = true;
	return m_bIsFinished;
}

void AManualInteraction::CancelInteraction(ASteer* steer)
{
	m_bIsFinished = true;
	ASteerInteraction::CancelInteraction(steer);
}

bool AManualInteraction::IsUnitStopped(ASteer* steer)
{
	return IsFinished(steer) || !(steer->GetSpeed() >= Toshi::TMath::FLOATEPSILON);
}

void AManualInteraction::SetFinished()
{
	m_bIsFinished = true;
}
