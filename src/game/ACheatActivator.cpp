#include "game/ACheatActivator.h"

#include "game/ADNAManager.h"
#include "game/ADinoList.h"
#include "game/AFossilHuntManager.h"
#include "game/AGUIMenuItem.h"
#include "game/AInputMap.h"
#include "game/AMiniGameController.h"
#include "game/AMissionController.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/AResearchManager.h"
#include "game/ARoadNetwork.h"
#include "game/ARootState.h"
#include "game/ARootStateController.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisBalloonComponent.h"
#include "game/AVisitorInterface.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(ACheatActivator, TObject)

namespace
{

constexpr int KEPT_COMMANDS = 8;
constexpr int TEXT_HEADING = 0x147C;
constexpr float POPUP_SECONDS = 60.0f; // not used: the message waits for the player
constexpr int MONEY = 10000;
constexpr int MONEY_BIG = 250000;
constexpr int DISEASES = 7;
constexpr float KILL = -1.0f;
constexpr float BALLOON_SECONDS = 1.0f;
constexpr float RATING_CHANGE = 0.2f; // a star
constexpr float RATING_THREE_STARS = 0.601f;
constexpr int MARKET_ITEMS = 8;

constexpr AGUICommands::eSimJPCommandEnum NEXT = AGUICommands::COMMAND_NEXT_SELECTION;
constexpr AGUICommands::eSimJPCommandEnum PREV = AGUICommands::COMMAND_PREV_SELECTION;
constexpr AGUICommands::eSimJPCommandEnum UP = AGUICommands::COMMAND_UP;
constexpr AGUICommands::eSimJPCommandEnum DOWN = AGUICommands::COMMAND_DOWN;
constexpr AGUICommands::eSimJPCommandEnum LEFT = AGUICommands::COMMAND_LEFT;
constexpr AGUICommands::eSimJPCommandEnum RIGHT = AGUICommands::COMMAND_RIGHT;

bool IsCodeCommand(AGUICommands::eSimJPCommandEnum command)
{
	return command == NEXT || command == PREV || command == UP || command == DOWN || command == LEFT ||
	       command == RIGHT;
}

template <class Function> void ForEachUnit(bool (AUnit::*isWanted)() const, const Function& function)
{
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!isWanted || (unit->*isWanted)())
			function(*unit);
}

void Kill(AUnit& unit)
{
	unit.HurtUnit(KILL, AUnit::UnitHurtType(0), nullptr);
}

void CrashVehicles()
{
	const Toshi::TPCString balloon = TSystem::GetCStringPool()->Get("bllnride");
	ForEachUnit(nullptr,
	            [&balloon](AUnit& unit)
	            {
		            if (unit.IsVehicle())
			            Kill(unit);
		            else if (unit.GetTypeInfo()->GetTypeName() == balloon)
			            if (auto* component = static_cast<AVisBalloonComponent*>(
			                    static_cast<AVisibleUnit&>(unit).GetComponentExactly(AVisBalloonComponent::m_sClass)))
				            component->SetTimeUntilCrash(BALLOON_SECONDS);
	            });
}

void MakeAllSick()
{
	ForEachUnit(&AUnit::IsDinosaur,
	            [](AUnit& unit)
	            {
		            if (!unit.IsUnitDead())
			            unit.MakeSick(jpog::GetGameRandom().GetInt(1, DISEASES), 1.0f);
	            });
}

void StressCarnivores()
{
	ForEachUnit(&AUnit::IsDinosaur,
	            [](AUnit& unit)
	            {
		            auto& dinosaur = static_cast<AUnitDinosaur&>(unit);
		            if (!unit.IsUnitDead() && dinosaur.IsCarnivore())
			            dinosaur.MakeStressed();
	            });
}

void SendVisitorsHome()
{
	ForEachUnit(&AUnit::IsVisitor,
	            [](AUnit& unit)
	            {
		            if (!unit.GetCurrentlyInsideBuilding())
			            unit.UnitExitPark();
	            });
}

void SatisfyVisitors()
{
	ForEachUnit(&AUnit::IsVisitor,
	            [](AUnit& unit)
	            {
		            if (!unit.IsUnitDead())
			            static_cast<AVisitorInterface&>(unit).SetVisitorDrive(AVisitorInterface::DRIVE_SATISFACTION,
			                                                                  1.0f, AVisitorData::VisitorThoughts(0));
	            });
}

} // namespace

// clang-format off
const ACheatActivator::CheatCodeRef ACheatActivator::m_aAllCheats[CHEAT_COUNT] = {
	{"WeatherAlwaysSunny", {NEXT, NEXT, RIGHT, LEFT, UP, RIGHT}, 6, 0x147D},
	{"WeatherAlwaysRain", {NEXT, PREV, NEXT, DOWN, UP, DOWN}, 6, 0x147E},
	{"WeatherAlwaysHeat", {DOWN, NEXT, DOWN, NEXT, DOWN, NEXT}, 6, 0x147F},
	{"WeatherNoTornado", {PREV, NEXT, LEFT, RIGHT, PREV, NEXT}, 6, 0x1480},
	{"WeatherTornado", {LEFT, UP, RIGHT, DOWN, PREV, NEXT}, 6, 0x1481},
	{"GiveMoney", {UP, PREV, DOWN, PREV}, 4, 0x1482},
	{"GiveMoneyBig", {PREV, RIGHT, RIGHT, PREV, NEXT, DOWN}, 6, 0x1483},
	{"NoMoney", {PREV, NEXT, PREV, NEXT, DOWN, DOWN}, 6, 0x1484},
	{"ResearchAll", {DOWN, DOWN, DOWN, LEFT, RIGHT, PREV, DOWN, UP}, 8, 0x1485},
	{"DinosaurFullDNA", {NEXT, UP, NEXT, RIGHT, PREV, DOWN}, 6, 0x1486},
	{"DinosaurAllDie", {PREV, NEXT, DOWN, NEXT, PREV}, 5, 0x1487},
	{"DinosaurNoDisease", {UP, UP, NEXT, PREV, UP, UP}, 6, 0x1488},
	{"DinosaurAllDisease", {DOWN, UP, DOWN, LEFT, NEXT, NEXT, NEXT}, 7, 0x1489},
	{"DinosaurHalfDNA", {NEXT, UP, PREV, DOWN}, 4, 0x148A},
	{"DinosaurNoStress", {PREV, LEFT, UP, LEFT, UP, LEFT, PREV}, 7, 0x148B},
	{"DinosaurMaxStress", {PREV, PREV, PREV, LEFT, LEFT, LEFT}, 6, 0x148C},
	{"DinosaurSkeletonTexture", {NEXT, NEXT, NEXT, PREV, RIGHT}, 5, 0x148D},
	{"FenceLow", {DOWN, DOWN, LEFT, RIGHT, PREV, PREV, UP, UP}, 8, 0x148E},
	{"FenceHigh", {PREV, LEFT, LEFT, NEXT, NEXT, RIGHT}, 6, 0x148F},
	{"FenceNone", {UP, NEXT, DOWN, PREV, LEFT, LEFT}, 6, 0x1490},
	{"RoadNone", {RIGHT, RIGHT, NEXT, NEXT, PREV, DOWN}, 6, 0x1491},
	{"VisitorNoDieCost", {NEXT, LEFT, DOWN, DOWN, DOWN, DOWN}, 6, 0x1492},
	{"VisitorAllLeave", {PREV, NEXT, PREV, RIGHT, DOWN, NEXT}, 6, 0x1493},
	{"VisitorMaxSat", {NEXT, DOWN, PREV, UP, UP, UP}, 6, 0x1494},
	{"VisitorAllDie", {LEFT, RIGHT, LEFT, RIGHT, NEXT}, 5, 0x1495},
	{"ParkRatingUp1Star", {RIGHT, PREV, UP, PREV, PREV, DOWN}, 6, 0x1496},
	{"ParkRatingTo3Star", {PREV, NEXT, DOWN, DOWN, PREV, RIGHT}, 6, 0x1497},
	{"FossilMarketRefresh", {DOWN, PREV, NEXT, DOWN}, 4, 0x1498},
	{"FossilHuntUnlockAll", {LEFT, DOWN, RIGHT, UP, PREV, NEXT, PREV, NEXT}, 8, 0x1499},
	{"VehicleCrash", {NEXT, PREV, UP, DOWN, UP, DOWN}, 6, 0x149A},
	{"JeepGun", {PREV, NEXT, LEFT, DOWN, RIGHT, RIGHT}, 6, 0x149B},
	{"RangerReload", {PREV}, 0, 0x149C},
	{"Unlock Missions", {NEXT, RIGHT, RIGHT, RIGHT, RIGHT, NEXT}, 6, 0x149D},
};
// clang-format on

ACheatActivator::ACheatActivator()
    : m_pCommands(new AGUICommands::eSimJPCommandEnum[KEPT_COMMANDS]), m_iSize(KEPT_COMMANDS)
{
	ResetActiveCheats();
}

ACheatActivator::~ACheatActivator() = default;

// The codes

bool ACheatActivator::ProcessCheatCodeInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	if (event->GetEventType() != Toshi::TInputInterface::EVENT_BUTTON_DOWN)
		return false;
	AInputMap::Commands::Iterator position = map->FindInputMapping(event->GetDoodad());
	for (;;)
	{
		const AGUICommands::eSimJPCommandEnum command = map->GetNextInputMapping(event->GetDoodad(), position);
		if (command == AGUICommands::COMMAND_NOT_FOUND)
			return false;
		if (IsCodeCommand(command))
			return ProcessCheatCodeInput(command);
	}
}

bool ACheatActivator::ProcessCheatCodeInput(AGUICommands::eSimJPCommandEnum command)
{
	if (m_iCount < m_iSize)
	{
		m_pCommands[(m_iFirst + m_iCount) % m_iSize] = command;
		++m_iCount;
	}
	else
	{
		m_pCommands[m_iFirst] = command;
		m_iFirst = (m_iFirst + 1) % m_iSize;
	}
	for (int i = 0; i < CHEAT_COUNT; ++i)
	{
		if (IsMatchCheatCode(m_aAllCheats[i].m_aeCommands, m_aAllCheats[i].m_iLength))
		{
			TriggerCheatPopup(Cheats(i));
			return true;
		}
	}
	return false;
}

bool ACheatActivator::IsMatchCheatCode(const AGUICommands::eSimJPCommandEnum* const commands, int length)
{
	if (length <= 0)
		return false;
	for (int start = 0; start <= m_iCount - length; ++start)
	{
		int matching = 0;
		while (matching < length && commands[matching] == m_pCommands[(m_iFirst + start + matching) % m_iSize])
			++matching;
		if (matching == length)
			return true;
	}
	return false;
}

void ACheatActivator::ResetCheatCodeInput()
{
	m_iCount = 0;
	m_iFirst = 0;
}

// The menu

void ACheatActivator::FillCheatMenu(AGUIMenuItem* menu)
{
	Toshi::TLocale* locale = TSystem::GetLocale();
	for (const CheatCodeRef& cheat : m_aAllCheats)
		if (cheat.m_iLength > 0)
			menu->AddItem(locale->GetTemporary(Toshi::TWString(cheat.m_szName)), AGUIMenuItem::ITEM_COMMAND,
			              Toshi::TGUIWidget::STATE_VISIBLE | Toshi::TGUIWidget::STATE_ENABLED);
}

bool ACheatActivator::DoMenuCommand(const TLString& name)
{
	const Toshi::TCString text(name.GetLocalisedString());
	for (int i = 0; i < CHEAT_COUNT; ++i)
	{
		if (text.Compare(m_aAllCheats[i].m_szName, -1) == 0)
		{
			ActivateCheat(Cheats(i));
			return true;
		}
	}
	return false;
}

// What they do

void ACheatActivator::TriggerCheatPopup(Cheats cheat)
{
	m_ePopupCheat = cheat;
	Toshi::TLocale* locale = TSystem::GetLocale();
	auto* popup = new AMessagePopupState(locale->Get(TEXT_HEADING), locale->Get(m_aAllCheats[cheat].m_iText), true,
	                                     AGUICommands::COMMAND_OK, AGUICommands::COMMAND_NONE,
	                                     AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, POPUP_SECONDS);
	m_oPopupListener.Connect(&popup->GetResponseEmitter(), this, OnCheatPopupResponse, 0);
	ARootStateController::GetRootStateController()->GetCurrentGameState().TransferControl(popup);
}

bool ACheatActivator::OnCheatPopupResponse(ACheatActivator* activator, AMessagePopupState*,
                                           AMessagePopupState::ResponseEvent*)
{
	activator->ActivateCheat(activator->m_ePopupCheat);
	return true;
}

void ACheatActivator::ActivateCheat(Cheats cheat)
{
	switch (cheat)
	{
	case CHEAT_WEATHER_SUNNY:
		AParkManager::GetWeatherManager()->SetCheat(AWeatherManager::CHEAT_SUNNY);
		break;
	case CHEAT_WEATHER_RAIN:
		AParkManager::GetWeatherManager()->SetCheat(AWeatherManager::CHEAT_RAIN);
		break;
	case CHEAT_WEATHER_HEAT:
		AParkManager::GetWeatherManager()->SetCheat(AWeatherManager::CHEAT_HEAT);
		break;
	case CHEAT_WEATHER_NO_TORNADO:
		AParkManager::GetWeatherManager()->SetCheat(AWeatherManager::CHEAT_NO_TORNADO);
		break;
	case CHEAT_WEATHER_TORNADO:
		AParkManager::GetWeatherManager()->SetWeather(AWeatherManager::WEATHER_TORNADO);
		break;
	case CHEAT_MONEY:
		AParkManager::GetPlayerInfo()->CheatGiveMoney(MONEY);
		break;
	case CHEAT_MONEY_BIG:
		AParkManager::GetPlayerInfo()->CheatGiveMoney(MONEY_BIG);
		break;
	case CHEAT_NO_MONEY:
		AParkManager::GetPlayerInfo()->SetInitialMoney(0);
		break;
	case CHEAT_RESEARCH_ALL:
		AParkManager::GetResearchManager()->CheatGiveAllResearch();
		break;
	case CHEAT_DINOSAUR_FULL_DNA:
		AParkManager::GetDNAManager()->GetDinoList()->CheatGiveValidFullDNA();
		break;
	case CHEAT_DINOSAUR_HALF_DNA:
		AParkManager::GetDNAManager()->GetDinoList()->CheatGiveValidInitialDNA();
		break;
	case CHEAT_DINOSAUR_ALL_DIE:
		ForEachUnit(&AUnit::IsDinosaur, Kill);
		break;
	case CHEAT_DINOSAUR_ALL_DISEASE:
		MakeAllSick();
		break;
	case CHEAT_DINOSAUR_MAX_STRESS:
		StressCarnivores();
		break;
	case CHEAT_DINOSAUR_NO_DISEASE:
	case CHEAT_DINOSAUR_NO_STRESS:
	case CHEAT_DINOSAUR_SKELETON_TEXTURE:
		m_abActive[cheat] = true;
		break;
	case CHEAT_FENCE_LOW:
		AParkManager::GetWallManager()->SetAllSizes(AWallManager::WALLSIZE(0));
		break;
	case CHEAT_FENCE_HIGH:
		AParkManager::GetWallManager()->SetAllSizes(AWallManager::WALLSIZE(2));
		break;
	case CHEAT_FENCE_NONE:
		AParkManager::GetWallManager()->SafeDestroyAllPosts();
		break;
	case CHEAT_ROAD_NONE:
		AParkManager::GetRoadNetwork()->SafeDestroyRoads();
		break;
	case CHEAT_VISITOR_NO_DIE_COST:
		AParkManager::GetParkInfo()->ToggleCheatNoFatalityCost();
		break;
	case CHEAT_VISITOR_ALL_LEAVE:
		SendVisitorsHome();
		break;
	case CHEAT_VISITOR_MAX_SATISFACTION:
		SatisfyVisitors();
		break;
	case CHEAT_VISITOR_ALL_DIE:
		ForEachUnit(&AUnit::IsVisitor, Kill);
		break;
	case CHEAT_PARK_RATING_UP:
		AParkManager::GetParkInfo()->ForceModifyEsat(RATING_CHANGE);
		break;
	case CHEAT_PARK_RATING_THREE_STARS:
		AParkManager::GetParkInfo()->ForceSetEsat(RATING_THREE_STARS);
		break;
	case CHEAT_FOSSIL_MARKET_REFRESH:
		AParkManager::GetDNAManager()->UpdateFossilMarket(MARKET_ITEMS);
		break;
	case CHEAT_FOSSIL_HUNT_UNLOCK_ALL:
		AParkManager::GetFossilHuntManager()->ForceStatusOpen();
		break;
	case CHEAT_VEHICLE_CRASH:
		CrashVehicles();
		break;
	case CHEAT_JEEP_GUN:
		AMiniGameController::ToggleCheatVehicleShootMode();
		break;
	case CHEAT_UNLOCK_MISSIONS:
		AMissionController::GetInstance()->OpenAllMissions();
		break;
	default:
		break;
	}
}

void ACheatActivator::ResetActiveCheats()
{
	for (bool& isActive : m_abActive)
		isActive = false;
}

bool ACheatActivator::IsCheatActive(Cheats cheat)
{
	return m_abActive[cheat];
}
