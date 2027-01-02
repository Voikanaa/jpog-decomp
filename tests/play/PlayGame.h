#pragma once

#include "game/AGUICommands.h"
#include "toshi/kernel/math/TVector3.h"

#include <functional>
#include <string>
#include <vector>

class ARootState;
class AUnit;
class AVisibleUnit;
namespace Toshi
{
class TClass;
class TGUIWidget;
class TInputDevice;
} // namespace Toshi

// What the scenarios of play_game.exe share (PlayGame.cpp).
namespace jpog::play
{

void Log(const char* what, const std::string& text);
[[noreturn]] void Finish(const char* result);
int Random(int count); // from 0 to count - 1

// The game's pictures, and a part of a scenario that can be skipped when it crashed before.
void Run(int pictures);
void RunSeconds(float seconds);
void Step(const std::string& name, const std::function<void()>& action);

ARootState& GetState();
std::string GetStateName();
void CloseAll(); // back to the park
void Send(AGUICommands::eSimJPCommandEnum command);

// The player's mouse and keyboard.
struct Spot // that the player can click
{
	std::string name;
	int x;
	int y;
};
Toshi::TInputDevice& FindDevice(const Toshi::TClass& deviceClass);
void Press(Toshi::TInputDevice& device, int doodad);
void PointAt(int x, int y);
void CollectSpots(Toshi::TGUIWidget& parent, std::vector<Spot>& spots);

// The park
void GiveEverything(); // money, species and research
void StartEmptyPark();
void StartPark();
void StartFullPark();
void CreateSmallPark();
void LeaveForMenu();
void UnlockGroundsByClicks(); // in the open window of the dig sites
Toshi::TVector3 FindPlace();  // flat ground that is free, each time another one
void LookAt(const Toshi::TVector3& position);
Toshi::TVector3 GetPosition(AUnit& unit);
AUnit* CreateUnit(const char* type);
AUnit* FindUnit(const char* type);             // or null
void PlaceAt(const Toshi::TVector3& position); // with what the current state places
int CountUnits();
AVisibleUnit* BuildSafariDepot(); // null if there is no place
void BuildSafariWay(AVisibleUnit& depot);
void BuildBalloonWay(AVisibleUnit& ride);
void Save(const char* name, bool isText);
void Load(const char* name, bool isInPark);
bool ChooseInMenus(const char* command); // false if the park's menus have no such entry
void OpenDialog(const Toshi::TClass& dialog);
std::vector<const Toshi::TClass*> GetParkDialogs();

// The scenarios of PlayFeatures.cpp. False if it has none of this name.
bool PlayFeature(const std::string& scenario);

} // namespace jpog::play
