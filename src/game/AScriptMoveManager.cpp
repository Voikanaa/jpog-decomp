#include "game/AScriptMoveManager.h"

#include "game/SaveLists.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AScriptMoveManager, TObject)

AScriptMoveManager::AScriptMoveManager() : m_oTransitions(10, 0)
{
}

AScriptMoveManager::~AScriptMoveManager()
{
	ClearTransitions();
}

void AScriptMoveManager::AddTransition(ACameraMove::Transition* transition)
{
	m_oTransitions.Push(transition);
}

void AScriptMoveManager::ClearTransitions()
{
	jpog::DeleteObjects(m_oTransitions);
}

ACameraMove::Transition* AScriptMoveManager::GetTransition(const int& index)
{
	return m_oTransitions[index];
}

int AScriptMoveManager::GetNumTransitions() const
{
	return m_oTransitions.GetNumElements();
}

bool AScriptMoveManager::Serialise(ASaveData& data)
{
	jpog::SaveObjects(data, m_oTransitions);
	return true;
}

bool AScriptMoveManager::Deserialise(ASaveData& data)
{
	ClearTransitions();
	jpog::LoadObjects(data, m_oTransitions);
	return true;
}
