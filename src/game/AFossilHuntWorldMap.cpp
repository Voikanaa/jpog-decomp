#include "game/AFossilHuntWorldMap.h"

#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntGroundSet.h"
#include "game/AFossilHuntManager.h"
#include "game/AGUIInputContext.h"
#include "game/AGUISystem.h"
#include "game/AParkManager.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIClassDefinition.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUITextureSection.h"

using namespace jpog::pguicore;
using namespace Toshi;

const char* AFossilHuntWorldMap::caszIconTextureNames[ICON_COUNT] = {
    "FslHunt_WorldMapSite_Disabled",
    "FslHunt_WorldMapSite_Locked_CanUnlock",
    "FslHunt_WorldMapSite_Locked_CantUnlock",
    "FslHunt_WorldMapSite_Enabled",
};

namespace
{

constexpr int HALF_WIDTH = 256;
constexpr int HEIGHT = 256;

} // namespace

PGUI_DEFINE_CLASS(AFossilHuntWorldMap, AFossilHuntRegionMap, TGUIWidgetInfo, ms_widget_info)
PGUI_DEFINE_STATIC_WIDGET_INFO(AFossilHuntWorldMap)

void AFossilHuntWorldMap::InitialiseStatic()
{
	const PropertyLists<AFossilHuntWorldMap> properties(ms_oPropertySet, ms_oPropertySetOrdered,
	                                                    AFossilHuntRegionMap::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("AFossilHuntWorldMap", "Fossil Hunt World Map", ms_oPropertySetOrdered,
	                                     AFossilHuntRegionMap::ms_widget_info, true, 0, {});
}

AFossilHuntWorldMap::AFossilHuntWorldMap()
{
	m_pWidgetInfo = ms_widget_info;
	m_pReticle = jpog::CreateMapReticle();
	AddWidget(m_pReticle, false);
	TCStringPool& pool = *TSystem::GetCStringPool();
	m_pLeftHalf = jpog::FindTextureSection(pool.Get("FslHunt_worldmapa"));
	m_pRightHalf = jpog::FindTextureSection(pool.Get("FslHunt_worldmapb"));
	for (int i = 0; i < ICON_COUNT; ++i)
		m_apIcons[i] = jpog::FindTextureSection(pool.Get(caszIconTextureNames[i]));
}

AFossilHuntWorldMap::AFossilHuntWorldMap(const AFossilHuntWorldMap& other) : AFossilHuntRegionMap(other)
{
	m_pWidgetInfo = ms_widget_info;
}

AFossilHuntWorldMap::~AFossilHuntWorldMap() = default;

bool AFossilHuntWorldMap::Deserialise(const PProperties* properties)
{
	return AFossilHuntRegionMap::Deserialise(properties);
}

bool AFossilHuntWorldMap::Serialise(PProperties* properties)
{
	return AFossilHuntRegionMap::Serialise(properties);
}

AFossilHuntWorldMap* AFossilHuntWorldMap::Clone() const
{
	return new AFossilHuntWorldMap(*this);
}

bool AFossilHuntWorldMap::OnButtonPress(TInputInterface::InputEvent*, int)
{
	if (m_pSelectedRegion == nullptr)
		return false;
	SetFixedSelectedRegion(true);
	AGUISystem::GetGUISystem()->GetInputContext()->PopupContextMenu(this);
	return true;
}

bool AFossilHuntWorldMap::OnPaint(TGUIDisplayContext* context)
{
	context->DrawTextureSection(m_pLeftHalf, TGUIColour(), 0, 0, HALF_WIDTH, HEIGHT, ALIGN_CENTRE, ALIGN_CENTRE);
	context->DrawTextureSection(m_pRightHalf, TGUIColour(), HALF_WIDTH, 0, HALF_WIDTH, HEIGHT, ALIGN_CENTRE,
	                            ALIGN_CENTRE);
	for (AFossilHuntRegion* region = m_pRegions->Begin(); region != m_pRegions->End(); region = region->Next())
		jpog::DrawCentred(*context, *m_apIcons[GetIconTypeForGround(static_cast<AFossilHuntGround*>(region))],
		                  static_cast<int>(region->m_oPosition.x), static_cast<int>(region->m_oPosition.y));
	return TGUIWidget::OnPaint(context);
}

void AFossilHuntWorldMap::Layout(short, short)
{
	SetSize(2 * HALF_WIDTH, HEIGHT);
}

void AFossilHuntWorldMap::OnUpdate(float deltaTime)
{
	AFossilHuntRegionMap::OnUpdate(deltaTime);
}

AFossilHuntWorldMap::IconType AFossilHuntWorldMap::GetIconTypeForGround(AFossilHuntGround* ground)
{
	if (!ground->IsEnabled())
		return ICON_DISABLED;
	if (ground->IsUnlocked())
		return ICON_UNLOCKED;
	const bool canUnlock = ground->IsLinkedToGroundSet() &&
	                       AParkManager::GetFossilHuntManager()->FindHuntingGroundSetForGround(ground)->GetStatus() ==
	                           AFossilHuntGroundSet::STATUS_OPEN;
	return canUnlock ? ICON_CAN_UNLOCK : ICON_CANT_UNLOCK;
}
