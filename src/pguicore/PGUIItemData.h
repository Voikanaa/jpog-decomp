#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"

class PPropertyValue;

namespace Toshi
{
class TGUIWidget;
}

// An item of a list: the parameters and the state of the widget that shows it (PGUICore.dll).
class PGUIItemData : public Toshi::TNodeList<PGUIItemData>::TNode
{
public:
	PGUIItemData(int valueCount, unsigned int state);
	PGUIItemData(const PPropertyValue& value, unsigned int state);
	virtual ~PGUIItemData();
	virtual PGUIItemData* Clone() const;

	void UpdateWidget(Toshi::TGUIWidget* widget);
	bool CanSelect() const; // whether it is visible and enabled
	void SetState(unsigned int state);
	void SetState(unsigned int mask, unsigned int state);
	void SetState(unsigned int mask, bool on);
	void AddState(unsigned int mask);
	void RemoveState(unsigned int mask);
	unsigned int GetState();
	PPropertyValue* GetParameterValues();

protected:
	PGUIItemData(const PGUIItemData& other);

private:
	PPropertyValue* m_pValues; // of PGUIPropertyValueFactory
	unsigned int m_uiState;    // as TGUIWidget's
};

JPOG_ASSERT_SIZE(PGUIItemData, 0x18);
