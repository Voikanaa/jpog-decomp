#pragma once

class PGUIItemData;

namespace Toshi
{

// Thrown when another item of a list or a menu is selected. The original has it inline only; the name of the member is
// ours.
class PGUIItemChangeEvent
{
public:
	PGUIItemData* m_pItem; // null for none
};

} // namespace Toshi
