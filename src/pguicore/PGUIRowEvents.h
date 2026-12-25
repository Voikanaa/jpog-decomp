#pragma once

class PGUIRowData;

namespace Toshi
{

// The events of a table (PGUITableBox). The original has them inline only; the names of the members are ours.
class PGUIRowChangeEvent
{
public:
	PGUIRowData* m_pRow; // the selected one; null for none
};

class PGUIRowSelectEvent
{
public:
	PGUIRowData* m_pRow;
	int m_iColumn; // -1 if it wasn't the pointer
	int m_iAction; // 0 for the pointer, 2 for a button
};

} // namespace Toshi
