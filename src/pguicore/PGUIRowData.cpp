#include "pguicore/PGUIRowData.h"

#include "pguicore/PGUIPropertyValueFactory.h"
#include "pguicore/ValueArrays.h"
#include "ppropertyparser/PPropertyValue.h"

#include <algorithm>

using namespace jpog::pguicore;

PGUIRowData::PGUIRowData(int columnCount, const int* const valueCounts, unsigned int state)
    : m_iColumnCount(columnCount), m_apValues(nullptr), m_auiStates(nullptr)
{
	PGUIPropertyValueFactory::GetSingleton()->AllocateRowData(valueCounts, columnCount, m_apValues, m_auiStates);
	SetState(state);
}

// The original shares the values, which both then delete, and leaves the number of columns undefined.
PGUIRowData::PGUIRowData(const PGUIRowData& other)
    : TNode(), m_iColumnCount(other.m_iColumnCount),
      m_apValues(new PPropertyValue*[static_cast<std::size_t>(other.m_iColumnCount)]),
      m_auiStates(new unsigned int[static_cast<std::size_t>(other.m_iColumnCount)])
{
	std::transform(other.m_apValues, other.m_apValues + m_iColumnCount, m_apValues, CopyValues);
	std::copy_n(other.m_auiStates, m_iColumnCount, m_auiStates);
}

PGUIRowData::~PGUIRowData()
{
	PGUIPropertyValueFactory::GetSingleton()->DeallocateRowData(m_iColumnCount, m_apValues, m_auiStates);
}

PGUIRowData* PGUIRowData::Clone() const
{
	return new PGUIRowData(*this);
}

int PGUIRowData::GetColumnCount() const
{
	return m_iColumnCount;
}

PPropertyValue* PGUIRowData::GetParameterValues(int column)
{
	return m_apValues[column];
}

PPropertyValue** PGUIRowData::GetParameterValues()
{
	return m_apValues;
}

void PGUIRowData::SetState(unsigned int state)
{
	for (int i = 0; i < m_iColumnCount; ++i)
		SetState(i, state);
}

void PGUIRowData::AddState(unsigned int mask)
{
	for (int i = 0; i < m_iColumnCount; ++i)
		AddState(i, mask);
}

void PGUIRowData::RemoveState(unsigned int mask)
{
	for (int i = 0; i < m_iColumnCount; ++i)
		RemoveState(i, mask);
}

unsigned int PGUIRowData::GetState() const
{
	return m_auiStates[0];
}

void PGUIRowData::SetState(int column, unsigned int state)
{
	m_auiStates[column] = state;
}

void PGUIRowData::AddState(int column, unsigned int mask)
{
	m_auiStates[column] |= mask;
}

void PGUIRowData::RemoveState(int column, unsigned int mask)
{
	m_auiStates[column] &= ~mask;
}

unsigned int PGUIRowData::GetState(int column) const
{
	return m_auiStates[column];
}
