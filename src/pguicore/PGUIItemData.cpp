#include "pguicore/PGUIItemData.h"

#include "pguicore/PGUIPropertyValueFactory.h"
#include "pguicore/ValueArrays.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUIWidget.h"

#include <algorithm>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr unsigned int STATE_SELECTABLE = TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE;
constexpr unsigned int STATE_SHOWN = STATE_SELECTABLE | TGUIWidget::STATE_SELECTED;

} // namespace

PGUIItemData::PGUIItemData(int valueCount, unsigned int state)
    : m_pValues(PGUIPropertyValueFactory::GetSingleton()->AllocateValueArray(valueCount)), m_uiState(state)
{
}

PGUIItemData::PGUIItemData(const PPropertyValue& value, unsigned int state) : PGUIItemData(1, state)
{
	m_pValues[0] = value;
}

// The original shares the values, which both then delete.
PGUIItemData::PGUIItemData(const PGUIItemData& other)
    : TNode(), m_pValues(CopyValues(other.m_pValues)), m_uiState(other.m_uiState)
{
}

PGUIItemData::~PGUIItemData()
{
	PGUIPropertyValueFactory::GetSingleton()->DeallocateValueArray(m_pValues);
}

PGUIItemData* PGUIItemData::Clone() const
{
	return new PGUIItemData(*this);
}

void PGUIItemData::UpdateWidget(TGUIWidget* widget)
{
	if (const TGUIStyle* style = widget->GetStyle())
	{
		// The original reads past the values if the style has more parameters.
		const int count = std::min(style->GetParameterCount(), GetValueCount(m_pValues));
		for (int i = 0; i < count; ++i)
			widget->SetParameter(i, m_pValues[i]);
	}
	widget->SetState(STATE_SHOWN, m_uiState);
}

bool PGUIItemData::CanSelect() const
{
	return (m_uiState & STATE_SELECTABLE) == STATE_SELECTABLE;
}

void PGUIItemData::SetState(unsigned int state)
{
	m_uiState = state;
}

void PGUIItemData::SetState(unsigned int mask, unsigned int state)
{
	m_uiState = (m_uiState & ~mask) | (state & mask);
}

void PGUIItemData::SetState(unsigned int mask, bool on)
{
	SetState(mask, on ? mask : 0u);
}

void PGUIItemData::AddState(unsigned int mask)
{
	m_uiState |= mask;
}

void PGUIItemData::RemoveState(unsigned int mask)
{
	m_uiState &= ~mask;
}

unsigned int PGUIItemData::GetState()
{
	return m_uiState;
}

PPropertyValue* PGUIItemData::GetParameterValues()
{
	return m_pValues;
}
