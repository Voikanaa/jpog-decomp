// Scenarios for what only happens when a player goes on with something: visitors who arrive and go on rides, driving
// and shooting, fences that break, windows in which something is selected, sick dinosaurs. Each one checks that it
// really happened ("fail" in the log), as a feature that never starts can't crash.

#include "game/AAccessor.h"
#include "game/AActiveUnit.h"
#include "game/AApplication.h"
#include "game/AArtifactPlacementState.h"
#include "game/ABuildPlacementState.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ACheatActivator.h"
#include "game/ACreditsState.h"
#include "game/ADNAInventoryDialog.h"
#include "game/ADNAItem.h"
#include "game/ADNAManager.h"
#include "game/ADefaultState.h"
#include "game/ADemolishState.h"
#include "game/ADinoList.h"
#include "game/ADinoMoveState.h"
#include "game/ADiseaseManager.h"
#include "game/ADriveVehicleState.h"
#include "game/AFloraPlacementState.h"
#include "game/AFossilHuntDialog.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntGroundMap.h"
#include "game/AFossilHuntManager.h"
#include "game/AFossilHuntWorldMap.h"
#include "game/AFossilMarketDialog.h"
#include "game/AFrontEndOptionsState.h"
#include "game/AGUIMenuItem.h"
#include "game/AGUISystem.h"
#include "game/AGameController.h"
#include "game/AHeadOfficeDialogState.h"
#include "game/AHeadOfficeGameEventDialog.h"
#include "game/AInputHandler.h"
#include "game/AInputMap.h"
#include "game/ALoadSaveState.h"
#include "game/AMessagePopupState.h"
#include "game/AMiniGameController.h"
#include "game/AMissionController.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APhotoAlbum.h"
#include "game/APlayerInfo.h"
#include "game/AResearchDialog.h"
#include "game/AResearchManager.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ARootStateController.h"
#include "game/ARootTask.h"
#include "game/ASecurityCameraState.h"
#include "game/AStartMenuState.h"
#include "game/ASteer.h"
#include "game/ATurretComponent.h"
#include "game/ATurretControlState.h"
#include "game/AUnit.h"
#include "game/AUnitArtifact.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitHelicopterCommon.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AUnitProxy.h"
#include "game/AUnitStaff.h"
#include "game/AUnitVehicle.h"
#include "game/AVisBalloonComponent.h"
#include "game/AVisRideComponent.h"
#include "game/AVisSafariComponent.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorInterface.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "game/AWeatherManager.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/WallNodes.h"
#include "game/units/AUnitRangerHelicopter.h"
#include "pguicore/PGUIMenuDialog.h"
#include "play/PlayGame.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/renderd3d/TRenderD3DInterface.h"

#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

using Commands = AGUICommands;
using Toshi::TInputInterface;
using Toshi::TVector3;
using UnitProxy = Toshi::TManagedPtr<AUnitProxy>;

namespace jpog::test
{

struct CheatAccess
{
	static std::vector<Commands::eSimJPCommandEnum> GetCode(int cheat)
	{
		const auto& code = ACheatActivator::m_aAllCheats[cheat];
		return {code.m_aeCommands, code.m_aeCommands + std::max(code.m_iLength, 0)};
	}
};

} // namespace jpog::test

namespace jpog::play
{

namespace
{

constexpr auto HURT = static_cast<AUnit::UnitHurtType>(0);
constexpr int ARROW_KEYS = 0x20001; // the stick that the keyboard has
constexpr int MOUSE_MOVE = 0x3000B;
constexpr int KEY_UP = 0x20072;
constexpr int KEY_DOWN = 0x20077;
constexpr int ICONS = 4; // that the laboratory's queue shows

void Check(bool isRight, const std::string& what)
{
	Log(isRight ? "note" : "fail", (isRight ? "" : "never happened: ") + what);
}

std::vector<UnitProxy> FindUnits(const std::function<bool(AUnit&)>& isWanted)
{
	std::vector<UnitProxy> found;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!unit->IsDying() && isWanted(*unit))
			found.push_back(jpog::GetUnitProxy(*unit));
	return found;
}

void SendInput(const Toshi::TClass& deviceClass, int doodad, TInputInterface::EventType type, float x, float y)
{
	TInputInterface::InputEvent event(&FindDevice(deviceClass), doodad, type, x, y);
	AGUISystem::GetGUISystem()->NotifyInputEvent(&event, AInputMap::GetInputMap());
}

// Holds arrow keys down.
void Steer(float x, float y, float seconds)
{
	constexpr float PICTURES_PER_SECOND = 30.0f;
	for (int i = 0; i < static_cast<int>(seconds * PICTURES_PER_SECOND); ++i)
	{
		SendInput(Toshi::TInputDeviceKeyboard::m_sClass, ARROW_KEYS, TInputInterface::EVENT_AXIS_ABSOLUTE, x, y);
		Run(1);
	}
	SendInput(Toshi::TInputDeviceKeyboard::m_sClass, ARROW_KEYS, TInputInterface::EVENT_AXIS_ABSOLUTE, 0.0f, 0.0f);
	Run(1);
}

void MoveMouse(int x, int y)
{
	TInputInterface::InputEvent event(&FindDevice(Toshi::TInputDeviceMouse::m_sClass), MOUSE_MOVE,
	                                  TInputInterface::EVENT_AXIS_RELATIVE, x, y);
	AGUISystem::GetGUISystem()->NotifyInputEvent(&event, AInputMap::GetInputMap());
	Run(1);
}

// Clicks buttons and rows one after the other without closing the window: some buttons need a selected row.
void ClickAround(int clicks, const std::function<bool()>& isOpen)
{
	Toshi::TInputDevice& mouse = FindDevice(Toshi::TInputDeviceMouse::m_sClass);
	for (int i = 0; i < clicks && isOpen(); ++i)
	{
		std::vector<Spot> spots;
		CollectSpots(*AGUISystem::GetGUISystem()->GetScreen(), spots);
		if (spots.empty())
			return;
		const Spot& spot = spots[Random(static_cast<int>(spots.size()))];
		Log("click", spot.name + " " + std::to_string(spot.x) + " " + std::to_string(spot.y));
		PointAt(spot.x, spot.y);
		Press(mouse, Toshi::TInputDeviceMouse::BUTTON_1);
		Run(15);
	}
}

Toshi::TGUIWidget* FindVisible(Toshi::TGUIWidget& parent, const std::string& name)
{
	const auto& children = parent.GetChildren();
	for (Toshi::TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!child->IsVisible())
			continue;
		if (name == child->GetName()->GetString(0))
			return child;
		if (Toshi::TGUIWidget* found = FindVisible(*child, name))
			return found;
	}
	return nullptr;
}

// False if the player sees nothing of this name, or can't use it.
bool ClickOn(const std::string& name)
{
	Toshi::TGUIWidget* widget = FindVisible(*AGUISystem::GetGUISystem()->GetScreen(), name);
	if (widget == nullptr || !widget->IsEnabled())
		return false;
	int x = 0;
	int y = 0;
	widget->TransformWidgetToDevice(widget->GetWidth() / 2, widget->GetHeight() / 2, x, y);
	PointAt(x, y);
	Press(FindDevice(Toshi::TInputDeviceMouse::m_sClass), Toshi::TInputDeviceMouse::BUTTON_1);
	Run(10);
	return true;
}

// A park whose buildings are all connected by roads, as visitors need it.
void StartParkWithRoads()
{
	StartPark();
	Step("buildings and roads",
	     []
	     {
		     ARoadNetwork& roads = *AParkManager::GetRoadNetwork();
		     std::vector<const ARoadPoint*> points;
		     for (const char* type : {"welccntr", "viewplat", "kiosk", "toilet", "bllnride", "shop", "picnic", "fountn",
		                              "safari", "shelter", "welccntr", "rangerdp", "maintdep"})
		     {
			     const auto isType = [&](AUnit& unit) { return std::string(unit.GetTypeInfo()->GetName()) == type; };
			     const std::size_t before = FindUnits(isType).size();
			     for (int attempt = 0; attempt < 5 && FindUnits(isType).size() == before; ++attempt)
			     {
				     if (std::string(type) == "safari")
				     {
					     BuildSafariDepot();
					     continue;
				     }
				     FindPlace(); // leaves room for the road
				     GetState().TransferControl(new ABuildPlacementState(type));
				     RunSeconds(0.5f);
				     PlaceAt(FindPlace());
				     CloseAll();
			     }
			     const auto built = FindUnits(isType);
			     if (built.size() == before)
			     {
				     Log("note", std::string("no place for ") + type);
				     continue;
			     }
			     if (const ARoadPoint* point =
			             static_cast<AUnitBuilding*>(built.back()->GetUnit())->GetFirstRoadPoint())
				     points.push_back(point);
			     Run(5);
		     }
		     // A road can fail, for example if the way round something is too long.
		     const auto isConnected = [](const ARoadPoint& point)
		     { return point.GetRandomNonFullSegment(nullptr, false) != nullptr; };
		     for (std::size_t i = 1; i < points.size(); ++i)
			     for (std::size_t j = i; j > 0 && !(j < i && isConnected(*points[i])); --j)
				     roads.CreateRoad(points[j - 1]->GetPosition2D(), points[i]->GetPosition2D());
		     for (std::size_t j = points.size(); j > 1 && !isConnected(*points[0]); --j)
			     roads.CreateRoad(points[j - 1]->GetPosition2D(), points[0]->GetPosition2D());
		     const auto count =
		         std::ranges::count_if(points, [&](const ARoadPoint* point) { return isConnected(*point); });
		     Log("note", std::to_string(count) + " of " + std::to_string(points.size()) + " buildings at roads");
		     RunSeconds(5.0f);
		     CloseAll();
	     });
}

bool IsConnectedEntrance(AUnit& unit)
{
	if (std::string(unit.GetTypeInfo()->GetName()) != "welccntr")
		return false;
	const ARoadPoint* point = static_cast<AUnitBuilding&>(unit).GetFirstRoadPoint();
	return point != nullptr && point->GetRandomNonFullSegment(nullptr, false) != nullptr;
}

// Visitors come by helicopter, use the buildings and rides, and leave.
// Visitors who stand in front of the building.
void BringVisitors(AUnit& building)
{
	const ARoadPoint* point = static_cast<AUnitBuilding&>(building).GetFirstRoadPoint();
	for (int i = 0; point != nullptr && i < 15; ++i)
	{
		TVector3 place = point->GetPosition2D().GetVector3XZ();
		jpog::PutOnGround(place);
		AVisitorInterface::SpawnNewVisitor(500, -1)->SetPosition(place);
	}
}

void PlayVisitors()
{
	StartParkWithRoads();
	AParkInfo& park = *AParkManager::GetParkInfo();
	Step("ways of the rides",
	     []
	     {
		     for (const auto& [type, build] :
		          {std::pair("safari", BuildSafariWay), std::pair("bllnride", BuildBalloonWay)})
			     if (AUnit* ride = FindUnit(type))
				     build(static_cast<AVisibleUnit&>(*ride));
			     else
				     Log("fail", std::string("no ") + type);
	     });
	Step("benches and bins",
	     []
	     {
		     constexpr int CELL = 8;
		     constexpr int END = 1600;
		     const ARoadNetwork& roads = *AParkManager::GetRoadNetwork();
		     std::vector<ARoadPoint*> points;
		     for (int x = CELL / 2; x < END; x += CELL)
			     for (int z = CELL / 2; z < END; z += CELL)
				     if (ARoadPoint* point = roads.GetRoadPoint(x, z); point != nullptr && point->GetAddonIndex() == -1)
					     points.push_back(point);
		     const auto count = [&]
		     { return std::ranges::count_if(points, [](ARoadPoint* point) { return point->GetAddonIndex() != -1; }); };
		     for (const char* type : {"bench", "bin"})
		     {
			     const auto before = count();
			     for (int i = 0; i < 10 && !points.empty(); ++i)
			     {
				     Check(ChooseInMenus(type), type);
				     RunSeconds(0.5f);
				     TVector3 place =
				         points[static_cast<std::size_t>(Random(static_cast<int>(points.size())))]->GetPosition3D();
				     place.y = jpog::GetGroundHeight(place.x, place.z);
				     Send(Commands::COMMAND_FACING_ROTATE);
				     PlaceAt(place);
				     CloseAll();
			     }
			     Check(count() > before, std::to_string(count() - before) + " placed");
		     }
	     });
	Step("open the park",
	     []
	     {
		     Check(!FindUnits(IsConnectedEntrance).empty(), "an entrance with a road");
		     for (const char* species : {"brach", "tricera", "para", "galli"})
			     CreateUnit(species);
		     AParkManager::GetParkManager()->SetParkState(AParkManager::PARK_OPEN);
		     RunSeconds(5.0f);
	     });
	Step("visitors arrive",
	     [&]
	     {
		     int most = 0;
		     bool hasHelicopter = false;
		     for (int i = 0; i < 90; ++i)
		     {
			     RunSeconds(10.0f);
			     most = std::max(most, park.GetVisitorPopulation());
			     hasHelicopter |= FindUnit("viscopt") != nullptr;
			     if (i % 10 == 0)
				     Log("note", GetStateName() + ", park " +
				                     std::to_string(AParkManager::GetParkManager()->GetParkState()) + ", next " +
				                     std::to_string(park.GetNextArrivalTime()) + " at " +
				                     std::to_string(AParkManager::GetParkTime()->GetOpenParkTime()) + ", dinosaurs " +
				                     std::to_string(AParkManager::GetDNAManager()->GetDinoList()->GetDinoPop()));
		     }
		     Check(hasHelicopter, "a helicopter with visitors");
		     Check(most > 0, std::to_string(most) + " visitors");
	     });
	Step("visitors on rides",
	     []
	     {
		     // What the rides show, and people who stand in front of them.
		     for (const char* type : {"bllnride", "safari"})
		     {
			     AUnit* ride = FindUnit(type);
			     if (ride == nullptr)
				     continue;
			     const TVector3 middle = GetPosition(*ride);
			     for (const auto& [species, x] : {std::pair("brach", 60.0f), std::pair("tricera", -60.0f)})
			     {
				     TVector3 place(middle.x + x, 0.0f, middle.z);
				     jpog::PutOnGround(place);
				     CreateUnit(species)->SetPosition(place);
			     }
			     BringVisitors(*ride);
		     }
		     std::map<std::string, int> most;
		     for (int i = 0; i < 90; ++i)
		     {
			     RunSeconds(10.0f);
			     for (const char* type : {"bllnride", "safari"})
				     for (const UnitProxy& ride :
				          FindUnits([&](AUnit& unit) { return std::string(unit.GetTypeInfo()->GetName()) == type; }))
				     {
					     auto* component = static_cast<AVisRideComponent*>(
					         static_cast<AVisibleUnit*>(ride->GetUnit())->GetComponent(AVisRideComponent::m_sClass));
					     most[type] = std::max(most[type], component->GetVisitorsInRideCount());
				     }
		     }
		     for (const auto& [type, count] : most)
			     Check(count > 0, type + ": " + std::to_string(count) + " visitors on it");
	     });
	Step("rides with visitors break down",
	     []
	     {
		     for (const char* type : {"bllnride", "safari"})
		     {
			     AUnit* ride = FindUnit(type);
			     if (ride == nullptr)
				     continue;
			     auto& building = static_cast<AVisibleUnit&>(*ride);
			     auto* visitors = static_cast<AVisRideComponent*>(building.GetComponent(AVisRideComponent::m_sClass));
			     BringVisitors(*ride);
			     bool isHit = false;
			     for (int i = 0; i < 100 && !isHit; ++i)
			     {
				     RunSeconds(5.0f);
				     if (visitors->GetVisitorsInRideCount() == 0)
					     continue;
				     if (std::string(type) == "bllnride")
				     {
					     // It only falls in bad weather, and doesn't start then.
					     AWeatherManager& weather = *AParkManager::GetWeatherManager();
					     weather.SetWeather(AWeatherManager::WEATHER_HEAVY_RAIN);
					     Run(1);
					     isHit = static_cast<AVisBalloonComponent*>(visitors)->StartCrash(true);
					     weather.SetWeather(static_cast<AWeatherManager::WEATHERTYPE>(0));
				     }
				     else if (AUnit* jeep = FindUnit("jeep"); jeep != nullptr && jeep->IsSelectable()) // it drives
				     {
					     isHit = true;
					     for (int hit = 0; hit < 20 && !jeep->IsUnitDead(); ++hit)
						     jeep->HurtUnit(20.0f, HURT, nullptr);
				     }
			     }
			     Check(isHit, std::string("an accident with visitors: ") + type);
			     RunSeconds(90.0f);
			     // Buys another one, as the button of its window does.
			     CloseAll();
			     AParkManager::GetPlayerInfo()->CheatGiveMoney(100'000);
			     AAccessorCollection fields;
			     building.FillAccessorCollection(fields);
			     const Toshi::TPCString button = Toshi::TSystem::GetCStringPool()->Get(
			         std::string(type) == "safari" ? "PurchaseJeep" : "PurchaseBalloon");
			     bool isEnabled = false;
			     bool canIncrease = false;
			     fields.AccessCanModify(button, isEnabled, canIncrease);
			     Check(isEnabled, std::string("another one can be bought: ") + type);
			     if (isEnabled)
			     {
				     fields.AccessModify(button, PPropertyValue(1));
				     Run(10);
				     Check(GetState().IsA(AMessagePopupState::m_sClass), "the question before buying");
				     Send(Commands::COMMAND_YES);
			     }
			     CloseAll();
			     RunSeconds(30.0f);
		     }
	     });
	Step("windows above each other",
	     []
	     {
		     // The window of the entrance can open above any other.
		     for (const char* type : {"safari", "bllnride", "viewplat", "kiosk"})
		     {
			     AUnit* lower = FindUnit(type);
			     AUnit* upper = FindUnit("welccntr");
			     if (lower == nullptr || upper == nullptr)
				     continue;
			     GetState().TransferControl(new AUnitInfoState(jpog::GetUnitProxy(*lower)));
			     RunSeconds(1.0f);
			     GetState().TransferControl(new AUnitInfoState(jpog::GetUnitProxy(*upper)));
			     RunSeconds(1.0f);
			     Send(Commands::COMMAND_CANCEL);
			     RunSeconds(1.0f);
			     CloseAll();
		     }
	     });
	Step("a dinosaur gets out",
	     []
	     {
		     for (const char* species : {"trex", "raptor", "dilopho"})
			     if (AUnit* dinosaur = CreateUnit(species))
				     if (const auto visitors = FindUnits([](AUnit& unit) { return unit.IsVisitor(); });
				         !visitors.empty())
					     dinosaur->SetPosition(GetPosition(*visitors.front()->GetUnit()) +
					                           TVector3(12.0f, 0.0f, 12.0f));
		     RunSeconds(60.0f);
		     AParkManager::GetParkManager()->ToggleParkEmergencyMode();
		     RunSeconds(120.0f);
		     AParkManager::GetParkManager()->ToggleParkEmergencyMode();
		     RunSeconds(60.0f);
	     });
	for (const int weather : {1, 2, 3, 4})
		Step("weather " + std::to_string(weather),
		     [&]
		     {
			     AParkManager::GetWeatherManager()->SetWeather(static_cast<AWeatherManager::WEATHERTYPE>(weather));
			     RunSeconds(60.0f);
		     });
	Step("save and load with visitors",
	     []
	     {
		     CloseAll();
		     Save("visitors", false);
		     RunSeconds(2.0f);
		     Load("visitors", true);
		     RunSeconds(60.0f);
	     });
	Step("close the park",
	     []
	     {
		     AParkManager::GetParkManager()->ToggleParkOpenClosed();
		     RunSeconds(240.0f);
	     });
}

// The dinosaur in front of the weapon or the camera.
AUnit* PlaceTarget(const char* species, AUnit& vehicle, float distance)
{
	AUnit* target = FindUnit(species);
	if (target == nullptr)
		target = CreateUnit(species);
	const ACamera& camera = *ACameraManager::GetCameraManager()->GetActiveCamera();
	TVector3 direction = camera.GetFocalPoint() - camera.GetPosition();
	direction.y = 0.0f;
	direction.Normalise();
	const TVector3 from = GetPosition(vehicle);
	TVector3 place(from.x + direction.x * distance, 0.0f, from.z + direction.z * distance);
	place.y = jpog::GetGroundHeight(place.x, place.z);
	target->SetPosition(place);
	Run(2);
	return target;
}

// Shots all over the picture, so that some hit.
void Shoot(AUnit& vehicle, const char* species)
{
	constexpr int ROWS = 5;
	constexpr int SHOTS = 7;
	for (int row = 0; row < ROWS; ++row)
	{
		AUnit* target = PlaceTarget(species, vehicle, 15.0f);
		const UnitProxy proxy = jpog::GetUnitProxy(*target);
		Send(Commands::COMMAND_CLOSEST_TARGET_SELECTION);
		Send(row % 2 == 0 ? Commands::COMMAND_ZOOM_IN : Commands::COMMAND_ZOOM_OUT);
		for (int shot = 0; shot < SHOTS; ++shot)
		{
			MoveMouse(row % 2 == 0 ? 8 : -8, 0);
			Send(Commands::COMMAND_SHOOT);
			RunSeconds(1.5f);
		}
		MoveMouse(0, row < 3 ? 12 : -30);
		Steer(0.3f, 0.0f, 0.2f);
	}
}

void PlayDriving()
{
	StartFullPark();
	const auto startGame = [](const char* type, int game) -> AUnit*
	{
		AUnit* unit = FindUnit(type);
		if (unit == nullptr)
		{
			Log("fail", std::string("no ") + type);
			return nullptr;
		}
		LookAt(GetPosition(*unit));
		GetState().TransferControl(jpog::CreateMiniGameState(unit, game, true));
		RunSeconds(3.0f);
		// The ranger's helicopter takes no commands before it is in the air.
		if (game == AMiniGameController::MINI_GAME_RANGER_ATTACK)
		{
			Send(Commands::COMMAND_TAKE_OFF);
			static_cast<AUnitHelicopterCommon*>(unit)->SetFuelTankSize(-1.0f); // never empty, as in missions
			RunSeconds(5.0f);
			Check(static_cast<AUnitHelicopterCommon*>(unit)->UserHasControl(), "the player flies the helicopter");
		}
		return unit;
	};
	Step("drive the safari's jeep",
	     [&]
	     {
		     AUnit* jeep = startGame("jeep", AMiniGameController::MINI_GAME_SAFARI);
		     if (jeep == nullptr)
			     return;
		     const TVector3 start = GetPosition(*jeep);
		     float way = 0.0f;
		     for (int i = 0; i < 20; ++i)
		     {
			     Steer(0.0f, -1.0f, 2.0f);
			     Steer(i % 3 == 0 ? 1.0f : -1.0f, -1.0f, 1.0f);
			     Steer(0.0f, 1.0f, 0.7f);
			     way = std::max(way, (GetPosition(*jeep) - start).Magnitude());
		     }
		     Check(way > 1.0f, "driven " + std::to_string(way));
		     Send(Commands::COMMAND_BEEP_HORN);
		     RunSeconds(5.0f);
		     Send(Commands::COMMAND_RGR_MODE_RESCUE_VISITOR);
		     RunSeconds(3.0f);
	     });
	Step("leave the jeep", CloseAll);
	Step("run over animals",
	     [&]
	     {
		     AUnit* jeep = startGame("jeep", AMiniGameController::MINI_GAME_SAFARI);
		     if (jeep == nullptr)
			     return;
		     int hits = 0;
		     for (const char* type : {"homalo", "homalo", "homalo", "trex", "visitor", "visitor"})
		     {
			     jeep->SetPosition(FindPlace());
			     Run(2);
			     AUnit* unit = FindUnit(type);
			     if (unit == nullptr)
				     unit = CreateUnit(type);
			     const UnitProxy target = jpog::GetUnitProxy(*unit);
			     const float health = target->GetUnit()->GetVar(AActiveUnit::VAR_HEALTH);
			     bool isHit = false;
			     // Just in front of the moving car, or it runs away.
			     for (int i = 0; i < 12 && !isHit; ++i)
			     {
				     const TVector3 start = GetPosition(*jeep);
				     Steer(0.0f, -1.0f, 0.5f);
				     TVector3 direction = GetPosition(*jeep) - start;
				     direction.y = 0.0f;
				     const float way = direction.Magnitude();
				     if (target->GetUnit() == nullptr || way < 0.1f)
					     break;
				     TVector3 ahead = GetPosition(*jeep) + direction * (5.0f / way);
				     ahead.y = jpog::GetGroundHeight(ahead.x, ahead.z);
				     target->GetUnit()->SetPosition(ahead);
				     Steer(0.0f, -1.0f, 0.5f);
				     isHit =
				         target->GetUnit() == nullptr || target->GetUnit()->GetVar(AActiveUnit::VAR_HEALTH) < health;
			     }
			     hits += isHit;
			     Log("note", std::string(type) + (isHit ? " hit" : " not hit"));
		     }
		     Check(hits > 0, "the jeep runs over something");
	     });
	Step("leave the jeep again", CloseAll);
	Step("photos from the jeep",
	     [&]
	     {
		     AUnit* jeep = startGame("jeep", AMiniGameController::MINI_GAME_SAFARI);
		     if (jeep == nullptr)
			     return;
		     Send(Commands::COMMAND_TAKE_PHOTO);
		     RunSeconds(1.0f);
		     for (const char* species : {"brach", "trex", "galli"})
		     {
			     PlaceTarget(species, *jeep, 25.0f);
			     for (const int y : {0, 5, -10})
			     {
				     MoveMouse(3, y);
				     Steer(0.2f, 0.1f, 0.2f);
				     Send(Commands::COMMAND_ZOOM_TOGGLE);
				     Send(Commands::COMMAND_TAKE_PHOTO);
				     RunSeconds(8.0f);
			     }
		     }
		     Check(AParkManager::GetPhotoAlbum()->PhotoCount() > 0,
		           std::to_string(AParkManager::GetPhotoAlbum()->PhotoCount()) + " photos");
	     });
	Step("leave the camera", CloseAll);
	Step("the album with photos",
	     []
	     {
		     for (int i = 0; i < 4; ++i)
		     {
			     OpenDialog(*Toshi::TClass::Find("APhotoAlbumDialog", nullptr));
			     ClickAround(12, [] { return GetState().IsA(AModalDialogState::m_sClass); });
			     CloseAll();
		     }
		     OpenDialog(*Toshi::TClass::Find("APhotoAlbumDialog", nullptr));
		     Check(ClickOn("ResetButton"), "the album's button to remove all photos");
		     Check(AParkManager::GetPhotoAlbum()->PhotoCount() == 0, "the album is empty");
		     CloseAll();
	     });
	Step("shoot from the jeep",
	     [&]
	     {
		     AParkManager::GetParkManager()->SetParkState(AParkManager::PARK_OPEN);
		     AParkManager::GetParkManager()->ToggleParkEmergencyMode();
		     if (AUnit* jeep = startGame("jeep", AMiniGameController::MINI_GAME_SAFARI))
		     {
			     Send(Commands::COMMAND_SHOOT);
			     Shoot(*jeep, "trex");
		     }
	     });
	Step("leave the gun", CloseAll);
	Step("the jeep burns",
	     []
	     {
		     AUnit* jeep = FindUnit("jeep");
		     if (jeep == nullptr)
			     return Log("note", "no jeep");
		     LookAt(GetPosition(*jeep));
		     for (int i = 0; i < 10 && !jeep->IsDying(); ++i)
			     jeep->HurtUnit(20.0f, HURT, nullptr);
		     RunSeconds(60.0f);
	     });
	const std::pair<const char*, Commands::eSimJPCommandEnum> MODES[] = {
	    {"sedate", Commands::COMMAND_RGR_MODE_SEDATE},
	    {"retire", Commands::COMMAND_RGR_MODE_RETIRE},
	    {"vaccinate", Commands::COMMAND_RGR_MODE_VACCINATE},
	    {"heal", Commands::COMMAND_RGR_MODE_HEAL}};
	for (const auto& [name, mode] : MODES)
		Step(std::string("ranger: ") + name,
		     [&]
		     {
			     AUnit* helicopter = startGame("rgrcopt", AMiniGameController::MINI_GAME_RANGER_ATTACK);
			     if (helicopter == nullptr)
				     return;
			     Steer(0.0f, -1.0f, 3.0f);
			     Send(Commands::COMMAND_SHOOT_MODE);
			     RunSeconds(2.0f);
			     Send(mode);
			     RunSeconds(2.0f);
			     if (std::string(name) == "vaccinate" || std::string(name) == "heal")
				     for (const UnitProxy& unit : FindUnits([](AUnit& other) { return other.IsDinosaur(); }))
				     {
					     unit->GetUnit()->MakeSick(DISEASE_TICKS, 1.0f);
					     unit->GetUnit()->HurtUnit(1.0f, HURT, nullptr);
				     }
			     AUnitManager::GetUnitManager()->GetDiseaseManager()->FoundDisease(DISEASE_TICKS);
			     Shoot(*helicopter, "trex");
			     Send(Commands::COMMAND_RGR_MODE_NEXT);
			     Send(Commands::COMMAND_RGR_MODE_PREV);
			     Send(Commands::COMMAND_FLY_MODE);
			     RunSeconds(2.0f);
			     CloseAll();
		     });
	Step("ranger: muster, lures and rescue",
	     [&]
	     {
		     AUnit* helicopter = startGame("rgrcopt", AMiniGameController::MINI_GAME_RANGER_ATTACK);
		     if (helicopter == nullptr)
			     return;
		     Steer(1.0f, -1.0f, 3.0f);
		     // Lures and visitors need land, and the helicopter soon leaves the island.
		     const auto flyOverLand = [&]
		     {
			     constexpr float HEIGHT = 8.0f;
			     constexpr int TRIES = 400;
			     TVector3 place = FindPlace();
			     for (int i = 0; i < TRIES && !AArtifactPlacementState::IsPositionValid({place.x, place.z}); ++i)
				     place = FindPlace();
			     place.y -= HEIGHT;
			     helicopter->SetPosition(place);
			     RunSeconds(1.0f);
		     };
		     flyOverLand();
		     Send(Commands::COMMAND_UTIL_MODE);
		     RunSeconds(2.0f);
		     Send(Commands::COMMAND_RGR_MODE_MUSTER);
		     for (int i = 0; i < 5; ++i)
		     {
			     PlaceTarget("galli", *helicopter, 20.0f);
			     Send(Commands::COMMAND_USE_MUSTER_AVOID_BEACON);
			     RunSeconds(4.0f);
		     }
		     for (const auto& [mode, drop] :
		          {std::pair(Commands::COMMAND_RGR_MODE_DINO_LURE_HERB, Commands::COMMAND_DROP_HERBIVORE_LURE),
		           std::pair(Commands::COMMAND_RGR_MODE_DINO_LURE_CARN, Commands::COMMAND_DROP_CARNIVORE_LURE)})
			     for (int i = 0; i < 4; ++i)
			     {
				     flyOverLand();
				     Send(mode);
				     Run(10);
				     Send(drop);
				     RunSeconds(5.0f);
				     Send(Commands::COMMAND_UTIL_MODE);
			     }
		     std::string names;
		     for (const UnitProxy& unit : FindUnits([](AUnit& other) { return other.IsA(AUnitArtifact::m_sClass); }))
			     names += std::string(" ") + unit->GetUnit()->GetTypeInfo()->GetName();
		     Check(!names.empty(), "lures are dropped:" + names);
		     int rescued = 0;
		     for (int i = 0; i < 4; ++i)
		     {
			     flyOverLand();
			     // The player aims at the ground in front of the helicopter.
			     const TVector3 position = GetPosition(*helicopter);
			     const TVector3 facing = helicopter->GetSteer().GetFacingDir();
			     for (int j = -4; j < 12; ++j)
			     {
				     const float distance = static_cast<float>(j) * 2.5f;
				     Toshi::TVector2 place(position.x + facing.x * distance, position.z + facing.z * distance);
				     static_cast<AVisitorInterface*>(CreateUnit("visitor"))->MoveVisitorToTerrain(place, false);
			     }
			     Send(Commands::COMMAND_UTIL_MODE);
			     Send(Commands::COMMAND_RGR_MODE_RESCUE_VISITOR);
			     RunSeconds(3.0f); // until the camera looks down
			     Send(Commands::COMMAND_RESCUE_VISITOR);
			     RunSeconds(15.0f);
			     rescued =
			         std::max(rescued, static_cast<jpog::AUnitRangerHelicopter*>(helicopter)->GetPassengerCount());
		     }
		     Check(rescued > 0, std::to_string(rescued) + " visitors rescued");
		     Send(Commands::COMMAND_FLY_MODE);
		     RunSeconds(1.0f);
		     Send(Commands::COMMAND_LAND);
		     RunSeconds(30.0f);
	     });
	Step("leave the helicopter", CloseAll);
	Step("photos from the balloon",
	     [&]
	     {
		     AUnit* balloon = startGame("balloon", AMiniGameController::MINI_GAME_BALLOON);
		     if (balloon == nullptr)
			     return;
		     for (int i = 0; i < 6; ++i)
		     {
			     PlaceTarget("brach", *balloon, 30.0f);
			     MoveMouse(5, 10);
			     Send(Commands::COMMAND_TAKE_PHOTO);
			     RunSeconds(6.0f);
		     }
	     });
	Step("leave the balloon", CloseAll);
	Step("turret",
	     []
	     {
		     AUnit* turret = FindUnit("turret");
		     if (turret == nullptr)
			     return Log("fail", "no turret");
		     LookAt(GetPosition(*turret));
		     ATurretComponent& gun = *static_cast<ATurretComponent*>(
		         static_cast<AVisibleUnit*>(turret)->GetComponent(ATurretComponent::m_sClass));
		     GetState().TransferControl(new AUnitInfoState(jpog::GetUnitProxy(*turret)));
		     RunSeconds(1.0f);
		     gun.ControlTurret(PPropertyValue(1)); // the button in the turret's window
		     Check(GetState().IsA(ATurretControlState::m_sClass), "the player controls the turret");
		     RunSeconds(3.0f);
		     Steer(1.0f, 0.0f, 2.0f);
		     Steer(0.0f, 1.0f, 1.0f);
		     Shoot(*turret, "trex");
		     // The gun takes only the mouse or a key, no command.
		     const float bullets = gun.GetBulletsLeft();
		     for (int i = 0; i < 20; ++i)
		     {
			     Press(FindDevice(Toshi::TInputDeviceMouse::m_sClass), Toshi::TInputDeviceMouse::BUTTON_1);
			     RunSeconds(1.0f);
		     }
		     Check(gun.GetBulletsLeft() < bullets, std::to_string(bullets - gun.GetBulletsLeft()) + " shots");
		     CloseAll();
	     });
	Step("security camera",
	     []
	     {
		     AUnit* camera = FindUnit("scamera");
		     if (camera == nullptr)
			     return Log("fail", "no camera");
		     LookAt(GetPosition(*camera));
		     GetState().TransferControl(new ASecurityCameraState(camera));
		     RunSeconds(3.0f);
		     for (int i = 0; i < 20; ++i)
			     MoveMouse(6, i % 2 == 0 ? 4 : -4);
		     Steer(1.0f, 0.5f, 2.0f);
		     CloseAll();
	     });
}

// Fences that the player repairs and upgrades, and that break.
void PlayFences()
{
	StartPark();
	AWallManager& walls = *AParkManager::GetWallManager();
	std::vector<TVector3> places;
	const auto findWall = [&]() -> AUnit*
	{
		constexpr int RADIUS = 48;
		if (places.empty())
			return nullptr;
		const TVector3& place = places[static_cast<std::size_t>(Random(static_cast<int>(places.size())))];
		AWallUnitNode* wall = walls.GetClosestWall(place, RADIUS, false, false);
		return wall != nullptr ? wall->GetWallUnit() : nullptr;
	};
	for (const auto size : {AWallManager::WALLSIZE_SMALL, AWallManager::WALLSIZE_MEDIUM, AWallManager::WALLSIZE_LARGE})
		Step("fence " + std::to_string(size),
		     [&]
		     {
			     const TVector3 place = FindPlace();
			     const auto corner = [&](float x, float z)
			     {
				     const TVector3 moved(place.x + x, 0.0f, place.z + z);
				     return TVector3(moved.x, jpog::GetGroundHeight(moved.x, moved.z), moved.z);
			     };
			     const TVector3 corners[] = {corner(0.0f, 0.0f), corner(32.0f, 0.0f), corner(32.0f, 32.0f),
			                                 corner(0.0f, 32.0f)};
			     for (int i = 0; i < 4; ++i)
				     walls.CreateWall(size, corners[i], corners[(i + 1) % 4], 1.0f);
			     places.push_back(corners[0]);
			     LookAt(place);
			     RunSeconds(3.0f);
			     Check(walls.GetWallCount() > 0, std::to_string(walls.GetWallCount()) + " sections");
			     AUnit* dinosaur = CreateUnit("trex");
			     dinosaur->SetPosition(corner(16.0f, 16.0f));
			     RunSeconds(20.0f);
		     });
	Step("vents in fences",
	     [&]
	     {
		     const auto isVent = [](AUnit& unit) { return std::string(unit.GetTypeInfo()->GetName()) == "vent"; };
		     for (std::size_t i = 0; i < places.size(); ++i)
			     for (const float x : {16.0f, 12.0f, 20.0f, 8.0f, 24.0f})
			     {
				     const std::size_t count = FindUnits(isVent).size();
				     Check(ChooseInMenus("vent"), "vent");
				     RunSeconds(0.5f);
				     if (i % 2 == 0)
					     Send(Commands::COMMAND_FACING_ROTATE);
				     PlaceAt(TVector3(places[i].x + x, places[i].y, places[i].z));
				     CloseAll();
				     if (FindUnits(isVent).size() > count)
					     break;
			     }
		     const auto vents = FindUnits(isVent);
		     Check(!vents.empty(), std::to_string(vents.size()) + " vents");
		     // The fence next to a vent, as the vent itself has no such order; the largest has none either.
		     for (std::size_t i = 0; i < 2; ++i)
		     {
			     AWallUnitNode* node = walls.GetClosestWall(places[i], 48, false, false);
			     AUnit* wall = node != nullptr ? node->GetWallUnit() : nullptr;
			     const AUnitOrder* order =
			         wall != nullptr && wall->GetOrders() != nullptr
			             ? wall->GetOrders()->FindOrder(Toshi::TSystem::GetCStringPool()->Get("Order_Upgrade"), nullptr)
			             : nullptr;
			     if (order == nullptr || !order->is_allowed(wall))
			     {
				     Log("fail", "no order to upgrade");
				     continue;
			     }
			     order->execute(wall);
			     RunSeconds(1.0f);
			     Send(Commands::COMMAND_YES);
			     RunSeconds(10.0f);
			     CloseAll();
		     }
	     });
	for (int i = 0; i < 12; ++i)
		Step("orders " + std::to_string(i),
		     [&]
		     {
			     AUnit* wall = findWall();
			     if (wall == nullptr)
				     return Log("fail", "no fence");
			     AWallUnitNode* node = walls.GetWall(wall);
			     if (i % 4 != 0 && node != nullptr)
				     node->SetHealth(node->GetHealth() * 0.5f);
			     const UnitProxy hurt = jpog::GetUnitProxy(*wall);
			     RunSeconds(3.0f);
			     wall = hurt->GetUnit() != nullptr ? hurt->GetUnit() : findWall();
			     if (wall == nullptr)
				     return Log("note", "no fence any more");
			     const UnitProxy proxy = jpog::GetUnitProxy(*wall);
			     for (const char* name : {"Order_TestFence", "Order_Maintenance", "Order_Upgrade"})
			     {
				     AUnit* unit = proxy->GetUnit();
				     if (unit == nullptr || unit->GetOrders() == nullptr)
					     break;
				     const AUnitOrder* order =
				         unit->GetOrders()->FindOrder(Toshi::TSystem::GetCStringPool()->Get(name), nullptr);
				     if (order == nullptr || !order->is_allowed(unit))
					     continue;
				     Log("order", name);
				     order->execute(unit);
				     RunSeconds(1.0f);
				     Send(i % 4 == 3 ? Commands::COMMAND_NO : Commands::COMMAND_YES);
				     Send(Commands::COMMAND_OK);
				     RunSeconds(3.0f);
				     CloseAll();
			     }
		     });
	Step("fences break",
	     [&]
	     {
		     for (int i = 0; i < 6; ++i)
		     {
			     AUnit* wall = findWall();
			     if (wall == nullptr)
				     break;
			     if (i % 2 == 0)
				     walls.BreakWall(*wall, FindUnit("trex"));
			     else
				     wall->HurtUnit(1000.0f, HURT, FindUnit("trex"));
			     RunSeconds(10.0f);
		     }
	     });
	for (const auto size : {AWallManager::WALLSIZE_LARGE, AWallManager::WALLSIZE_SMALL, AWallManager::WALLSIZE_MEDIUM})
		Step("all sizes " + std::to_string(size),
		     [&]
		     {
			     walls.SetAllSizes(size);
			     RunSeconds(5.0f);
		     });
}

// Goes on in each window instead of opening it again after each click.
void PlayWindows()
{
	constexpr int CLICKS = 80;
	StartFullPark();
	const auto isInPark = []
	{ return jpog::HasGameController() && GetState().GetClass().IsExactly(ADefaultState::m_sClass); };
	Step("windows need fossils and mail",
	     []
	     {
		     CreateSmallPark();
		     Save("window1", false);
		     Save("window2", false);
	     });
	for (const Toshi::TClass* dialog : GetParkDialogs())
		for (int round = 0; round < 2; ++round)
			Step(std::string(dialog->GetName()) + " " + std::to_string(round),
			     [&]
			     {
				     OpenDialog(*dialog);
				     ClickAround(CLICKS, [&] { return jpog::HasGameController() && !isInPark(); });
				     if (!jpog::HasGameController())
					     StartPark();
				     else
					     CloseAll();
			     });
	for (const unsigned int mode : {ALoadSaveState::MODE_SAVE, ALoadSaveState::MODE_LOAD})
		for (int round = 0; round < 4; ++round)
			Step((mode == ALoadSaveState::MODE_SAVE ? "save " : "load ") + std::to_string(round),
			     [&]
			     {
				     GetState().TransferControl(ALoadSaveState::CreateState(mode | ALoadSaveState::MODE_IN_PARK));
				     RunSeconds(1.0f);
				     ClickAround(CLICKS / 4, [&] { return jpog::HasGameController() && !isInPark(); });
				     RunSeconds(5.0f);
				     if (!jpog::HasGameController())
					     StartPark();
				     else
					     CloseAll();
			     });
}

// Every key of the keyboard and the mouse with everything that it can be held in, and the cheats as the player enters
// them.
void PlayKeys()
{
	StartPark();
	Step("a small park", CreateSmallPark);
	Toshi::TInputDevice& keyboard = FindDevice(Toshi::TInputDeviceKeyboard::m_sClass);
	Toshi::TInputDevice& mouse = FindDevice(Toshi::TInputDeviceMouse::m_sClass);
	const auto hold = [](Toshi::TInputDevice& device, int doodad, int pictures)
	{
		for (int i = 0; i <= pictures; ++i)
		{
			const auto type = i == 0          ? TInputInterface::EVENT_BUTTON_DOWN
			                  : i == pictures ? TInputInterface::EVENT_BUTTON_UP
			                                  : TInputInterface::EVENT_BUTTON_REPEAT;
			TInputInterface::InputEvent event(&device, doodad, type);
			AGUISystem::GetGUISystem()->NotifyInputEvent(&event, AInputMap::GetInputMap());
			Run(1);
		}
	};
	constexpr int NUM_KEYS = 0x70;
	for (int key = 0; key < NUM_KEYS; ++key)
		Step("key " + std::to_string(key),
		     [&]
		     {
			     hold(keyboard, Toshi::TInputDeviceKeyboard::KEY_ESCAPE + key, 20);
			     if (!jpog::HasGameController())
				     StartPark();
			     CloseAll();
		     });
	Step("mouse in the park",
	     [&]
	     {
		     for (int button = 0; button < 10; ++button)
		     {
			     hold(mouse, Toshi::TInputDeviceMouse::BUTTON_1 + button, 10);
			     for (int i = 0; i < 10; ++i)
				     MoveMouse(7 * (i % 3 - 1), 5 * (i % 2));
		     }
		     for (const auto& [x, y] :
		          {std::pair(1.0f, 0.0f), std::pair(-1.0f, 0.0f), std::pair(0.0f, 1.0f), std::pair(0.0f, -1.0f)})
			     Steer(x, y, 2.0f);
		     CloseAll();
	     });
	for (int cheat = 0; cheat < ACheatActivator::CHEAT_COUNT; ++cheat)
		Step("code " + std::to_string(cheat),
		     [&]
		     {
			     ACheatActivator& cheats = *g_oTheApp.GetRootTask()->GetGameController()->GetCheatActivator();
			     cheats.ResetCheatCodeInput();
			     const auto code = jpog::test::CheatAccess::GetCode(cheat);
			     for (const auto command : code)
				     cheats.ProcessCheatCodeInput(command);
			     if (!code.empty())
				     Check(GetState().IsA(AMessagePopupState::m_sClass), "the cheat's message");
			     RunSeconds(1.0f);
			     Send(Commands::COMMAND_OK);
			     RunSeconds(5.0f);
			     CloseAll();
		     });
}

// Diseases, vaccines and what the rangers do.
void PlayHealth()
{
	StartFullPark();
	const auto dinosaurs = [] { return FindUnits([](AUnit& unit) { return unit.IsDinosaur(); }); };
	ADiseaseManager& diseases = *AUnitManager::GetUnitManager()->GetDiseaseManager();
	for (int disease = 1; disease < DISEASE_COUNT; ++disease)
		Step("disease " + std::to_string(disease),
		     [&]
		     {
			     // A vaccine also cures, so that they can get the next one.
			     for (const UnitProxy& unit : dinosaurs())
				     static_cast<AUnitDinosaur*>(unit->GetUnit())->Vaccinate(static_cast<unsigned int>(disease - 1));
			     int count = 0;
			     for (const UnitProxy& unit : dinosaurs())
				     count += unit->GetUnit()->MakeSick(static_cast<unsigned int>(disease), 1.0f);
			     Log("note", std::to_string(count) + " sick");
			     RunSeconds(40.0f);
			     diseases.FoundDisease(static_cast<DISEASE_TYPES>(disease));
			     RunSeconds(5.0f);
		     });
	std::map<std::string, UnitProxy> species;
	for (const UnitProxy& unit : dinosaurs())
		species.try_emplace(unit->GetUnit()->GetTypeInfo()->GetName(), unit);
	for (const auto& [name, proxy] : species)
		Step("orders for " + name,
		     [&]
		     {
			     for (const int type :
			          {AUnitOrder::TYPE_ORDERS, AUnitOrder::TYPE_COMMAND, AUnitOrder::TYPE_COMMAND_4,
			           AUnitOrder::TYPE_COMMAND_LAST, AUnitOrder::TYPE_DIALOG_2, AUnitOrder::TYPE_DIALOG_3})
			     {
				     std::vector<const AUnitOrder*> orders;
				     if (!proxy->GetUnit() || proxy->GetUnit()->IsDying())
					     return;
				     const AUnitOrder* order = nullptr;
				     while ((order = proxy->GetUnit()->GetOrders()->FindOrder(static_cast<AUnitOrder::Type>(type),
				                                                              order)) != nullptr)
					     orders.push_back(order);
				     for (const AUnitOrder* next : orders)
				     {
					     AUnit* unit = proxy->GetUnit();
					     if (!unit || unit->IsDying() || !next->is_allowed(unit))
						     continue;
					     Log("order", next->GetName()->GetString(0));
					     next->execute(unit);
					     RunSeconds(1.0f);
					     ClickAround(8, [] { return !GetState().GetClass().IsExactly(ADefaultState::m_sClass); });
					     CloseAll();
				     }
			     }
		     });
	Step("the rangers work", [] { RunSeconds(300.0f); });
}

Toshi::TGUIWidget* FindVisible(Toshi::TGUIWidget& parent, const Toshi::TClass& widgetClass)
{
	const auto& children = parent.GetChildren();
	for (Toshi::TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!child->IsVisible())
			continue;
		if (child->IsA(widgetClass))
			return child;
		if (Toshi::TGUIWidget* found = FindVisible(*child, widgetClass))
			return found;
	}
	return nullptr;
}

// False if the map isn't open.
bool PointAtRegion(const Toshi::TClass& mapClass, const AFossilHuntRegion& region)
{
	Toshi::TGUIWidget* map = FindVisible(*AGUISystem::GetGUISystem()->GetScreen(), mapClass);
	if (map == nullptr)
		return false;
	int x = 0;
	int y = 0;
	map->TransformWidgetToDevice(static_cast<int>(region.GetPosition().x), static_cast<int>(region.GetPosition().y), x,
	                             y);
	PointAt(x, y);
	return true;
}

// Opens the menu of the place under the pointer and takes its last entry, such as "Unlock"; the one before shows the
// dinopedia.
void UseRegion()
{
	Toshi::TInputDevice& mouse = FindDevice(Toshi::TInputDeviceMouse::m_sClass);
	Press(mouse, Toshi::TInputDeviceMouse::BUTTON_1);
	Run(5);
	Toshi::TGUIWidget* menu = FindVisible(*AGUISystem::GetGUISystem()->GetScreen(), PGUIMenuDialog::m_sClass);
	if (menu == nullptr)
		return;
	std::vector<Spot> entries;
	CollectSpots(*menu, entries);
	if (entries.empty())
		return;
	PointAt(entries.back().x, entries.back().y);
	Press(mouse, Toshi::TInputDeviceMouse::BUTTON_1);
	Run(10);
}

// Chooses in the lists of the laboratories. A new park, as one that has everything has empty lists.
void PlayLabs()
{
	StartEmptyPark();
	AFossilHuntManager& hunt = *AParkManager::GetFossilHuntManager();
	for (int i = 0; AFossilHuntGround* ground = hunt.GetHuntingGroundForIndex(i); ++i)
		if (!ground->IsUnlocked())
			ground->UnlockGround();
	ADNAManager& dna = *AParkManager::GetDNAManager();
	const auto clickAndConfirm = [](const Toshi::TClass& dialog, int clicks)
	{
		const auto isInDialog = [] { return !GetState().GetClass().IsExactly(ADefaultState::m_sClass); };
		OpenDialog(dialog);
		for (int i = 0; i < clicks && isInDialog(); ++i)
		{
			ClickAround(1, isInDialog);
			Press(FindDevice(Toshi::TInputDeviceKeyboard::m_sClass), Toshi::TInputDeviceKeyboard::KEY_RETURN);
			Run(10);
			if (GetState().IsA(AMessagePopupState::m_sClass))
			{
				Send(i % 4 == 3 ? Commands::COMMAND_NO : Commands::COMMAND_YES);
				Send(Commands::COMMAND_OK);
				Run(10);
			}
			if (!isInDialog())
				OpenDialog(dialog);
		}
		CloseAll();
	};
	for (int round = 0; round < 3; ++round)
	{
		Step("market " + std::to_string(round),
		     [&]
		     {
			     AParkManager::GetPlayerInfo()->CheatGiveMoney(1'000'000);
			     dna.UpdateFossilMarket(6);
			     clickAndConfirm(AFossilMarketDialog::m_sClass, 40);
			     Log("note", std::to_string(dna.GetItemsStored().Count()) + " fossils stored, " +
			                     std::to_string(dna.GetMarketItems().Count()) + " in the market");
		     });
		Step("inventory " + std::to_string(round),
		     [&]
		     {
			     while (dna.GetMarketItems().Count() > 0 && !dna.IsStorageFull())
				     if (!dna.Purchase(dna.GetMarketItems().Begin()))
					     break;
			     clickAndConfirm(ADNAInventoryDialog::m_sClass, 60);
		     });
		Step("research " + std::to_string(round), [&] { clickAndConfirm(AResearchDialog::m_sClass, 60); });
	}
	AResearchManager& research = *AParkManager::GetResearchManager();
	for (const Toshi::TClass* dialog :
	     {&AFossilMarketDialog::m_sClass, &ADNAInventoryDialog::m_sClass, &AResearchDialog::m_sClass})
		Step(std::string("work ends in ") + dialog->GetName(),
		     [&]
		     {
			     if (research.GetAvailableItems().Count() > 0)
				     research.StartResearch(research.GetAvailableItems().Begin());
			     while (dna.GetItemsStored().Count() > 0 && !dna.IsQueueFull())
				     dna.Sequence(dna.GetItemsStored().Begin());
			     OpenDialog(*dialog);
			     for (int i = 0; i < 20; ++i)
			     {
				     RunSeconds(10.0f);
				     if (i % 5 == 0)
					     dna.UpdateFossilMarket(6);
				     if (AResearchItem* item = research.GetCurrentResearch(); item != nullptr && i == 10)
					     research.GiveItem(item, true);
			     }
			     CloseAll();
		     });
}

// Plants, then removes buildings and fences.
void PlayDemolish()
{
	StartFullPark();
	Toshi::TInputDevice& mouse = FindDevice(Toshi::TInputDeviceMouse::m_sClass);
	Toshi::TInputDevice& keyboard = FindDevice(Toshi::TInputDeviceKeyboard::m_sClass);
	constexpr int KEY_LBRACKET = 0x2001E; // the size, as in controls.ini
	constexpr int KEY_RBRACKET = 0x2001F;
	for (const bool isPaleo : {false, true})
		Step(isPaleo ? "plant old trees" : "plant trees",
		     [&]
		     {
			     AFloraPlacementState::ResetPlacedFlag();
			     GetState().TransferControl(new AFloraPlacementState(isPaleo));
			     RunSeconds(1.0f);
			     for (int i = 0; i < 6; ++i)
			     {
				     PlaceAt(FindPlace());
				     Press(mouse, Toshi::TInputDeviceMouse::BUTTON_1);
				     Press(keyboard, i % 3 == 2 ? KEY_LBRACKET : KEY_RBRACKET);
				     Run(30);
			     }
			     Check(AFloraPlacementState::TreesPlaced(), "trees are planted");
			     RunSeconds(2.0f);
			     CloseAll();
		     });
	AWallManager& walls = *AParkManager::GetWallManager();
	for (int i = 0; i < 24; ++i)
		Step("demolish " + std::to_string(i),
		     [&]
		     {
			     const auto units = FindUnits(
			         [&](AUnit& unit) { return i % 2 == 0 ? unit.IsBuilding() : walls.GetWall(&unit) != nullptr; });
			     if (units.empty())
				     return Log("note", "nothing left");
			     const TVector3 place = GetPosition(*units[Random(static_cast<int>(units.size()))]->GetUnit());
			     constexpr unsigned int EVERYTHING = 0xF;
			     GetState().TransferControl(new ADemolishState(EVERYTHING, true));
			     PlaceAt(place); // points there
			     Press(mouse, Toshi::TInputDeviceMouse::BUTTON_1);
			     Run(10);
			     Send(i % 6 == 5 ? Commands::COMMAND_NO : Commands::COMMAND_YES);
			     RunSeconds(2.0f);
			     CloseAll();
		     });
}

// Messages, questions and what is hard to reach otherwise. The last step leaves the park.
void PlayMessages()
{
	StartFullPark();
	const auto isOpen = [] { return !GetState().GetClass().IsExactly(ADefaultState::m_sClass); };
	const auto order = [](AUnit& unit, const char* name)
	{
		const AUnitOrder* found = nullptr;
		for (const int type : {AUnitOrder::TYPE_ORDERS, AUnitOrder::TYPE_COMMAND, AUnitOrder::TYPE_DIALOG_2})
			while ((found = unit.GetOrders()->FindOrder(static_cast<AUnitOrder::Type>(type), found)) != nullptr)
				if (std::string(found->GetName()->GetString(0)) == name && found->is_allowed(&unit))
					return found->execute(&unit);
		Log("fail", std::string("not allowed: ") + name);
		return false;
	};
	for (int event = AHeadOfficeGameEventDialog::EVENT_VISITOR_DIED; event < AHeadOfficeGameEventDialog::EVENT_NONE;
	     ++event)
	{
		if (event == AHeadOfficeGameEventDialog::EVENT_MONEY_GAME_OVER)
			continue; // the player can only leave, as the last step does
		Step("head office " + std::to_string(event),
		     [&]
		     {
			     for (int round = 0; round < 3; ++round)
			     {
				     jpog::FadeInHeadOfficeEvent(event);
				     RunSeconds(4.0f);
				     for (int i = 0; i < 10 && isOpen(); ++i)
				     {
					     ClickAround(1, isOpen);
					     if (GetState().IsA(AMessagePopupState::m_sClass))
						     Send(Commands::COMMAND_NO);
				     }
				     CloseAll();
			     }
		     });
	}
	std::vector<const Toshi::TClass*> dialogs = GetParkDialogs();
	std::erase_if(dialogs, [](const Toshi::TClass* dialog)
	              { return !std::string(dialog->GetName()).starts_with("ADinopedia"); });
	for (const Toshi::TClass* dialog : dialogs)
		Step(std::string("pages of ") + dialog->GetName(),
		     [&]
		     {
			     OpenDialog(*dialog);
			     for (const auto command :
			          {Commands::COMMAND_DOWN, Commands::COMMAND_DOWN, Commands::COMMAND_UP,
			           Commands::COMMAND_NEXT_SELECTION, Commands::COMMAND_PREV_SELECTION, Commands::COMMAND_RIGHT,
			           Commands::COMMAND_LEFT, Commands::COMMAND_NEXT_PAGE})
			     {
				     Send(command);
				     Run(10);
			     }
			     CloseAll();
		     });
	Step("orders in a storm",
	     [&]
	     {
		     AUnit* dinosaur = FindUnit("brach");
		     if (dinosaur == nullptr)
			     dinosaur = CreateUnit("brach");
		     AParkManager::GetWeatherManager()->SetWeather(AWeatherManager::WEATHER_TORNADO);
		     RunSeconds(5.0f);
		     for (const char* name : {"Order_Retire", "Order_Vaccinate", "Order_Subdue"})
		     {
			     order(*dinosaur, name);
			     Run(20);
			     for (int i = 0; i < 3 && GetState().IsA(AMessagePopupState::m_sClass); ++i)
			     {
				     Send(Commands::COMMAND_YES);
				     Send(Commands::COMMAND_OK);
				     Run(20);
			     }
			     Send(Commands::COMMAND_VACCINATE_SPECIES);
			     Run(20);
			     CloseAll();
		     }
		     RunSeconds(60.0f);
	     });
	Step("carry a dinosaur",
	     [&]
	     {
		     AParkManager::GetWeatherManager()->SetWeather(static_cast<AWeatherManager::WEATHERTYPE>(0));
		     AUnit* dinosaur = CreateUnit("galli");
		     RunSeconds(2.0f);
		     const TVector3 start = GetPosition(*dinosaur);
		     for (int i = 0; i < 50 && !dinosaur->IsUnitDead(); ++i)
			     dinosaur->HurtUnit(100.0f, HURT, nullptr);
		     RunSeconds(8.0f);
		     order(*dinosaur, "Order_Move");
		     Check(GetState().IsA(ADinoMoveState::m_sClass), "a helicopter comes");
		     RunSeconds(25.0f);
		     for (int i = 0; i < 10 && GetState().IsA(ADinoMoveState::m_sClass); ++i)
		     {
			     PlaceAt(FindPlace());
			     RunSeconds(20.0f);
		     }
		     Check((GetPosition(*dinosaur) - start).Magnitude() > 1.0f, "the dinosaur is somewhere else");
		     CloseAll();
	     });
	Step("the jeep breaks down",
	     []
	     {
		     if (AUnit* jeep = FindUnit("jeep"))
			     static_cast<AUnitVehicle*>(jeep)->BreakDown();
		     RunSeconds(60.0f);
	     });
	Step("leave the park",
	     [&]
	     {
		     jpog::FadeInHeadOfficeEvent(AHeadOfficeGameEventDialog::EVENT_MONEY_GAME_OVER);
		     RunSeconds(4.0f);
		     for (int i = 0; i < 60 && jpog::HasGameController() && isOpen(); ++i)
		     {
			     ClickAround(1, isOpen);
			     if (GetState().IsA(AMessagePopupState::m_sClass))
				     Send(Commands::COMMAND_YES);
			     Run(20);
		     }
		     RunSeconds(10.0f);
		     Log("note", GetStateName());
	     });
}

// Unlocks dig sites in the window, buys teams and lets them dig.
void PlayDigSites()
{
	StartEmptyPark();
	AFossilHuntManager& hunt = *AParkManager::GetFossilHuntManager();
	const auto count = [&](const std::function<int(AFossilHuntGround&)>& get)
	{
		int sum = 0;
		for (int i = 0; AFossilHuntGround* ground = hunt.GetHuntingGroundForIndex(i); ++i)
			sum += get(*ground);
		return sum;
	};
	const auto countUnlocked = [&]
	{ return count([](const AFossilHuntGround& ground) { return ground.IsUnlocked() ? 1 : 0; }); };
	for (const bool isOpen : {false, true})
		Step(isOpen ? "unlock in an open park" : "unlock in a closed park",
		     [&]
		     {
			     AParkManager::GetPlayerInfo()->CheatGiveMoney(50'000'000);
			     if (isOpen)
			     {
				     AParkManager::GetParkManager()->SetParkState(AParkManager::PARK_OPEN);
				     hunt.ForceStatusOpen(); // as a better rating of the park does it
			     }
			     const int before = countUnlocked();
			     OpenDialog(AFossilHuntDialog::m_sClass);
			     UnlockGroundsByClicks();
			     CloseAll();
			     const int after = countUnlocked();
			     Log("note", std::to_string(before) + " -> " + std::to_string(after) + " dig sites");
			     if (isOpen)
				     Check(after > before, "a dig site is unlocked");
		     });
	Step("teams",
	     [&]
	     {
		     const int before = hunt.GetMaxTeams();
		     OpenDialog(AFossilHuntDialog::m_sClass);
		     for (int i = 0; i < 3; ++i)
		     {
			     Send(Commands::COMMAND_FSL_HUNT_BUY_TEAM);
			     Run(10);
			     Send(i == 1 ? Commands::COMMAND_NO : Commands::COMMAND_YES);
			     Run(10);
		     }
		     Check(hunt.GetMaxTeams() > before, "a team is bought");
		     for (int i = 0; AFossilHuntGround* ground = hunt.GetHuntingGroundForIndex(i); ++i)
		     {
			     if (!ground->IsUnlocked() || !PointAtRegion(AFossilHuntWorldMap::m_sClass, *ground))
				     continue;
			     UseRegion();
			     Toshi::TNodeList<AFossilHuntRegion>& sites = ground->GetDigSites();
			     for (AFossilHuntRegion* site = sites.Begin(); site != sites.End(); site = site->Next())
			     {
				     if (!PointAtRegion(AFossilHuntGroundMap::m_sClass, *site))
					     continue;
				     UseRegion();
				     UseRegion();
				     Send(Commands::COMMAND_FSL_HUNT_REMOVE_TEAM); // takes one back
				     Run(10);
			     }
			     Send(Commands::COMMAND_FSL_HUNT_ZOOM_OUT);
			     Run(10);
		     }
		     CloseAll();
		     Check(count([](const AFossilHuntGround& ground) { return ground.GetTotalAllocatedTeams(); }) > 0,
		           "a team digs");
		     RunSeconds(120.0f);
		     Log("note", std::to_string(AParkManager::GetDNAManager()->GetItemsStored().Count()) + " fossils");
	     });
}

} // namespace

void UnlockGroundsByClicks()
{
	AFossilHuntManager& hunt = *AParkManager::GetFossilHuntManager();
	for (int i = 0; AFossilHuntGround* ground = hunt.GetHuntingGroundForIndex(i); ++i)
	{
		if (ground->IsUnlocked() || !PointAtRegion(AFossilHuntWorldMap::m_sClass, *ground))
			continue;
		UseRegion();
		if (GetState().IsA(AMessagePopupState::m_sClass))
		{
			Send(Commands::COMMAND_YES);
			Run(10);
			if (GetState().IsA(AMessagePopupState::m_sClass)) // it only says that it isn't possible
				Send(Commands::COMMAND_OK);
			Run(10);
		}
		// Unlocking enters the ground.
		if (FindVisible(*AGUISystem::GetGUISystem()->GetScreen(), AFossilHuntGroundMap::m_sClass) != nullptr)
		{
			Send(Commands::COMMAND_FSL_HUNT_ZOOM_OUT);
			Run(10);
		}
	}
}

// The park's own menu, which Escape opens.
class StartMenuPlayer : public AStartMenuState
{
public:
	void Choose(const char* command)
	{
		AGUIMenuItem* item = AGUISystem::GetGUISystem()
		                         ->GetMenu(AGUISystem::MENU_START)
		                         ->FindChildItem(Toshi::TSystem::GetCStringPool()->Get(command), true);
		Check(item != nullptr, command);
		if (item != nullptr)
			DoMenuCommand(item);
	}
};

// What the player answers and decides in the park, and the game's window in the background.
void PlayChoices()
{
	StartEmptyPark();
	AFossilHuntManager& hunt = *AParkManager::GetFossilHuntManager();
	for (int i = 0; AFossilHuntGround* ground = hunt.GetHuntingGroundForIndex(i); ++i)
		ground->UnlockGround();
	AParkManager::GetPlayerInfo()->CheatGiveMoney(1'000'000);
	Step("vaccines without research",
	     []
	     {
		     CreateUnit("rangerdp");
		     AUnit* dinosaur = CreateUnit("trex");
		     if (dinosaur == nullptr)
			     return Log("fail", "no dinosaur");
		     RunSeconds(5.0f);
		     const AUnitOrder* order = nullptr;
		     do
			     order = dinosaur->GetOrders()->FindOrder(AUnitOrder::TYPE_ORDERS, order);
		     while (order != nullptr && order->GetName()->GetString(0) != std::string("Order_Vaccinate"));
		     if (order == nullptr || !order->is_allowed(dinosaur))
			     return Log("fail", "no order to vaccinate");
		     order->execute(dinosaur);
		     RunSeconds(1.0f);
		     Check(GetState().IsA(AMessagePopupState::m_sClass), "the message that there are no vaccines");
		     Send(Commands::COMMAND_GOTO_RESEARCH);
		     RunSeconds(1.0f);
		     Check(FindVisible(*AGUISystem::GetGUISystem()->GetScreen(), "AResearchDialog") != nullptr,
		           "the message leads to the research");
		     CloseAll();
	     });
	Step("the laboratory's queue",
	     []
	     {
		     ADNAManager& dna = *AParkManager::GetDNAManager();
		     dna.UpdateFossilMarket(6);
		     while (dna.GetMarketItems().Count() > 0 && !dna.IsStorageFull())
			     if (!dna.Purchase(dna.GetMarketItems().Begin()))
				     break;
		     for (ADNAItem* item = dna.GetItemsStored().Begin();
		          item != dna.GetItemsStored().End() && dna.GetItemsQueued().Count() < 4;)
		     {
			     ADNAItem* next = item->Next();
			     if (item->IsFossilOrAmber())
				     dna.Sequence(item);
			     item = next;
		     }
		     const int count = dna.GetItemsQueued().Count();
		     Check(count > 2, std::to_string(count) + " fossils wait");
		     OpenDialog(ADNAInventoryDialog::m_sClass);
		     const auto choose = [](const std::string& icon, std::size_t entry)
		     {
			     Check(ClickOn(icon), "click on " + icon);
			     Toshi::TGUIWidget* menu =
			         FindVisible(*AGUISystem::GetGUISystem()->GetScreen(), PGUIMenuDialog::m_sClass);
			     if (menu == nullptr)
				     return Log("fail", "no menu of " + icon);
			     std::vector<Spot> entries;
			     CollectSpots(*menu, entries);
			     if (entry >= entries.size())
				     return Log("fail", "no entry in the menu of " + icon);
			     PointAt(entries[entry].x, entries[entry].y);
			     Press(FindDevice(Toshi::TInputDeviceMouse::m_sClass), Toshi::TInputDeviceMouse::BUTTON_1);
			     Run(10);
		     };
		     // The icons count from the end of the queue.
		     const auto iconOf = [](int place) { return "QueueIcon" + std::to_string(ICONS - place); };
		     const ADNAItem* second = dna.GetItemsQueued().Begin()->Next();
		     choose(iconOf(1), 1);
		     Check(dna.GetItemsQueued().Begin() == second, "the second fossil is now the first");
		     choose(iconOf(0), 0);
		     Check(dna.GetItemsQueued().Count() == count - 1, "a fossil leaves the queue");
		     CloseAll();
	     });
	GiveEverything();
	Step("emergency",
	     []
	     {
		     AParkManager& park = *AParkManager::GetParkManager();
		     park.SetParkState(AParkManager::PARK_OPEN);
		     const std::pair<const char*, Commands::eSimJPCommandEnum> ANSWERS[] = {
		         {"EmergencyOn", Commands::COMMAND_NO},
		         {"EmergencyOn", Commands::COMMAND_YES},
		         {"EmergencyOff", Commands::COMMAND_YES}};
		     for (const auto& [command, answer] : ANSWERS)
		     {
			     const auto before = park.GetParkState();
			     Check(ChooseInMenus(command), command);
			     RunSeconds(1.0f);
			     Send(answer);
			     RunSeconds(5.0f);
			     Check((park.GetParkState() != before) == (answer == Commands::COMMAND_YES), "the answer counts");
			     CloseAll();
		     }
	     });
	Step("the window in the background",
	     []
	     {
		     CreateSmallPark();
		     // Both wait already: the game does nothing between them.
		     for (int i = 0; i < 3; ++i)
		     {
			     for (const WPARAM isActive : {FALSE, TRUE})
				     PostMessageA(static_cast<HWND>(jpog::GetGameWindow()), WM_ACTIVATEAPP, isActive, 0);
			     RunSeconds(3.0f);
			     Check(
			         !static_cast<Toshi::TRenderD3DInterface*>(Toshi::TRenderInterface::GetInterface())->IsDeviceLost(),
			         "the graphics come back");
			     OpenDialog(AResearchDialog::m_sClass);
			     CloseAll();
		     }
	     });
	Step("leave the park",
	     []
	     {
		     for (const auto answer : {Commands::COMMAND_NO, Commands::COMMAND_YES})
		     {
			     GetState().TransferControl(new AHeadOfficeDialogState("AHeadOfficePerformanceDialog"));
			     RunSeconds(1.0f);
			     Send(Commands::COMMAND_LEAVE);
			     RunSeconds(1.0f);
			     Check(GetState().IsA(AMessagePopupState::m_sClass), "the question");
			     Send(answer);
			     RunSeconds(2.0f);
			     Check(jpog::HasGameController() == (answer == Commands::COMMAND_NO), "the answer counts");
			     if (jpog::HasGameController())
				     CloseAll();
		     }
	     });
	StartEmptyPark();
	Step("the park's menu",
	     []
	     {
		     const auto choose = [](const char* command)
		     {
			     auto* menu = new StartMenuPlayer;
			     GetState().TransferControl(menu);
			     RunSeconds(1.0f);
			     menu->Choose(command);
			     RunSeconds(1.0f);
		     };
		     for (const char* command : {"SaveGame", "Options"})
		     {
			     choose(command);
			     Log("note", GetStateName());
			     CloseAll();
		     }
		     const std::pair<const char*, Commands::eSimJPCommandEnum> ANSWERS[] = {
		         {"LoadGame", Commands::COMMAND_NO},
		         {"LoadGame", Commands::COMMAND_YES},
		         {"LeavePark", Commands::COMMAND_NO},
		         {"LeavePark", Commands::COMMAND_YES}};
		     for (const auto& [command, answer] : ANSWERS)
		     {
			     choose(command);
			     Check(GetState().IsA(AMessagePopupState::m_sClass), "the question");
			     Send(answer);
			     RunSeconds(2.0f);
			     Log("note", GetStateName());
			     if (jpog::HasGameController())
				     CloseAll();
		     }
		     Check(!jpog::HasGameController(), "the park ends");
	     });
}

// The main menu, with all missions open, until the game ends.
void PlayMainMenu()
{
	Toshi::TInputDevice& keyboard = FindDevice(Toshi::TInputDeviceKeyboard::m_sClass);
	const auto press = [&]
	{
		Press(keyboard, Toshi::TInputDeviceKeyboard::KEY_RETURN);
		RunSeconds(2.0f);
	};
	// The movie in front of a window ends with any key.
	const auto open = [&](const char* button, const char* state)
	{
		LeaveForMenu();
		Check(ClickOn(button), button);
		RunSeconds(1.0f);
		if (GetStateName() == "AMoviePlayingState")
			press();
		Check(GetStateName() == state, std::string(button) + " opens " + GetStateName());
	};
	Step("nobody plays",
	     [&]
	     {
		     for (int i = 0; i < 150 && GetStateName() == "AFrontEndMainMenuState"; ++i)
			     RunSeconds(1.0f);
		     Check(GetStateName() == "AFrontEndSplashState", "the intro begins again");
		     RunSeconds(3.0f);
		     press();
		     Check(GetStateName() == "AFrontEndMainMenuState", "a key ends the intro");
	     });
	AMissionController& missions = *AMissionController::GetInstance();
	for (int mission = 0; mission < missions.GetNumMissions(); ++mission)
		missions.SetMissionOpen(mission);
	Step("site b", [&] { open("SiteB", "AFrontEndNewGameState"); });
	for (const char* button : {"Missions", "Exercises"})
		Step(button,
		     [&]
		     {
			     open(button, "AFrontEndScenarioState");
			     for (int i = 0; i < 25; ++i)
			     {
				     Steer(0.0f, i < 15 ? 1.0f : -1.0f, 0.1f);
				     Press(keyboard, i < 15 ? KEY_DOWN : KEY_UP);
				     Run(5);
			     }
		     });
	Step("credits",
	     [&]
	     {
		     LeaveForMenu();
		     GetState().TransferControl(new ACreditsState("FrontEndCredits1"));
		     RunSeconds(5.0f);
		     press();
		     Press(keyboard, Toshi::TInputDeviceKeyboard::KEY_ESCAPE);
		     RunSeconds(1.0f);
	     });
	Step("quit",
	     [&]
	     {
		     open("Quit", "AMessagePopupState");
		     Send(Commands::COMMAND_NO);
		     RunSeconds(1.0f);
		     Check(GetStateName() == "AFrontEndMainMenuState", "the game goes on");
		     Check(ClickOn("Quit"), "the button again");
		     RunSeconds(1.0f);
		     Send(Commands::COMMAND_YES);
		     // The rest of the program: one more picture, then it deletes everything.
		     Check(g_oTheApp.Execute(), "the game ends");
		     g_oTheApp.Destroy();
	     });
	Log("finish", "done");
	std::exit(0); // also deletes the global objects, as the end of the program does
}

bool PlayFeature(const std::string& scenario)
{
	const std::pair<const char*, void (*)()> SCENARIOS[] = {
	    {"visitors", PlayVisitors}, {"driving", PlayDriving},   {"fences", PlayFences},   {"windows", PlayWindows},
	    {"keys", PlayKeys},         {"health", PlayHealth},     {"labs", PlayLabs},       {"demolish", PlayDemolish},
	    {"messages", PlayMessages}, {"digsites", PlayDigSites}, {"choices", PlayChoices}, {"mainmenu", PlayMainMenu}};
	const auto* found = std::ranges::find(SCENARIOS, scenario, &std::pair<const char*, void (*)()>::first);
	if (found == std::end(SCENARIOS))
		return false;
	found->second();
	return true;
}

} // namespace jpog::play
