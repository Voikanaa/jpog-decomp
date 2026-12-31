#include "game/AMiniGameController.h"

#include "game/AParkManager.h"
#include "game/ASaveData.h"
#include "game/SaveLists.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

namespace jpog
{

struct MiniGameLists
{
	static MiniGameParamListNode& GetList(AMiniGameController& games, const int& id); // adds it if there is none
};

} // namespace jpog

Toshi::TEmitter<AMiniGameController, AMiniGameController::MiniGameControllerEvent>& AMiniGameController::
    GetEventEmitter()
{
	return m_oEmitter;
}

JPOG_DEFINE_CLASS(MiniGameParamListNode, TObject)
JPOG_DEFINE_CLASS_WITH_VERSION(AMiniGameController, TObject, 0x40000)

namespace
{

void SaveParams(ASaveData& data, AParams& params)
{
	data.StartSubSection(params.GetClass().GetName());
	params.Serialise(data);
	data.EndSubSection(params.GetClass().GetName());
}

void LoadParams(ASaveData& data, AParams& params)
{
	data.StartSubSection(params.GetClass().GetName());
	params.Deserialise(data);
	data.EndSubSection(params.GetClass().GetName());
}

} // namespace

unsigned char AMiniGameController::m_uiCheats = 0;

MiniGameParamListNode::MiniGameParamListNode(const MiniGameParamListNode& other)
    : Toshi::TObject(), Toshi::TNodeList<MiniGameParamListNode>::TNode(), // a copy is in no list
      m_iId(other.m_iId), m_oArguments(other.m_oArguments), m_oVariables(other.m_oVariables), m_iCount(other.m_iCount)
{
}

MiniGameParamListNode::~MiniGameParamListNode() = default;

bool MiniGameParamListNode::Serialise(ASaveData& data)
{
	data.PutValue("ListID", m_iId);
	data.PutValue("ParamArrayLength", m_iCount);
	for (int i = 0; i < m_oArguments.GetNumElements(); ++i)
	{
		SaveParams(data, m_oArguments[i]);
		SaveParams(data, m_oVariables[i]);
	}
	return true;
}

bool MiniGameParamListNode::Deserialise(ASaveData& data)
{
	data.GetValue("ListID", m_iId);
	data.GetValue("ParamArrayLength", m_iCount);
	m_oArguments.Resize(0);
	m_oVariables.Resize(0);
	AParams arguments;
	AParams variables;
	for (int i = 0; i < m_iCount; ++i)
	{
		LoadParams(data, arguments);
		LoadParams(data, variables);
		m_oArguments.Push(arguments);
		m_oVariables.Push(variables);
	}
	return true;
}

AMiniGameController::AMiniGameController() = default;

AMiniGameController::~AMiniGameController()
{
	m_oMiniGameListener.Disconnect();
}

bool AMiniGameController::Serialise(ASaveData& data)
{
	// A saved mission makes its own settings when it starts.
	if (AParkManager::GetParkManager()->SaveAsMission())
		m_oLists.DeleteAll();
	jpog::SaveList(data, m_oLists);
	return true;
}

bool AMiniGameController::Deserialise(ASaveData& data)
{
	m_oLists.DeleteAll();
	if (data.GetClassVersionMajor(m_sClass) >= 4)
		jpog::LoadList(data, m_oLists);
	return true;
}

AMiniGameState* AMiniGameController::CreateMiniGame(AUnit* unit, EnumeratedMiniGameType type, const int& list,
                                                    const bool& fadeIn)
{
	AMiniGameState* state = jpog::CreateMiniGameState(unit, type, (m_uiCheats & CHEAT_VEHICLE_SHOOT) != 0);
	if (state && fadeIn)
		state->EnableFadeIn();
	MiniGameControllerEvent event{MiniGameControllerEvent::MINI_GAME_CREATED, state};
	m_oEmitter.Throw(&event);
	m_oMiniGameListener.Disconnect();
	if (!state)
		return nullptr; // the original crashes
	m_oMiniGameListener.Connect(&state->GetMiniGameEvent(), this, OnMiniGameEvent, 0);

	const int id = list == -1 ? m_iDefaultList : list;
	if (id == -1)
		return state;
	MiniGameParamListNode* node = FindNodeByID(id);
	if (!node)
		return state; // the original crashes
	for (int i = 0; i < node->m_iCount; ++i)
	{
		AParams& arguments = node->m_oArguments[i];
		state->SetMiniGameParam(arguments.GetParam(0).GetString(), arguments, node->m_oVariables[i]);
	}
	return state;
}

void AMiniGameController::AddList(const int& id)
{
	auto* list = new MiniGameParamListNode;
	list->m_iId = id;
	m_oLists.InsertTail(list);
}

void AMiniGameController::RemoveList(const int& id)
{
	MiniGameParamListNode* list = FindNodeByID(id);
	if (list)
	{
		m_oLists.Remove(list);
		delete list;
	}
}

void AMiniGameController::AddParam(const int& list, const AParams& arguments, const AParams& variables)
{
	MiniGameParamListNode& node = jpog::MiniGameLists::GetList(*this, list);
	node.m_oArguments.Push(arguments);
	node.m_oVariables.Push(variables);
	++node.m_iCount;
}

void AMiniGameController::SetParam(const int& list, const AParams& arguments, const AParams& variables)
{
	MiniGameParamListNode& node = jpog::MiniGameLists::GetList(*this, list);
	const Toshi::TCString& name = arguments.GetParam(0).GetString();
	for (int i = 0; i < node.m_oArguments.GetNumElements(); ++i)
	{
		if (name.CompareNoCase(node.m_oArguments[i].GetParam(0).GetString().GetString(0), -1) == 0)
		{
			node.m_oArguments[i] = arguments;
			node.m_oVariables[i] = variables;
			return;
		}
	}
	AddParam(list, arguments, variables);
}

void AMiniGameController::ClearAllParams()
{
	m_oLists.DeleteAll();
	m_iDefaultList = -1;
}

void AMiniGameController::ToggleCheatVehicleShootMode()
{
	m_uiCheats ^= CHEAT_VEHICLE_SHOOT;
}

MiniGameParamListNode* AMiniGameController::FindNodeByID(const int& id)
{
	for (MiniGameParamListNode* node = m_oLists.Begin(); node != m_oLists.End(); node = node->Next())
	{
		if (node->m_iId == id)
			return node;
	}
	return nullptr;
}

MiniGameParamListNode& jpog::MiniGameLists::GetList(AMiniGameController& games, const int& id)
{
	if (!games.FindNodeByID(id))
		games.AddList(id);
	return *games.FindNodeByID(id);
}

bool AMiniGameController::OnMiniGameEvent(AMiniGameController*, AMiniGameState*, AMiniGameState::MiniGameEvent*)
{
	return true;
}
