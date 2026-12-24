#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"

class PPropertyValue;

// A row of a PGUITableBox: the parameters and the state of the widget in each column (PGUICore.dll).
class PGUIRowData : public Toshi::TNodeList<PGUIRowData>::TNode
{
public:
	PGUIRowData(int columnCount, const int* const valueCounts, unsigned int state);
	virtual ~PGUIRowData();
	virtual PGUIRowData* Clone() const;

	int GetColumnCount() const;
	PPropertyValue* GetParameterValues(int column);
	PPropertyValue** GetParameterValues();
	// The states are as TGUIWidget's. Without a column these are for all of them.
	void SetState(unsigned int state);
	void AddState(unsigned int mask);
	void RemoveState(unsigned int mask);
	unsigned int GetState() const; // the first column's
	void SetState(int column, unsigned int state);
	void AddState(int column, unsigned int mask);
	void RemoveState(int column, unsigned int mask);
	unsigned int GetState(int column) const;

protected:
	PGUIRowData(const PGUIRowData& other);

private:
	int m_iColumnCount;
	PPropertyValue** m_apValues; // these two of PGUIPropertyValueFactory
	unsigned int* m_auiStates;
};

JPOG_ASSERT_SIZE(PGUIRowData, 0x1C);
