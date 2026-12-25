#include "game/AGfxTuneStrata.h"

#include "game/AParkManager.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

#include <iterator>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AGfxTuneStrata, AScrollingState)

namespace
{

// Commands without a name.
constexpr auto COMMAND_PRINT = static_cast<AGUICommands::eSimJPCommandEnum>(0x9F);
constexpr auto COMMAND_PREVIOUS = static_cast<AGUICommands::eSimJPCommandEnum>(0xA0);
constexpr auto COMMAND_NEXT = static_cast<AGUICommands::eSimJPCommandEnum>(0xA1);
constexpr auto COMMAND_MUCH_MORE = static_cast<AGUICommands::eSimJPCommandEnum>(0xA2);
constexpr auto COMMAND_MUCH_LESS = static_cast<AGUICommands::eSimJPCommandEnum>(0xA3);
constexpr auto COMMAND_MORE = static_cast<AGUICommands::eSimJPCommandEnum>(0xA4);
constexpr auto COMMAND_LESS = static_cast<AGUICommands::eSimJPCommandEnum>(0xA5);

struct Value
{
	const char* m_szName;
	float ASimJPTerrain::* m_fnField;
	bool m_bIsScale;
};

} // namespace

namespace jpog
{

// The terrain's fields are only for its friends.
struct StrataValues
{
	static constexpr Value VALUES[] = {
	    {"Strata: m_fDeepWaterScale", &ASimJPTerrain::m_fDeepWaterScale, true},
	    {"Strata: m_fDeepWaterTranslate", &ASimJPTerrain::m_fDeepWaterTranslate, false},
	    {"Strata: m_fBeach", &ASimJPTerrain::m_fBeach, false},
	    {"Strata: m_fHillScale", &ASimJPTerrain::m_fHillScale, true},
	    {"Strata: m_fHillTranslate", &ASimJPTerrain::m_fHillTranslate, false},
	    {"Strata: m_fMountainScale", &ASimJPTerrain::m_fMountainScale, true},
	    {"Strata: m_fMountainTranslate", &ASimJPTerrain::m_fMountainTranslate, false},
	    {"Detection: m_fDeepWaterEnd", &ASimJPTerrain::m_fDeepWaterEnd, false},
	    {"Detection: m_fEndWaterBlend", &ASimJPTerrain::m_fEndWaterBlend, false},
	    {"Detection: m_fHillStartingHeight", &ASimJPTerrain::m_fHillStartingHeight, false},
	    {"Detection: m_fMountainStartingHeight", &ASimJPTerrain::m_fMountainStartingHeight, false},
	    {"Detection: m_fPureMountainHeight", &ASimJPTerrain::m_fPureMountainHeight, false},
	};
	static constexpr unsigned int COUNT = static_cast<unsigned int>(std::size(VALUES));
};

} // namespace jpog

using jpog::StrataValues;

AGfxTuneStrata::AGfxTuneStrata() : m_pNames(new TCString[StrataValues::COUNT])
{
	for (unsigned int i = 0; i < StrataValues::COUNT; ++i)
		m_pNames[i] = StrataValues::VALUES[i].m_szName;
}

AGfxTuneStrata::~AGfxTuneStrata()
{
	delete[] m_pNames;
}

bool AGfxTuneStrata::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case COMMAND_PRINT: // nothing is left of it
		return true;
	case COMMAND_PREVIOUS:
		if (m_uiSelected > 0)
			--m_uiSelected;
		return true;
	case COMMAND_NEXT:
		if (m_uiSelected < StrataValues::COUNT - 1)
			++m_uiSelected;
		return true;
	case COMMAND_MUCH_MORE:
		IncVal(0.5f);
		return true;
	case COMMAND_MUCH_LESS:
		IncVal(-0.5f);
		return true;
	case COMMAND_MORE:
		IncVal(0.02f);
		return true;
	case COMMAND_LESS:
		IncVal(-0.02f);
		return true;
	default:
		return AGameState::ProcessCommand(command, widget);
	}
}

bool AGfxTuneStrata::OnUpdate(float deltaTime)
{
	const Value& selected = StrataValues::VALUES[m_uiSelected];
	float value = AParkManager::GetTerrain()->*selected.m_fnField;
	if (selected.m_bIsScale)
		value *= 255.0f;
	TCString text;
	text.Format("%s = %f", m_pNames[m_uiSelected].GetString(0), static_cast<double>(value));
	GetHUDState().SetStatusMessage(Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(text)));
	return AScrollingState::OnUpdate(deltaTime);
}

void AGfxTuneStrata::OnActivate()
{
	AScrollingState::OnActivate();
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_CANCEL, COMMAND_PREVIOUS, COMMAND_PRINT, COMMAND_NEXT);
	m_uiSelected = 0;
}

void AGfxTuneStrata::OnDeactivate()
{
	AScrollingState::OnDeactivate();
}

void AGfxTuneStrata::IncVal(float amount)
{
	const Value& selected = StrataValues::VALUES[m_uiSelected];
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	terrain.*selected.m_fnField += selected.m_bIsScale ? amount * 0.003921569f : amount;
	terrain.ResetSections(); // a hidden call in the original
}
