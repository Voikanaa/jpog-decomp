#pragma once

namespace Toshi
{

// Thrown when the player uses a button, a slider or an item of a list. The original has it inline only; the members'
// names are ours.
class TGUIActionEvent
{
public:
	int m_iAction = 0;
};

} // namespace Toshi
