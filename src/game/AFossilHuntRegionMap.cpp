#include "game/AFossilHuntRegionMap.h"

#include "game/AFossilHuntDialog.h"
#include "game/AFossilHuntRegion.h"
#include "game/AGUISystem.h"
#include "pguicore/PGUIClassDefinition.h"
#include "pguicore/PGUIPanel.h"
#include "pguicore/WidgetHelpers.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIComponent.h"
#include "toshi/gui/TGUIContexts.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIElement.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/math/TMath.h"

#include <cmath>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

constexpr int MAP_SIZE = 256;
constexpr int RETICLE_SIZE = 64;
constexpr float POINTER_DISTANCE = 100.0f; // places further away aren't selected

float s_fReticleTime = 0.0f;

struct ComponentAccess : TGUIComponent
{
	using TGUIComponent::GetComponentInfo;
};

void SetReticleColour(const TGUIWidget& reticle, const TGUIColour& colour)
{
	TGUIComponent& picture = *reticle.GetStyle()->GetRootComponent(0).GetStates().Begin()->GetComponents().Begin();
	const int count = (picture.*&ComponentAccess::GetComponentInfo)()->GetElementCount();
	for (int i = 0; i < count; ++i)
		picture.GetElement(i).SetColour(colour);
}

void PlayScreenSound(TGUIWidget& widget, const char* name)
{
	TCStringPool& pool = *TSystem::GetCStringPool();
	TGUISoundFactory& sounds = *AGUISystem::GetGUISystem()->GetGUIInterface()->GetSoundFactory();
	widget.GetScreen()->GetAudioContext()->PlaySound(
	    sounds.GetSoundID(PPropertyName(pool.Get("TGUIScreen"), pool.Get(name))));
}

} // namespace

PGUI_DEFINE_CLASS(AFossilHuntRegionMap, TGUIWidget, TGUIWidgetInfo, ms_widget_info)
PGUI_DEFINE_STATIC_WIDGET_INFO(AFossilHuntRegionMap)

void AFossilHuntRegionMap::InitialiseStatic()
{
	const PropertyLists<AFossilHuntRegionMap> properties(ms_oPropertySet, ms_oPropertySetOrdered,
	                                                     TGUIWidget::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("AFossilHuntRegionMap", "(Abstract) Fossil Hunt Region Map",
	                                     ms_oPropertySetOrdered, TGUIWidget::ms_widget_info, false, 0, {});
}

TGUIWidget* jpog::CreateMapReticle()
{
	auto* reticle = new PGUIPanel();
	reticle->SetStyle(AGUISystem::GetGUISystem()->GetGUIInterface()->FindStyleInstance(
	    TSystem::GetCStringPool()->Get("tFossilHuntRecticle")));
	reticle->SetState(TGUIWidget::STATE_ENABLED, false);
	reticle->SetState(TGUIWidget::STATE_VISIBLE, true);
	return reticle;
}

void jpog::DrawCentred(TGUIDisplayContext& context, const TGUITextureSection& picture, int x, int y)
{
	const int width = picture.GetWidth();
	const int height = picture.GetHeight();
	context.DrawTextureSection(&picture, TGUIColour(), x - width / 2, y - height / 2, width, height, ALIGN_CENTRE,
	                           ALIGN_CENTRE);
}

AFossilHuntRegionMap::AFossilHuntRegionMap()
{
	m_pWidgetInfo = ms_widget_info;
}

AFossilHuntRegionMap::AFossilHuntRegionMap(const AFossilHuntRegionMap& other) : TGUIWidget(other)
{
	m_pWidgetInfo = ms_widget_info;
}

AFossilHuntRegionMap::~AFossilHuntRegionMap()
{
	delete m_pReticle;
}

bool AFossilHuntRegionMap::Deserialise(const PProperties* properties)
{
	return TGUIWidget::Deserialise(properties);
}

bool AFossilHuntRegionMap::Serialise(PProperties* properties)
{
	return TGUIWidget::Serialise(properties);
}

AFossilHuntRegionMap* AFossilHuntRegionMap::Clone() const
{
	return new AFossilHuntRegionMap(*this);
}

bool AFossilHuntRegionMap::AcceptsFocus() const
{
	return true;
}

bool AFossilHuntRegionMap::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	if (TGUIWidget::OnButtonPress(event, action) || (action & (ACTION_SELECT | ACTION_POINTER)) != 0)
		return true;
	if ((action & ACTION_RIGHT) != 0)
		MoveRecticle(TVector2(1.0f, 0.0f));
	else if ((action & ACTION_LEFT) != 0)
		MoveRecticle(TVector2(-1.0f, 0.0f));
	else if ((action & ACTION_UP) != 0)
		MoveRecticle(TVector2(0.0f, -1.0f));
	else if ((action & ACTION_DOWN) != 0)
		MoveRecticle(TVector2(0.0f, 1.0f));
	else
		return false;
	return true;
}

bool AFossilHuntRegionMap::OnButtonRelease(TInputInterface::InputEvent* event, int action)
{
	return TGUIWidget::OnButtonRelease(event, action) || (action & (ACTION_SELECT | ACTION_POINTER)) != 0;
}

bool AFossilHuntRegionMap::OnPointerMove(int x, int y)
{
	if (m_bIsSelectionFixed)
		return true;
	const TVector2 pointer(static_cast<float>(x), static_cast<float>(y));
	AFossilHuntRegion* nearest = m_pSelectedRegion;
	float nearestDistance = POINTER_DISTANCE;
	for (AFossilHuntRegion* region = m_pRegions->Begin(); region != m_pRegions->End(); region = region->Next())
	{
		TVector2 offset = region->m_oPosition;
		offset.Subtract(pointer);
		const float distance = offset.Magnitude();
		if (distance < nearestDistance)
		{
			nearest = region;
			nearestDistance = distance;
		}
	}
	if (nearest != m_pSelectedRegion)
	{
		SetSelectedRegion(nearest);
		if (m_pOwnerDialog != nullptr)
			m_pOwnerDialog->OnMapFocusChange(this);
	}
	return true;
}

bool AFossilHuntRegionMap::OnPointerEnter()
{
	m_bIsSelectionFixed = false;
	return TGUIWidget::OnPointerEnter();
}

bool AFossilHuntRegionMap::OnPointerExit()
{
	if (!m_bIsSelectionFixed)
		SetSelectedRegion(nullptr);
	return TGUIWidget::OnPointerExit();
}

void AFossilHuntRegionMap::Pack()
{
	m_bValidated = true;
}

void AFossilHuntRegionMap::Layout(short, short)
{
	SetSize(MAP_SIZE, MAP_SIZE);
}

void AFossilHuntRegionMap::SetSelectedRegion(AFossilHuntRegion* region)
{
	m_pSelectedRegion = region;
	m_pReticle->SetState(STATE_VISIBLE, region != nullptr);
	if (region == nullptr)
		return;
	const TVector2& position = region->m_oPosition;
	m_pReticle->SetPosition(static_cast<int>(position.x) - RETICLE_SIZE / 2,
	                        static_cast<int>(position.y) - RETICLE_SIZE / 2);
	m_pReticle->SetFixedSize(RETICLE_SIZE, RETICLE_SIZE);
	m_pReticle->Pack();
	SetReticleColour(*m_pReticle, TGUIColour(static_cast<unsigned char>(255), 203, 0, 255));
}

// The marker grows and shrinks five times a second.
void AFossilHuntRegionMap::OnUpdate(float deltaTime)
{
	if (m_pSelectedRegion == nullptr)
		return;
	s_fReticleTime = deltaTime + s_fReticleTime;
	const float angle = s_fReticleTime * 5.0f * (2.0f * TMath::PI);
	const float swing = static_cast<float>(std::sin(static_cast<double>(angle)));
	const int growth = static_cast<int>(swing * 16.0f / 2.0f);
	const TVector2& position = m_pSelectedRegion->m_oPosition;
	m_pReticle->SetPosition(static_cast<int>(position.x) - (growth + RETICLE_SIZE / 2),
	                        static_cast<int>(position.y) - (growth + RETICLE_SIZE / 2));
	m_pReticle->SetFixedSize(2 * growth + RETICLE_SIZE, 2 * growth + RETICLE_SIZE);
	m_pReticle->Pack();
}

int AFossilHuntRegionMap::GetXOffset() const
{
	return 0;
}

int AFossilHuntRegionMap::GetYOffset() const
{
	return 0;
}

void AFossilHuntRegionMap::SetRegionList(TNodeList<AFossilHuntRegion>& regions)
{
	m_pRegions = &regions;
	SetSelectedRegion(regions.IsEmpty() ? nullptr : regions.Begin());
}

void AFossilHuntRegionMap::SetFixedSelectedRegion(bool isFixed)
{
	m_bIsSelectionFixed = isFixed;
}

void AFossilHuntRegionMap::MoveRecticle(const TVector2& direction)
{
	if (m_pSelectedRegion == nullptr)
		return;
	const TVector2 start = m_pSelectedRegion->m_oPosition;
	AFossilHuntRegion* nearest = m_pSelectedRegion;
	float nearestDistance = 1e10f;
	for (AFossilHuntRegion* region = m_pRegions->Begin(); region != m_pRegions->End(); region = region->Next())
	{
		if (region == m_pSelectedRegion)
			continue;
		TVector2 offset = region->m_oPosition;
		offset.Subtract(start);
		if (TVector2::DotProduct(direction, offset) <= 0.0f)
			continue;
		const float distance = offset.Magnitude();
		if (distance < nearestDistance)
		{
			nearest = region;
			nearestDistance = distance;
		}
	}
	if (nearest == m_pSelectedRegion)
	{
		PlayScreenSound(*this, "navigate_fail");
		return;
	}
	PlayScreenSound(*this, "navigate");
	SetSelectedRegion(nearest);
	if (m_pOwnerDialog != nullptr)
		m_pOwnerDialog->OnMapFocusChange(this);
}
