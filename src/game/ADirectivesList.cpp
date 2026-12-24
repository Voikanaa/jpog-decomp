#include "game/ADirectivesList.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ADirectivesList, TObject)

namespace
{

ADirectiveNode* GetNode(Toshi::TNodeList<ADirectiveNode>& unused, unsigned int type)
{
	ADirectiveNode* node = unused.Count() == 0 ? new ADirectiveNode() : unused.Begin();
	if (unused.Count() != 0)
		unused.Remove(node);
	node->m_uiType = type;
	return node;
}

} // namespace

ADirectivesList::ADirectivesList()
{
	m_oUnused.InsertTail(new ADirectiveNode());
}

ADirectivesList::~ADirectivesList() = default;

bool ADirectivesList::NewDirective(unsigned int type)
{
	m_oDirectives.InsertHead(GetNode(m_oUnused, type));
	return true;
}

bool ADirectivesList::NewDirective(const ADirectiveNode& node)
{
	m_oDirectives.InsertTail(GetNode(m_oUnused, node.m_uiType));
	return true;
}

bool ADirectivesList::DeleteDirective()
{
	if (IsEmpty())
		return false;
	ADirectiveNode* node = m_oDirectives.Begin();
	m_oDirectives.Remove(node);
	m_oUnused.InsertTail(node);
	return true;
}

const ADirectiveNode* ADirectivesList::GetDirective() const
{
	return IsEmpty() ? nullptr : m_oDirectives.Begin();
}

bool ADirectivesList::IsEmpty() const
{
	return m_oDirectives.Begin() == m_oDirectives.End();
}
