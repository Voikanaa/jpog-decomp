// Plays the real game by itself to find crashes: jpog.exe's code with another WinMain, on the engine DLLs and the
// game's files. tools/play_game.py runs it.
//
// play_game.exe <scenario> <log> <seed> [steps to skip, separated by commas]
// Each step writes "begin <step>" and "end <step>" to the log, so a crash belongs to the last step that began.

#include "game/AApplication.h"
#include "game/ABuildPlacementState.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ACheatActivator.h"
#include "game/ADNAManager.h"
#include "game/ADefaultState.h"
#include "game/ADemolishState.h"
#include "game/ADinoInfo.h"
#include "game/ADinoList.h"
#include "game/ADriveVehicleState.h"
#include "game/AFloraPlacementState.h"
#include "game/AFollowState.h"
#include "game/AFrontEndSplashState.h"
#include "game/AGUISystem.h"
#include "game/AGameController.h"
#include "game/AGatePlacementState.h"
#include "game/AInputHandler.h"
#include "game/AInputMap.h"
#include "game/AMailReadingState.h"
#include "game/AMiniGameController.h"
#include "game/AMiniGameState.h"
#include "game/AMissionController.h"
#include "game/AModalDialogState.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APathLayingState.h"
#include "game/APlayerInfo.h"
#include "game/AResearchManager.h"
#include "game/ARootStateController.h"
#include "game/ARootTask.h"
#include "game/ASaveData.h"
#include "game/AScrollingState.h"
#include "game/ASteer.h"
#include "game/ATacMapState.h"
#include "game/AUnit.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AWallLayingState.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/CrashHandler.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"

#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dinput.h>
#include <functional>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

using Commands = AGUICommands;
using Toshi::TInputInterface;
using Toshi::TVector3;

namespace
{

// The clock

constexpr LONGLONG TICKS_PER_SECOND = 10'000'000;
constexpr int PICTURES_PER_SECOND = 30;
LONGLONG g_iTime = TICKS_PER_SECOND;

// Time only passes with the pictures, so that the game runs as fast as it can and always in the same way. A little
// passes with every look at the clock, or a loop that waits would never end.
BOOL WINAPI GetTestTime(LARGE_INTEGER* time)
{
	time->QuadPart = ++g_iTime;
	return TRUE;
}

BOOL WINAPI GetTestFrequency(LARGE_INTEGER* frequency)
{
	frequency->QuadPart = TICKS_PER_SECOND;
	return TRUE;
}

// Makes a loaded module call another function instead of one that it imports.
bool ReplaceImport(HMODULE module, const char* name, void* replacement)
{
	auto* base = reinterpret_cast<char*>(module);
	const auto* headers =
	    reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
	const DWORD imports = headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
	for (const auto* library = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + imports); library->Name != 0;
	     ++library)
	{
		const auto* names = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + library->OriginalFirstThunk);
		auto* functions = reinterpret_cast<void**>(base + library->FirstThunk);
		for (; names->u1.AddressOfData != 0; ++names, ++functions)
		{
			if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) ||
			    std::strcmp(reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name,
			                name) != 0)
				continue;
			DWORD protection = 0;
			VirtualProtect(functions, sizeof(void*), PAGE_READWRITE, &protection);
			*functions = replacement;
			VirtualProtect(functions, sizeof(void*), protection, &protection);
			return true;
		}
	}
	return false;
}

// The steps

FILE* g_pLog = nullptr;
std::atomic<int> g_iProgress = 0; // counts lines of the log and pictures
std::set<std::string> g_aSkipped;
std::mt19937 g_oRandom;

void Log(const char* what, const std::string& text)
{
	std::fprintf(g_pLog, "%s %s\n", what, text.c_str());
	std::fflush(g_pLog);
	++g_iProgress;
}

// A hang becomes a crash, so that there is a report with the place.
constexpr int HANG_SECONDS = 60;
constexpr DWORD HANG_EXCEPTION = 0xC0000194; // STATUS_POSSIBLE_DEADLOCK

[[noreturn]] void CrashBecauseOfHang()
{
	RaiseException(HANG_EXCEPTION, EXCEPTION_NONCONTINUABLE, 0, nullptr);
	std::abort();
}

// Makes the game's thread call CrashBecauseOfHang when it has done nothing for a while.
void WatchForHangs(HANDLE gameThread)
{
	int last = -1;
	for (int seconds = 0; seconds < HANG_SECONDS; ++seconds)
	{
		Sleep(1000);
		if (const int progress = g_iProgress; progress != last)
		{
			last = progress;
			seconds = 0;
		}
	}
	std::fputs("note hangs\n", g_pLog);
	std::fflush(g_pLog);
	SuspendThread(gameThread);
	CONTEXT context = {};
	context.ContextFlags = CONTEXT_CONTROL;
	GetThreadContext(gameThread, &context);
	context.Esp -= sizeof(DWORD);
	*reinterpret_cast<DWORD*>(context.Esp) = context.Eip; // as a call does it
	context.Eip = reinterpret_cast<DWORD>(&CrashBecauseOfHang);
	SetThreadContext(gameThread, &context);
	ResumeThread(gameThread);
}

[[noreturn]] void Finish(const char* result)
{
	Log("finish", result);
	// Without the game's own end: the original can't delete its renderer (#20).
	TerminateProcess(GetCurrentProcess(), 0);
	std::abort();
}

// The window is outside the screen and never active, so it doesn't disturb the user and gets no real keys.
// (Direct3D doesn't work on a desktop that isn't shown.)

HWND WINAPI CreateHiddenWindow(DWORD exStyle, const char* windowClass, const char* name, DWORD style, int, int,
                               int width, int height, HWND parent, HMENU menu, HINSTANCE instance, void* parameter)
{
	return CreateWindowExA(exStyle | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, windowClass, name, style & ~WS_VISIBLE,
	                       -10'000, -10'000, width, height, parent, menu, instance, parameter);
}

BOOL WINAPI ShowWithoutActivating(HWND window, int command)
{
	return ShowWindow(window, command == SW_SHOW ? SW_SHOWNOACTIVATE : command);
}

BOOL WINAPI SetHiddenWindowPos(HWND window, HWND after, int, int, int width, int height, UINT flags)
{
	return SetWindowPos(window, after, -10'000, -10'000, width, height, flags | SWP_NOACTIVATE | SWP_NOZORDER);
}

// Nobody would answer it.
int WINAPI LogMessageBox(HWND, const char* text, const char* caption, UINT)
{
	Log("fail", std::string("message box: ") + caption + ": " + text);
	Finish("message box");
}

void HideWindows()
{
	// Not this program itself: these functions use the real ones.
	for (const char* name : {"TRenderD3DInterface.dll", "TRenderInterface.dll", "TKernelInterface.dll"})
	{
		const HMODULE module = GetModuleHandleA(name);
		ReplaceImport(module, "CreateWindowExA", reinterpret_cast<void*>(CreateHiddenWindow));
		ReplaceImport(module, "ShowWindow", reinterpret_cast<void*>(ShowWithoutActivating));
		ReplaceImport(module, "SetWindowPos", reinterpret_cast<void*>(SetHiddenWindowPos));
		ReplaceImport(module, "MessageBoxA", reinterpret_cast<void*>(LogMessageBox));
	}
}

int Random(int count)
{
	return static_cast<int>(g_oRandom() % static_cast<unsigned int>(count));
}

void Run(int pictures)
{
	for (int i = 0; i < pictures; ++i)
	{
		g_iTime += TICKS_PER_SECOND / PICTURES_PER_SECOND;
		++g_iProgress;
		if (!jpog::GetGameKernel()->Update())
			Finish("the game ended itself");
	}
}

void RunSeconds(float seconds)
{
	Run(static_cast<int>(seconds * PICTURES_PER_SECOND));
}

void Step(const std::string& name, const std::function<void()>& action)
{
	if (g_aSkipped.contains(name))
		return;
	Log("begin", name);
	action();
	Log("end", name);
}

// The game

constexpr auto HURT = static_cast<AUnit::UnitHurtType>(0);

struct CommandName
{
	int number;
	const char* name;
};
#define JPOG_COMMAND_NAME(number, name, fileName, text) {number, fileName},
#define JPOG_CONTEXT_BUTTON_COMMAND JPOG_COMMAND_NAME
#define JPOG_DIRECT_INPUT_COMMAND JPOG_COMMAND_NAME
#define JPOG_RANGER_HELICOPTER_COMMAND JPOG_COMMAND_NAME
#define JPOG_ORDER_COMMAND JPOG_COMMAND_NAME
#define JPOG_FOSSIL_HUNT_COMMAND JPOG_COMMAND_NAME
#define JPOG_HEAD_OFFICE_COMMAND JPOG_COMMAND_NAME
#define JPOG_CONSTRUCTION_COMMAND JPOG_COMMAND_NAME
#define JPOG_CAMERA_COMMAND JPOG_COMMAND_NAME
constexpr CommandName COMMANDS[] = {
#include "game/AGUICommandList.inl"
};

ARootState& GetState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

TVector3 GetPosition(AUnit& unit)
{
	return unit.GetSteer().GetPosition();
}

void Send(Commands::eSimJPCommandEnum command)
{
	GetState().ProcessCommand(command, nullptr);
}

std::string GetStateName()
{
	return GetState().GetClass().GetName();
}

// Back to the park without anything open, like a player who closes everything.
void CloseAll()
{
	for (int i = 0; i < 12 && !GetState().GetClass().IsExactly(ADefaultState::m_sClass); ++i)
	{
		const std::string state = GetStateName();
		for (const auto command : {Commands::COMMAND_CANCEL, Commands::COMMAND_CLOSE, Commands::COMMAND_BACK})
		{
			if (GetStateName() == state)
				GetState().ProcessCommand(command, nullptr);
			Run(2);
		}
		RunSeconds(1.0f);
	}
	if (GetState().GetClass().IsExactly(ADefaultState::m_sClass))
		return;
	Log("note", "left " + GetStateName() + " by force");
	if (jpog::GetRootStateController().GetState(ADefaultState::m_sClass) == nullptr)
		Finish("no park any more");
	jpog::GetRootStateController().ReturnToState(ADefaultState::m_sClass);
	Run(5);
}

void OpenMenu()
{
	for (int i = 0; i < 60 && GetState().IsA(AFrontEndSplashState::m_sClass); ++i)
	{
		RunSeconds(1.0f);
		if (GetState().IsA(AFrontEndSplashState::m_sClass))
			GetState().ProcessCommand(Commands::COMMAND_OK, nullptr);
	}
	RunSeconds(1.0f);
}

void GiveEverything()
{
	AParkManager::GetPlayerInfo()->CheatGiveMoney(50'000'000);
	AParkManager::GetDNAManager()->GetDinoList()->CheatGiveAllFullDNA();
	AParkManager::GetResearchManager()->CheatGiveAllResearch();
}

// As the menu's "New Game" does it.
void StartPark()
{
	jpog::ResetForNewGame();
	AParkManager::s_eIslandCreationType = AParkManager::ISLAND_CREATION{};
	jpog::SetNewPark(true);
	GetState().TransferControl(jpog::CreateDefaultState());
	RunSeconds(3.0f);
	GiveEverything();
}

// Dry and flat ground near the middle of the island; each call gives another place.
TVector3 FindPlace()
{
	constexpr float SQUARE = 16.0f;
	constexpr int REACH = 3;
	static int s_iNext = 0;
	for (; s_iNext < 1600; ++s_iNext)
	{
		const float x = 200.0f + static_cast<float>(s_iNext % 20 * 32);
		const float z = 200.0f + static_cast<float>(s_iNext / 20 % 20 * 32);
		bool isGood = true;
		const float height = jpog::GetGroundHeight(x, z);
		for (int i = -REACH; i <= REACH && isGood; ++i)
			for (int j = -REACH; j <= REACH && isGood; ++j)
			{
				const float other = jpog::GetGroundHeight(x + static_cast<float>(i) * SQUARE / 2.0f,
				                                          z + static_cast<float>(j) * SQUARE / 2.0f);
				isGood = std::fabs(other - height) < 1.5f && std::fabs(other) > 1.0f;
			}
		if (!isGood)
			continue;
		++s_iNext;
		return {x, height, z};
	}
	s_iNext = 0;
	return {500.0f, jpog::GetGroundHeight(500.0f, 500.0f), 500.0f};
}

void LookAt(const TVector3& position)
{
	ACameraManager::GetCameraManager()->GetActiveCamera()->SetFocalPoint(position, false);
}

const std::vector<const char*> BUILDINGS = {
    "BllnRide", "CarnFDsp", "Hatchery", "HerbFDsp", "HuntPlat", "JPI",      "Kiosk",  "MaintDep", "PetZoo",
    "Picnic",   "Stadium",  "Toilet",   "Vent",     "ViewPlat", "SCamera",  "turret", "abeacbld", "hvdome",
    "lurebld",  "rangerdp", "safari",   "shelter",  "shop",     "vetDepot", "bench",  "bin",      "fountn"};

// What a player can do with a unit: its window with the buttons, and every order.
void UseUnit(AUnit& unit)
{
	const Toshi::TManagedPtr<AUnitProxy> proxy = jpog::GetUnitProxy(unit);
	LookAt(GetPosition(unit));
	Run(5);
	GetState().TransferControl(new AUnitInfoState(proxy));
	RunSeconds(1.0f);
	for (const auto command : {Commands::COMMAND_CONTEXT2, Commands::COMMAND_CONTEXT3, Commands::COMMAND_CONTEXT4})
	{
		if (!proxy->GetUnit() || !GetState().IsA(AUnitInfoState::m_sClass))
			break;
		Send(command);
		RunSeconds(1.0f);
	}
	CloseAll();
	std::vector<Toshi::TPCString> orders;
	for (const int type :
	     {AUnitOrder::TYPE_ORDERS, AUnitOrder::TYPE_COMMAND, AUnitOrder::TYPE_COMMAND_4, AUnitOrder::TYPE_COMMAND_LAST,
	      AUnitOrder::TYPE_DIALOG_2, AUnitOrder::TYPE_DIALOG_3, AUnitOrder::TYPE_DIALOG_4})
	{
		if (!proxy->GetUnit() || !proxy->GetUnit()->GetOrders())
			break;
		const AUnitOrders& all = *proxy->GetUnit()->GetOrders();
		const AUnitOrder* order = nullptr;
		while ((order = all.FindOrder(static_cast<AUnitOrder::Type>(type), order)) != nullptr)
			orders.push_back(order->GetName());
	}
	for (const Toshi::TPCString& name : orders)
	{
		AUnit* ordered = proxy->GetUnit();
		if (!ordered || ordered->IsDying())
			break;
		const AUnitOrder* order = ordered->GetOrders()->FindOrder(name, nullptr);
		if (!order || !order->is_allowed(ordered))
			continue;
		Log("order", name->GetString(0));
		GetState().TransferControl(new AUnitInfoState(proxy));
		Run(5);
		order->execute(ordered);
		RunSeconds(2.0f);
		// Yes to a question, or a shot or a move in a game.
		for (const auto command :
		     {Commands::COMMAND_YES, Commands::COMMAND_OK, Commands::COMMAND_PLACE, Commands::COMMAND_SHOOT})
			Send(command);
		RunSeconds(3.0f);
		CloseAll();
	}
}

// The scenarios

void PlayMenus()
{
	const auto reset = []
	{
		jpog::GetRootStateController().ReturnToState(ARootState::m_sClass);
		jpog::GetRootStateController().GetCurrentGameState().TransferControl(jpog::CreateMainMenuState());
		Run(5);
	};
	const std::pair<const char*, std::function<ARootState*()>> STATES[] = {
	    {"missions", [] { return jpog::CreateScenarioState(true); }},
	    {"exercises", [] { return jpog::CreateScenarioState(false); }}};
	for (const auto& [name, create] : STATES)
		Step(name,
		     [&]
		     {
			     GetState().TransferControl(create());
			     RunSeconds(2.0f);
			     reset();
		     });
	for (const auto& [command, commandName] : COMMANDS)
	{
		Step(std::string("command ") + commandName,
		     [&]
		     {
			     GetState().ProcessCommand(static_cast<Commands::eSimJPCommandEnum>(command), nullptr);
			     RunSeconds(1.0f);
			     if (GetStateName() != "AFrontEndMainMenuState")
			     {
				     Log("note", "opened " + GetStateName());
				     if (jpog::HasGameController())
					     Finish("a park started");
				     reset();
			     }
		     });
	}
}

// Everything that a key or a button can do in the park, and in what it opens.
void PlayCommands()
{
	StartPark();
	for (const auto& [command, commandName] : COMMANDS)
	{
		const auto send = [](int number)
		{
			GetState().ProcessCommand(static_cast<Commands::eSimJPCommandEnum>(number), nullptr);
			RunSeconds(0.7f);
		};
		const std::string name = std::string("command ") + commandName;
		std::string opened;
		Step(name,
		     [&]
		     {
			     send(command);
			     opened = GetStateName();
			     if (opened != "ADefaultState")
				     Log("note", "opened " + opened);
			     CloseAll();
		     });
		if (opened.empty() || opened == "ADefaultState")
			continue;
		for (const auto second : {Commands::COMMAND_OK, Commands::COMMAND_CONTEXT2, Commands::COMMAND_CONTEXT3,
		                          Commands::COMMAND_CONTEXT4, Commands::COMMAND_NEXT_PAGE, Commands::COMMAND_START})
			Step(name + " then " + std::to_string(second),
			     [&]
			     {
				     send(command);
				     send(second);
				     CloseAll();
			     });
	}
}

void CollectDialogs(std::vector<const Toshi::TClass*>& dialogs)
{
	const_cast<Toshi::TClass*>(Toshi::TClass::Find("AGameDialog", nullptr))
	    ->RecurseTree(
	        nullptr, nullptr,
	        [](Toshi::TClass* dialog, void* list)
	        {
		        static_cast<std::vector<const Toshi::TClass*>*>(list)->push_back(dialog);
		        return true;
	        },
	        &dialogs);
}

// Every dialog that needs no unit.
void PlayDialogs()
{
	StartPark();
	std::vector<const Toshi::TClass*> dialogs;
	CollectDialogs(dialogs);
	const Toshi::TClass& unitDialog = *Toshi::TClass::Find("AUnitDialog", nullptr);
	for (const Toshi::TClass* dialog : dialogs)
	{
		if (dialog->IsA(unitDialog))
			continue;
		Step(dialog->GetName(),
		     [&]
		     {
			     if (AGUISystem::GetGUISystem()->GetCachedGameDialog(dialog) == nullptr)
				     return; // only a base of others
			     GetState().TransferControl(new AModalDialogState(dialog));
			     RunSeconds(1.0f);
			     CloseAll();
		     });
	}
}

void PlayBuildings()
{
	StartPark();
	for (const char* type : BUILDINGS)
	{
		Toshi::TManagedPtr<AUnitProxy> proxy;
		const std::string name = type;
		Step(name + " built",
		     [&]
		     {
			     AUnit* unit = AUnitManager::GetUnitManager()->CreateUnit(type, FindPlace(), TVector3::VEC_POSX);
			     if (unit == nullptr)
			     {
				     Log("note", "no unit");
				     return;
			     }
			     proxy = jpog::GetUnitProxy(*unit);
			     LookAt(GetPosition(*unit));
			     RunSeconds(5.0f);
		     });
		const auto use = [&](const char* step, const std::function<void(AUnit&)>& action)
		{
			if (proxy && proxy->GetUnit())
				Step(name + step, [&] { action(*proxy->GetUnit()); });
		};
		use(" used", UseUnit);
		use(" damaged",
		    [](AUnit& unit)
		    {
			    unit.HurtUnit(50.0f, HURT, nullptr);
			    RunSeconds(2.0f);
		    });
		use(" used when damaged", UseUnit);
	}
	Step("all buildings for a minute", [] { RunSeconds(60.0f); });
}

void PlayUnits()
{
	StartPark();
	ADinoList& species = *AParkManager::GetDNAManager()->GetDinoList();
	std::vector<std::string> types = {"visfenv1", "visfneu1", "visfnov1", "visfvln1", "vismenv1",
	                                  "vismneu1", "vismnov1", "vismvln1", "vismvip",  "Cleaner",
	                                  "Goat",     "Cow",      "Bale",     "Excrmnt",  "Tornado"};
	for (int i = 0; i < species.GetNumDinoTypes(); ++i)
		types.emplace_back(species.GetDinoInfo(i)->GetTypeName()->GetString(0));
	for (const std::string& type : types)
	{
		Toshi::TManagedPtr<AUnitProxy> proxy;
		Step(type + " created",
		     [&]
		     {
			     AUnit* unit =
			         AUnitManager::GetUnitManager()->CreateUnit(type.c_str(), FindPlace(), TVector3::VEC_POSX);
			     if (unit == nullptr)
			     {
				     Log("note", "no unit");
				     return;
			     }
			     proxy = jpog::GetUnitProxy(*unit);
			     LookAt(GetPosition(*unit));
			     RunSeconds(8.0f);
		     });
		if (proxy && proxy->GetUnit())
			Step(type + " used", [&] { UseUnit(*proxy->GetUnit()); });
	}
	Step("all units for three minutes", [] { RunSeconds(180.0f); });
	Step("everyone dies",
	     []
	     {
		     std::vector<Toshi::TManagedPtr<AUnitProxy>> units;
		     Toshi::TNodeList<AUnit>& list = AUnitManager::GetUnitManager()->GetUnitList();
		     for (AUnit* unit = list.Begin(); unit != list.End(); unit = unit->Next())
			     units.push_back(jpog::GetUnitProxy(*unit));
		     for (const auto& unit : units)
			     if (unit && unit->GetUnit())
				     unit->GetUnit()->HurtUnit(1000.0f, HURT, nullptr);
		     RunSeconds(60.0f);
	     });
}

void CreateSmallPark()
{
	for (const char* type : {"Hatchery", "rangerdp", "Kiosk", "Toilet", "HerbFDsp", "vetDepot", "safari", "steg",
	                         "brach", "raptor", "trex", "visfenv1", "vismneu1", "vismvln1", "Cleaner"})
		AUnitManager::GetUnitManager()->CreateUnit(type, FindPlace(), TVector3::VEC_POSX);
	RunSeconds(20.0f);
}

void Save(const char* name, bool isText)
{
	ASaveData save;
	if (!save.CreateNew("Data/SaveGame", Toshi::TCString(name), Toshi::TWString(""),
	                    isText ? ASaveData::SAVEFILE_TEXT : ASaveData::SAVEFILE_BINARY))
	{
		Log("fail", "can't create the saved game");
		return;
	}
	save.Serialise();
}

// As ALoadSaveStateWin::LoadGame does it in a park and in the main menu.
void Load(const char* name, bool isInPark)
{
	ASaveData save;
	if (!save.Open("Data/SaveGame", Toshi::TCString(name), Toshi::TWString("")))
	{
		Log("fail", "can't open the saved game");
		return;
	}
	jpog::ResetForNewGame();
	jpog::SetNewPark(false);
	if (!isInPark)
	{
		jpog::GetRootStateController().ReturnToState(ARootState::m_sClass);
		GetState().TransferControl(jpog::CreateDefaultState());
	}
	save.Deserialise();
	save.Destroy();
}

int CountUnits()
{
	int count = 0;
	Toshi::TNodeList<AUnit>& list = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = list.Begin(); unit != list.End(); unit = unit->Next())
		++count;
	return count;
}

void PlaySaves()
{
	StartPark();
	Step("a small park", CreateSmallPark);
	for (const bool isInPark : {true, false})
	{
		const std::string where = isInPark ? " in the park" : " from the menu";
		int count = 0;
		int money = 0;
		Step("save" + where,
		     [&]
		     {
			     count = CountUnits();
			     money = AParkManager::GetPlayerInfo()->GetPlayerMoney();
			     Save("playtest", false);
			     RunSeconds(2.0f);
		     });
		Step("load" + where,
		     [&]
		     {
			     Load("playtest", isInPark);
			     const int loadedCount = CountUnits();
			     const int loadedMoney = AParkManager::GetPlayerInfo()->GetPlayerMoney();
			     if (loadedCount != count || loadedMoney != money)
				     Log("fail", "units " + std::to_string(count) + " -> " + std::to_string(loadedCount) + ", money " +
				                     std::to_string(money) + " -> " + std::to_string(loadedMoney));
			     RunSeconds(30.0f);
		     });
	}
	Step("leave for the menu and start again",
	     []
	     {
		     jpog::GetRootStateController().ReturnToState(ARootState::m_sClass);
		     GetState().TransferControl(jpog::CreateMainMenuState());
		     RunSeconds(2.0f);
		     StartPark();
		     RunSeconds(5.0f);
	     });
}

void PlayMission(int mission)
{
	Step("start",
	     [&]
	     {
		     jpog::ResetForNewGame();
		     jpog::SetNewPark(false);
		     AMissionController::GetInstance()->SetCurrentMission(mission);
		     GetState().TransferControl(jpog::CreateDefaultState());
		     RunSeconds(3.0f);
		     Log("note", "state " + GetStateName());
	     });
	Step("a minute", [] { RunSeconds(60.0f); });
	Step("answer and go on",
	     []
	     {
		     for (int i = 0; i < 20; ++i)
		     {
			     GetState().ProcessCommand(Commands::COMMAND_OK, nullptr);
			     RunSeconds(3.0f);
		     }
		     Log("note", "state " + GetStateName());
	     });
	Step("save and load",
	     [&]
	     {
		     if (!jpog::GetRootStateController().GetState(ADefaultState::m_sClass))
			     return;
		     const std::string name = "mission" + std::to_string(mission);
		     Save(name.c_str(), false);
		     RunSeconds(1.0f);
		     Load(name.c_str(), true);
		     RunSeconds(20.0f);
	     });
}

void PointAt(int x, int y)
{
	AGUISystem::GetGUISystem()->GetScreen()->SetPointerPosition(x, y);
	Run(3);
}

// Everything that is placed or drawn on the map.
void PlayTools()
{
	StartPark();
	std::vector<std::pair<std::string, std::function<ARootState*()>>> tools = {
	    {"paths", [] { return new APathLayingState; }},
	    {"trees", [] { return new AFloraPlacementState(false); }},
	    {"old trees", [] { return new AFloraPlacementState(true); }},
	    {"map", [] { return new ATacMapState; }},
	    {"camera", [] { return new AScrollingState; }}};
	for (const auto& [name, size] : {std::pair("low fence", AWallManager::WALLSIZE_SMALL),
	                                 std::pair("medium fence", AWallManager::WALLSIZE_MEDIUM),
	                                 std::pair("high fence", AWallManager::WALLSIZE_LARGE)})
		tools.emplace_back(name, [size] { return new AWallLayingState(size); });
	tools.emplace_back("gate", [] { return new AGatePlacementState(AWallManager::WALLADDON_GATE); });
	for (const char* type : BUILDINGS)
		tools.emplace_back(type, [type] { return new ABuildPlacementState(type); });
	for (const unsigned int types : {1u, 2u, 4u, 8u, 15u})
		tools.emplace_back("demolish " + std::to_string(types), [types] { return new ADemolishState(types, true); });
	for (const auto& [name, create] : tools)
		Step(name,
		     [&]
		     {
			     LookAt(FindPlace());
			     GetState().TransferControl(create());
			     RunSeconds(1.0f);
			     const Toshi::TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
			     const int width = screen.GetWidth();
			     const int height = screen.GetHeight();
			     for (int i = 0; i < 8; ++i)
			     {
				     PointAt(width / 4 + i * width / 16, height / 3 + i % 3 * height / 8);
				     Send(i % 2 == 0 ? Commands::COMMAND_PLACE : Commands::COMMAND_SELECT);
				     Run(10);
				     if (i == 3)
				     {
					     Send(Commands::COMMAND_FACING_ROTATE);
					     Send(Commands::COMMAND_ROTATE_RIGHT);
					     Run(10);
				     }
			     }
			     CloseAll();
		     });
	Step("a minute", [] { RunSeconds(60.0f); });
}

// The weather, the cheats and the mail.
void PlayEvents()
{
	StartPark();
	Step("a small park", CreateSmallPark);
	for (int weather = 0; weather < AWeatherManager::NUM_WEATHERTYPES; ++weather)
		Step("weather " + std::to_string(weather),
		     [&]
		     {
			     AParkManager::GetWeatherManager()->SetWeather(static_cast<AWeatherManager::WEATHERTYPE>(weather));
			     RunSeconds(30.0f);
		     });
	for (int cheat = 0; cheat < ACheatActivator::CHEAT_COUNT; ++cheat)
		Step("cheat " + std::to_string(cheat),
		     [&]
		     {
			     g_oTheApp.GetRootTask()->GetGameController()->GetCheatActivator()->ActivateCheat(
			         static_cast<ACheatActivator::Cheats>(cheat));
			     RunSeconds(10.0f);
			     CloseAll();
		     });
	Step("read the mail",
	     []
	     {
		     Log("note", std::to_string(AParkEventSystem::GetParkEventSystem()->CountTotalMessages()) + " messages");
		     GetState().TransferControl(new AMailReadingState);
		     RunSeconds(1.0f);
		     for (int i = 0; i < 15; ++i)
			     for (const auto command : {Commands::COMMAND_DOWN, Commands::COMMAND_SELECT,
			                                Commands::COMMAND_MAIL_SCROLL_DOWN, Commands::COMMAND_MAIL_GOTO})
			     {
				     if (GetState().IsA(AMailReadingState::m_sClass))
					     Send(command);
				     Run(5);
			     }
		     CloseAll();
	     });
}

// The states in which the player controls something: helicopters, jeeps, balloons, guns and cameras.
void PlayVehicles()
{
	StartPark();
	Step("a small park", CreateSmallPark);
	using MakeState = std::function<ARootState*(AUnit&)>;
	const auto drive = [](AUnit& unit) -> ARootState* { return new ADriveVehicleState(jpog::GetUnitProxy(unit)); };
	const auto follow = [](AUnit& unit) -> ARootState* { return new AFollowState(jpog::GetUnitProxy(unit)); };
	const auto miniGame = [](int type)
	{
		return [type](AUnit& unit) -> ARootState* { return jpog::CreateMiniGameState(&unit, type, true); };
	};
	const std::tuple<const char*, const char*, MakeState> VEHICLES[] = {
	    {"follow a visitor", "visfneu1", follow},
	    {"follow a dinosaur", "trex", follow},
	    {"follow a cleaner", "Cleaner", follow},
	    {"drive a jeep", "jeep", drive},
	    {"fly a ranger helicopter", "rgrcopt", drive},
	    {"ranger helicopter game", "rgrcopt", miniGame(AMiniGameController::MINI_GAME_RANGER_ATTACK)},
	    {"safari game", "jeep", miniGame(AMiniGameController::MINI_GAME_SAFARI)},
	    {"balloon game", "Balloon", miniGame(AMiniGameController::MINI_GAME_BALLOON)}};
	for (const auto& [name, type, create] : VEHICLES)
		Step(name,
		     [&]
		     {
			     AUnit* unit = AUnitManager::GetUnitManager()->CreateUnit(type, FindPlace(), TVector3::VEC_POSX);
			     if (unit == nullptr)
			     {
				     Log("note", "no unit");
				     return;
			     }
			     RunSeconds(1.0f);
			     GetState().TransferControl(create(*unit));
			     RunSeconds(2.0f);
			     for (const auto& [command, commandName] : COMMANDS)
			     {
				     const std::string state = GetStateName();
				     if (command == Commands::COMMAND_CANCEL || command == Commands::COMMAND_BACK ||
				         command == Commands::COMMAND_CLOSE || command == Commands::COMMAND_LEAVE)
					     continue;
				     Log("command", commandName);
				     Send(static_cast<Commands::eSimJPCommandEnum>(command));
				     Run(8);
				     if (GetStateName() != state)
					     Log("note", state + " -> " + GetStateName());
				     if (GetState().GetClass().IsExactly(ADefaultState::m_sClass))
					     break;
			     }
			     RunSeconds(20.0f);
			     CloseAll();
		     });
}

// A player who clicks and presses at random.
void PlayAtRandom()
{
	StartPark();
	Step("a small park", CreateSmallPark);
	Toshi::TInputDevice* mouse = nullptr;
	Toshi::TInputDevice* keyboard = nullptr;
	auto& devices = g_oTheApp.GetRootTask()->GetInputSystem()->GetInputInterface()->GetDevices();
	for (Toshi::TInputDevice* device = devices.Begin(); device != devices.End(); device = device->Next())
	{
		if (device->IsA(Toshi::TInputDeviceMouse::m_sClass))
			mouse = device;
		else if (device->IsA(Toshi::TInputDeviceKeyboard::m_sClass))
			keyboard = device;
	}
	if (!mouse || !keyboard)
		Finish("no mouse or keyboard");
	const auto press = [](Toshi::TInputDevice* device, int doodad)
	{
		for (const auto type : {TInputInterface::EVENT_BUTTON_DOWN, TInputInterface::EVENT_BUTTON_UP})
		{
			TInputInterface::InputEvent event(device, doodad, type);
			AGUISystem::GetGUISystem()->NotifyInputEvent(&event, AInputMap::GetInputMap());
			Run(2);
		}
	};
	// The keys have the numbers of DirectInput, from that of Escape on.
	constexpr int KEYBOARD = Toshi::TInputDeviceKeyboard::KEY_ESCAPE - DIK_ESCAPE;
	constexpr int KEYS[] = {DIK_ESCAPE, DIK_RETURN, DIK_SPACE, DIK_TAB, DIK_B,  DIK_P, DIK_M,
	                        DIK_F1,     DIK_F2,     DIK_F3,    DIK_F4,  DIK_F5, DIK_L};
	constexpr int ROUNDS = 150;
	for (int round = 0; round < ROUNDS; ++round)
		Step("round " + std::to_string(round),
		     [&]
		     {
			     for (int i = 0; i < 20; ++i)
			     {
				     if (!jpog::HasGameController())
					     StartPark();
				     Toshi::TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
				     screen.SetPointerPosition(Random(screen.GetWidth()), Random(screen.GetHeight()));
				     Run(2);
				     if (Random(4) == 0)
					     press(keyboard, KEYBOARD + KEYS[Random(static_cast<int>(std::size(KEYS)))]);
				     else
					     press(mouse, Random(5) == 0 ? Toshi::TInputDeviceMouse::BUTTON_1 + 1
					                                 : Toshi::TInputDeviceMouse::BUTTON_1);
				     Run(3);
			     }
			     Log("note", "state " + GetStateName());
		     });
}

void Play(const std::string& scenario)
{
	OpenMenu();
	if (GetState().IsA(AFrontEndSplashState::m_sClass))
		Finish("stuck in the intro");
	if (scenario == "menus")
		PlayMenus();
	else if (scenario == "commands")
		PlayCommands();
	else if (scenario == "dialogs")
		PlayDialogs();
	else if (scenario == "buildings")
		PlayBuildings();
	else if (scenario == "units")
		PlayUnits();
	else if (scenario == "saves")
		PlaySaves();
	else if (scenario == "tools")
		PlayTools();
	else if (scenario == "events")
		PlayEvents();
	else if (scenario == "vehicles")
		PlayVehicles();
	else if (scenario == "random")
		PlayAtRandom();
	else if (scenario.starts_with("mission"))
		PlayMission(std::atoi(scenario.c_str() + std::strlen("mission")));
	else
		Finish("unknown scenario");
}

} // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	if (jpog::GetCrashToReport())
		return 0; // the runner reads the report
	if (__argc < 4 || fopen_s(&g_pLog, __argv[2], "a") != 0)
		return 2;
	g_oRandom.seed(static_cast<unsigned int>(std::atoi(__argv[3])));
	for (char* step = __argc > 4 ? std::strtok(__argv[4], ",") : nullptr; step; step = std::strtok(nullptr, ","))
		g_aSkipped.insert(step);
	jpog::InstallCrashHandler();
	HideWindows();
	const HMODULE kernel = GetModuleHandleA("TKernelInterface.dll");
	if (!ReplaceImport(kernel, "QueryPerformanceCounter", reinterpret_cast<void*>(GetTestTime)) ||
	    !ReplaceImport(kernel, "QueryPerformanceFrequency", reinterpret_cast<void*>(GetTestFrequency)))
		return 3;
	HANDLE gameThread = nullptr;
	DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &gameThread, 0, FALSE,
	                DUPLICATE_SAME_ACCESS);
	std::thread(WatchForHangs, gameThread).detach();
	Log("begin", "the program starts");
	if (!g_oTheApp.Create("JPOG play test", __argc, __argv))
		Finish("the game couldn't start");
	Log("end", "the program starts");
	Play(__argv[1]);
	Finish("done");
}
