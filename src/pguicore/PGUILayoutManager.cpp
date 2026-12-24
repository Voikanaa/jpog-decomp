#include "pguicore/PGUILayoutManager.h"

#include "pguicore/PGUIClassDefinition.h"

#include <limits>

using namespace jpog::pguicore;

namespace Toshi
{

JPOG_DEFINE_CLASS_COMMON(PGUILayoutManager, TGUILayoutManager)
JPOG_DEFINE_PROPERTY_LISTS(PGUILayoutManager, TGUILayoutInfo, ms_layout_info)

TObject* PGUILayoutManager::CreateObject()
{
	return nullptr;
}

TObject* PGUILayoutManager::CreateObjectInPlace(void*)
{
	return nullptr;
}

void PGUILayoutManager::InitialiseStatic()
{
	using This = PGUILayoutManager;
	PropertyLists<This> properties(ms_oPropertySet, ms_oPropertySetOrdered, nullptr);
	properties.Add("padx", &This::Set_padx_property, &This::Get_padx_property, PPropertyValue::TYPE_INT);
	properties.Add("pady", &This::Set_pady_property, &This::Get_pady_property, PPropertyValue::TYPE_INT);
	properties.Add("samewidth", &This::Set_samewidth_property, &This::Get_samewidth_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("sameheight", &This::Set_sameheight_property, &This::Get_sameheight_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("fillhorizontal", &This::Set_fillhorizontal_property, &This::Get_fillhorizontal_property,
	               PPropertyValue::TYPE_BOOL);
	properties.Add("fillvertical", &This::Set_fillvertical_property, &This::Get_fillvertical_property,
	               PPropertyValue::TYPE_BOOL);
}

PGUILayoutManager::PGUILayoutManager()
{
	m_pLayoutInfo = ms_layout_info;
}

PGUILayoutManager::PGUILayoutManager(const PGUILayoutManager& other)
    : TGUILayoutManager(other), m_iPadX(other.m_iPadX), m_iPadY(other.m_iPadY), m_bSameWidth(other.m_bSameWidth),
      m_bSameHeight(other.m_bSameHeight), m_bFillHorizontal(other.m_bFillHorizontal),
      m_bFillVertical(other.m_bFillVertical)
{
	m_pLayoutInfo = ms_layout_info;
}

PGUILayoutManager::~PGUILayoutManager()
{
}

int PGUILayoutManager::GetPadX() const
{
	return m_iPadX;
}

int PGUILayoutManager::GetPadY() const
{
	return m_iPadY;
}

void PGUILayoutManager::SetPadX(int x)
{
	m_iPadX = static_cast<std::int16_t>(x);
}

void PGUILayoutManager::SetPadY(int y)
{
	m_iPadY = static_cast<std::int16_t>(y);
}

void PGUILayoutManager::SetPad(int x, int y)
{
	SetPadX(x);
	SetPadY(y);
}

bool PGUILayoutManager::GetForceSameWidth() const
{
	return m_bSameWidth;
}

bool PGUILayoutManager::GetForceSameHeight() const
{
	return m_bSameHeight;
}

void PGUILayoutManager::SetForceSameWidth(bool same)
{
	m_bSameWidth = same;
}

void PGUILayoutManager::SetForceSameHeight(bool same)
{
	m_bSameHeight = same;
}

PGUI_DEFINE_PROPERTY_IN_RANGE(PGUILayoutManager, padx, m_iPadX, 0, std::numeric_limits<int>::max())
PGUI_DEFINE_PROPERTY_IN_RANGE(PGUILayoutManager, pady, m_iPadY, 0, std::numeric_limits<int>::max())
PGUI_DEFINE_PROPERTY(PGUILayoutManager, samewidth, m_bSameWidth)
PGUI_DEFINE_PROPERTY(PGUILayoutManager, sameheight, m_bSameHeight)
PGUI_DEFINE_PROPERTY(PGUILayoutManager, fillhorizontal, m_bFillHorizontal)
PGUI_DEFINE_PROPERTY(PGUILayoutManager, fillvertical, m_bFillVertical)

} // namespace Toshi
