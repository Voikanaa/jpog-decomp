#include "game/AFossilHuntGroundMap.h"

#include "game/AFossilHuntDigSite.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntManager.h"
#include "game/AGUIInputContext.h"
#include "game/AGUISystem.h"
#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIClassDefinition.h"
#include "toshi/gui/TGUIColour.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWidgetAction.h"

using namespace jpog::pguicore;
using namespace Toshi;

const AFossilHuntGroundMap::PositionOffset AFossilHuntGroundMap::sm_caTentOffsets[5][5] = {
    {}, {}, {{}, {-6, 8}, {5, 8}}, {{}, {-13, 8}, {-1, 8}, {11, 8}}, {{}, {-16, 8}, {-5, 8}, {5, 8}, {16, 8}},
};

namespace
{

constexpr int BACKGROUND_SIZE = 256;
constexpr int DOODAD_REMOVE = 0x1000A;
constexpr int DOODAD_ADD = 0x1000B;

constexpr int SOUND_NOT_POSSIBLE = 0x0B;
constexpr int SOUND_FIRST_TEAM = 0;
constexpr int SOUND_TEAM = 6;
constexpr auto VOICE_TEAM = static_cast<ASoundManager::VOICE>(0);
constexpr auto VOICE_TYPE_DNA = static_cast<ASoundManager::VOICETYPE>(6);

AFossilHuntManager& GetManager()
{
	return *AParkManager::GetFossilHuntManager();
}

} // namespace

PGUI_DEFINE_CLASS(AFossilHuntGroundMap, AFossilHuntRegionMap, TGUIWidgetInfo, ms_widget_info)
PGUI_DEFINE_STATIC_WIDGET_INFO(AFossilHuntGroundMap)

void AFossilHuntGroundMap::InitialiseStatic()
{
	const PropertyLists<AFossilHuntGroundMap> properties(ms_oPropertySet, ms_oPropertySetOrdered,
	                                                     AFossilHuntRegionMap::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("AFossilHuntGroundMap", "Fossil Hunt Ground  Map", ms_oPropertySetOrdered,
	                                     AFossilHuntRegionMap::ms_widget_info, true, 0, {});
}

AFossilHuntGroundMap::AFossilHuntGroundMap()
{
	m_pWidgetInfo = ms_widget_info;
	m_pReticle = jpog::CreateMapReticle();
	TCStringPool& pool = *TSystem::GetCStringPool();
	m_pSite = jpog::FindTextureSection(pool.Get("CampsiteUnselected"));
	m_pSelectedSite = jpog::FindTextureSection(pool.Get("CampsiteSelected"));
	m_pMissingTeam = jpog::FindTextureSection(pool.Get("TeamUnavailable"));
	m_pTeam = jpog::FindTextureSection(pool.Get("TeamAvailable"));
	AddWidget(m_pReticle, false);
	m_pAddAction = AGUIInputContext::AddWidgetAction(this, DOODAD_ADD, AGUICommands::COMMAND_FSL_HUNT_ADD_TEAM);
	m_pRemoveAction =
	    AGUIInputContext::AddWidgetAction(this, DOODAD_REMOVE, AGUICommands::COMMAND_FSL_HUNT_REMOVE_TEAM);
}

AFossilHuntGroundMap::AFossilHuntGroundMap(const AFossilHuntGroundMap& other) : AFossilHuntRegionMap(other)
{
	m_pWidgetInfo = ms_widget_info;
}

AFossilHuntGroundMap::~AFossilHuntGroundMap() = default;

bool AFossilHuntGroundMap::Deserialise(const PProperties* properties)
{
	return AFossilHuntRegionMap::Deserialise(properties);
}

bool AFossilHuntGroundMap::Serialise(PProperties* properties)
{
	return AFossilHuntRegionMap::Serialise(properties);
}

AFossilHuntGroundMap* AFossilHuntGroundMap::Clone() const
{
	return new AFossilHuntGroundMap(*this);
}

bool AFossilHuntGroundMap::OnPaint(TGUIDisplayContext* context)
{
	context->DrawTextureSection(m_pHuntGround->GetBackground(), TGUIColour(), 0, 0, BACKGROUND_SIZE, BACKGROUND_SIZE,
	                            ALIGN_CENTRE, ALIGN_CENTRE);
	for (AFossilHuntRegion* region = m_pRegions->Begin(); region != m_pRegions->End(); region = region->Next())
	{
		const auto& site = static_cast<const AFossilHuntDigSite&>(*region);
		const int x = static_cast<int>(region->m_oPosition.x);
		const int y = static_cast<int>(region->m_oPosition.y);
		jpog::DrawCentred(*context, region == m_pSelectedRegion ? *m_pSelectedSite : *m_pSite, x, y);
		for (int team = 0; team < site.GetMaxTeams(); ++team)
		{
			const TGUITextureSection* tent = team < site.GetAllocatedTeams() ? m_pTeam : m_pMissingTeam;
			const PositionOffset& offset = sm_caTentOffsets[site.GetMaxTeams()][team + 1];
			if (tent != nullptr)
				jpog::DrawCentred(*context, *tent, x + offset.m_iX, y + offset.m_iY);
		}
	}
	return TGUIWidget::OnPaint(context);
}

void AFossilHuntGroundMap::SetSelectedRegion(AFossilHuntRegion* region)
{
	AFossilHuntRegionMap::SetSelectedRegion(region);
	UpdateWidgetActions();
}

int AFossilHuntGroundMap::GetXOffset() const
{
	return 256;
}

int AFossilHuntGroundMap::GetYOffset() const
{
	return 0;
}

bool AFossilHuntGroundMap::OnAddTeam()
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	auto* site = static_cast<AFossilHuntDigSite*>(m_pSelectedRegion);
	if (GetManager().GetAllocatedTeams() >= GetManager().GetMaxTeams() || site == nullptr ||
	    site->GetAllocatedTeams() >= site->GetMaxTeams())
	{
		sounds.PlaySound(SOUND_NOT_POSSIBLE);
		return true;
	}
	const bool isFirst = site->GetAllocatedTeams() == 0 && !site->HaveDug();
	sounds.PlaySound(isFirst ? SOUND_FIRST_TEAM : SOUND_TEAM);
	GetManager().SetAllocatedTeams(GetManager().GetAllocatedTeams() + 1);
	site->SetAllocatedTeams(site->GetAllocatedTeams() + 1);
	UpdateWidgetActions();
	sounds.PlayVoice(VOICE_TEAM, VOICE_TYPE_DNA);
	return true;
}

bool AFossilHuntGroundMap::OnRemoveTeam()
{
	ASoundManager& sounds = *ASoundManager::GetInstance();
	auto* site = static_cast<AFossilHuntDigSite*>(m_pSelectedRegion);
	if (site == nullptr || site->GetAllocatedTeams() <= 0)
	{
		sounds.PlaySound(SOUND_NOT_POSSIBLE);
		return true;
	}
	sounds.PlaySound(SOUND_TEAM);
	GetManager().SetAllocatedTeams(GetManager().GetAllocatedTeams() - 1);
	site->SetAllocatedTeams(site->GetAllocatedTeams() - 1);
	UpdateWidgetActions();
	return true;
}

void AFossilHuntGroundMap::UpdateWidgetActions()
{
	const auto* site = static_cast<AFossilHuntDigSite*>(m_pSelectedRegion);
	const bool hasTeams = site != nullptr && site->GetAllocatedTeams() > 0;
	const bool hasRoom = site != nullptr && site->GetAllocatedTeams() < site->GetMaxTeams();
	m_pRemoveAction->SetEnabled(hasTeams);
	m_pAddAction->SetEnabled(hasRoom && GetManager().GetAllocatedTeams() < GetManager().GetMaxTeams());
	AGUISystem::GetGUISystem()->UpdateContextButtonLabels();
}
