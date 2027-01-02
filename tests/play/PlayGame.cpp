// Plays the real game by itself to find crashes: jpog.exe's code with another WinMain, on the engine DLLs and the
// game's files. tools/play_game.py runs it.
//
// play_game.exe <scenario> <log> <seed> [steps to skip, separated by commas]
// Each step writes "begin <step>" and "end <step>" to the log, so a crash belongs to the last step that began.

#include "play/PlayGame.h"

#include "game/AAccessor.h"
#include "game/AApplication.h"
#include "game/AArtifactPlacementState.h"
#include "game/ABalloonWaypointState.h"
#include "game/ABuildPlacementState.h"
#include "game/ABuildingCamState.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ACheatActivator.h"
#include "game/ACreditsState.h"
#include "game/ADNAItem.h"
#include "game/ADNAManager.h"
#include "game/ADefaultState.h"
#include "game/ADemolishState.h"
#include "game/ADinoInfo.h"
#include "game/ADinoList.h"
#include "game/ADinoMoveState.h"
#include "game/ADinopediaState.h"
#include "game/ADissolveState.h"
#include "game/ADriveVehicleState.h"
#include "game/AEndGamePopupState.h"
#include "game/AFloraPlacementState.h"
#include "game/AFollowState.h"
#include "game/AFossilHuntDigSite.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntManager.h"
#include "game/AFrontEndNewGameState.h"
#include "game/AFrontEndOptionsState.h"
#include "game/AFrontEndSplashState.h"
#include "game/AGUIMenu.h"
#include "game/AGUIMenuItem.h"
#include "game/AGUISystem.h"
#include "game/AGameController.h"
#include "game/AGameMenuState.h"
#include "game/AGatePlacementState.h"
#include "game/AHatcheryComponent.h"
#include "game/AInputHandler.h"
#include "game/AInputMap.h"
#include "game/ALoadSaveState.h"
#include "game/ALostControllerState.h"
#include "game/AMailReadingState.h"
#include "game/AMaterialLibraryFiles.h"
#include "game/AMessagePopupState.h"
#include "game/AMiniGameController.h"
#include "game/AMiniGameState.h"
#include "game/AMission.h"
#include "game/AMissionController.h"
#include "game/AMissionFSM.h"
#include "game/AModalDialogState.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkManagerDialogState.h"
#include "game/APathLayingState.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAlbumDialog.h"
#include "game/APlayerInfo.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/ARoadAddonPlacementState.h"
#include "game/ARootStateController.h"
#include "game/ARootTask.h"
#include "game/ASafariLayingState.h"
#include "game/ASaveData.h"
#include "game/AScrollingState.h"
#include "game/ASecurityCameraState.h"
#include "game/ASelectState.h"
#include "game/AStartMenuState.h"
#include "game/ASteer.h"
#include "game/ATacMapState.h"
#include "game/ATarget.h"
#include "game/ATurretControlState.h"
#include "game/AUnit.h"
#include "game/AUnitComponent.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitOrders.h"
#include "game/AVisBalloonComponent.h"
#include "game/AVisSafariComponent.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorInterface.h"
#include "game/AWallAddonPlacementState.h"
#include "game/AWallLayingState.h"
#include "game/AWallManager.h"
#include "game/AWeatherManager.h"
#include "game/AWindowsOptionsDialog.h"
#include "game/CrashHandler.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUISliderBar.h"
#include "pguicore/PGUITableBox.h"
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
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

using Commands = AGUICommands;
using Toshi::TInputInterface;
using Toshi::TVector3;

namespace jpog::test
{

struct MissionAccess
{
	static std::vector<AMissionFSMState*> GetStates(AMissionController& missions)
	{
		std::vector<AMissionFSMState*> states;
		if (AMission* mission = GetMission(missions))
		{
			auto& list = mission->m_pMachine->m_oStates;
			for (AMissionFSMState* state = list.Begin(); state != list.End(); state = state->Next())
				states.push_back(state);
		}
		return states;
	}
	// As the script does it: what leads to the state often stores something for it.
	static void SetState(AMissionController& missions, AMissionFSMState* state)
	{
		AMission* mission = GetMission(missions);
		for (AMissionFSMState* from : GetStates(missions))
			for (AMissionFSMAction* action = from->m_oActions.Begin(); action != from->m_oActions.End();
			     action = action->Next())
				if (auto* transition = dynamic_cast<AMissionFSMTransition*>(action);
				    transition != nullptr && transition->m_pState == state)
				{
					transition->ExecuteActionList(mission);
					mission->m_pState = state;
					return;
				}
		mission->m_pState = state;
	}

private:
	static AMission* GetMission(AMissionController& missions) // null if none runs
	{
		return missions.m_oRunning.Begin() != missions.m_oRunning.End() ? missions.m_oRunning.Begin() : nullptr;
	}
};

} // namespace jpog::test

namespace jpog::test
{
struct PopupAccess
{
	static bool HasButton(const AMessagePopupState& message, Commands::eSimJPCommandEnum command)
	{
		return std::ranges::find(message.m_aeCommands, command) != std::end(message.m_aeCommands);
	}
};
} // namespace jpog::test

namespace jpog::play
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
			// Some are imported by number.
			const bool isWanted =
			    IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)
			        ? *functions ==
			              reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA(base + library->Name), name))
			        : std::strcmp(reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name,
			                      name) == 0;
			if (!isWanted)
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

// The sound

HRESULT WINAPI CreateNoSoundDevice(const GUID*, void**, IUnknown*)
{
	return E_FAIL;
}

// The volumes in Options.ini aren't enough: the movies don't use them, and the scenarios move their sliders.
// FMOD's output for no sound still takes the time that the sounds would. False if something could be heard.
bool MuteSound()
{
	constexpr int NO_SOUND = 0; // FSOUND_OUTPUT_NOSOUND
	const auto setOutput = reinterpret_cast<signed char(WINAPI*)(int)>(
	    reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("fmod.dll"), "_FSOUND_SetOutput@4")));
	return setOutput != nullptr && setOutput(NO_SOUND) != 0 &&
	       ReplaceImport(GetModuleHandleA(nullptr), "DirectSoundCreate", reinterpret_cast<void*>(CreateNoSoundDevice));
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

ARootState& GetState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

std::string GetStateName()
{
	return GetState().GetClass().GetName();
}

TVector3 GetPosition(AUnit& unit)
{
	return unit.GetSteer().GetPosition();
}

bool IsValid(const TVector3& position)
{
	constexpr float FAR_AWAY = 100'000.0f;
	return std::fabs(position.x) < FAR_AWAY && std::fabs(position.y) < FAR_AWAY && std::fabs(position.z) < FAR_AWAY;
}

// Positions that aren't numbers any more only crash the game much later, somewhere else.
void CheckPositions()
{
	if (AParkManager::GetParkManager() == nullptr || AUnitManager::GetUnitManager() == nullptr)
		return;
	std::string wrong;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!unit->IsDying() && unit->GetSteerPointer() != nullptr && !IsValid(GetPosition(*unit)))
			wrong += std::string(" ") + unit->GetTypeInfo()->GetName();
	const ACamera* camera = ACameraManager::GetCameraManager()->GetActiveCamera();
	if (camera != nullptr && (!IsValid(camera->GetPosition()) || !IsValid(camera->GetFocalPoint())))
		wrong += std::string(" ") + camera->GetClass().GetName();
	if (wrong.empty())
		return;
	constexpr DWORD WRONG_POSITION = 0xE0000001;
	Log("note", "no valid position in " + GetStateName() + ":" + wrong);
	RaiseException(WRONG_POSITION, EXCEPTION_NONCONTINUABLE, 0, nullptr);
}

void Run(int pictures)
{
	for (int i = 0; i < pictures; ++i)
	{
		g_iTime += TICKS_PER_SECOND / PICTURES_PER_SECOND;
		++g_iProgress;
		if (!jpog::GetGameKernel()->Update())
			Finish("the game ended itself");
		CheckPositions();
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

// A message takes its answers only from its buttons.
void Send(Commands::eSimJPCommandEnum command)
{
	if (GetState().IsA(AMessagePopupState::m_sClass))
	{
		auto& message = static_cast<AMessagePopupState&>(GetState());
		if (jpog::test::PopupAccess::HasButton(message, command))
			return message.OnSelection(command);
	}
	GetState().ProcessCommand(command, nullptr);
}

// Back to the park without anything open, like a player who closes everything.
void CloseAll()
{
	for (int i = 0; i < 12 && !GetState().GetClass().IsExactly(ADefaultState::m_sClass); ++i)
	{
		const std::string state = GetStateName();
		if (GetState().IsA(AMessagePopupState::m_sClass)) // such as "Do you want to leave?"
		{
			Send(Commands::COMMAND_YES);
			RunSeconds(1.0f);
		}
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
	GetState().ReturnToExactState(ADefaultState::m_sClass);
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

Toshi::TInputDevice& FindDevice(const Toshi::TClass& deviceClass)
{
	auto& devices = g_oTheApp.GetRootTask()->GetInputSystem()->GetInputInterface()->GetDevices();
	for (Toshi::TInputDevice* device = devices.Begin(); device != devices.End(); device = device->Next())
		if (device->IsA(deviceClass))
			return *device;
	Finish("no mouse or keyboard");
}

void Press(Toshi::TInputDevice& device, int doodad)
{
	for (const auto type : {TInputInterface::EVENT_BUTTON_DOWN, TInputInterface::EVENT_BUTTON_UP})
	{
		TInputInterface::InputEvent event(&device, doodad, type);
		AGUISystem::GetGUISystem()->NotifyInputEvent(&event, AInputMap::GetInputMap());
		Run(2);
	}
}

void PointAt(int x, int y)
{
	AGUISystem::GetGUISystem()->GetScreen()->SetPointerPosition(x, y);
	Run(3);
}

// All buttons, and some places of each slider and list.
void CollectSpots(Toshi::TGUIWidget& parent, std::vector<Spot>& spots)
{
	const auto& children = parent.GetChildren();
	for (Toshi::TGUIWidget* child = children.Begin(); child != children.End(); child = child->Next())
	{
		if (!child->IsVisible())
			continue;
		const bool isButton = child->IsA(PGUIButton::m_sClass);
		if (child->IsEnabled() && (isButton || child->IsA(PGUISliderBar::m_sClass) ||
		                           child->IsA(PGUIListBox::m_sClass) || child->IsA(PGUITableBox::m_sClass)))
		{
			constexpr int PARTS = 10;
			for (const int part : {5, 1, 2, 3, 9})
			{
				Spot spot{child->GetName()->GetString(0), 0, 0};
				child->TransformWidgetToDevice(child->GetWidth() * part / PARTS, child->GetHeight() * part / PARTS,
				                               spot.x, spot.y);
				const auto isSame = [&](const Spot& other) { return other.x == spot.x && other.y == spot.y; };
				if (std::ranges::none_of(spots, isSame))
					spots.push_back(spot);
				if (isButton)
					break;
			}
		}
		CollectSpots(*child, spots);
	}
}

// Clicks everything in a window, which is opened anew for each click.
void ClickEverything(const std::function<void()>& open, const std::function<void()>& close)
{
	Toshi::TInputDevice& mouse = FindDevice(Toshi::TInputDeviceMouse::m_sClass);
	std::size_t count = 1;
	for (std::size_t i = 0; i < count; ++i)
	{
		open();
		std::vector<Spot> spots;
		CollectSpots(*AGUISystem::GetGUISystem()->GetScreen(), spots);
		count = spots.size();
		if (i >= count)
			break;
		Log("click", spots[i].name + " " + std::to_string(spots[i].x) + " " + std::to_string(spots[i].y));
		const std::string before = GetStateName();
		PointAt(spots[i].x, spots[i].y);
		Press(mouse, Toshi::TInputDeviceMouse::BUTTON_1);
		Run(20);
		if (GetStateName() != before)
			Log("note", GetStateName());
		close();
	}
	Log("note", std::to_string(count) + " places");
}

void GiveEverything()
{
	AParkManager::GetPlayerInfo()->CheatGiveMoney(50'000'000);
	// The animations and pictures of a species only exist once a dig site with it is unlocked.
	AFossilHuntManager& hunt = *AParkManager::GetFossilHuntManager();
	for (int i = 0; AFossilHuntGround* ground = hunt.GetHuntingGroundForIndex(i); ++i)
		ground->UnlockGround();
	AParkManager::GetDNAManager()->GetDinoList()->CheatGiveValidFullDNA();
	AParkManager::GetResearchManager()->CheatGiveAllResearch();
}

void LeaveForMenu()
{
	if (AMissionController* missions = AMissionController::GetInstance(); missions->IsMissionRunning())
		missions->EndCurrentMission();
	GetState().ReturnToFrontEnd();
	RunSeconds(1.0f);
}

// Scenarios whose name begins with "siteb-" play there instead of in a park.
bool g_bSiteB = false;

// As the menu's "New Game" and "Site B" do it.
void StartEmptyPark()
{
	jpog::ResetForNewGame();
	if (g_bSiteB)
	{
		AMissionController& missions = *AMissionController::GetInstance();
		missions.SetCurrentMission(missions.FindMissionForFilename(Toshi::TCString("siteb.mis")));
		if (!missions.IsMissionSiteB(-1))
			Log("fail", "never happened: Site B is the mission");
	}
	AParkManager::s_eIslandCreationType = AParkManager::ISLAND_CREATION{};
	jpog::SetNewPark(true);
	GetState().TransferControl(jpog::CreateDefaultState());
	RunSeconds(3.0f);
	if (!g_bSiteB)
		return;
	// It begins with the choice of the dig sites.
	UnlockGroundsByClicks();
	if (!AParkManager::GetFossilHuntManager()->IsAllHuntingGroundSetsUnlocked())
		Log("fail", "never happened: all dig sites of Site B are chosen");
	CloseAll();
}

void StartPark()
{
	StartEmptyPark();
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

// All of Data/GUI/BldMenu.ini except for fences and roads. Data/Units has more, which the released game doesn't use.
constexpr const char* BUILDINGS[] = {"fountn",   "bin",      "bench",    "maintdep", "vent",     "hventry",
                                     "viewplat", "bllnride", "safari",   "welccntr", "shop",     "kiosk",
                                     "picnic",   "toilet",   "hatchery", "herbfdsp", "carnfdsp", "lurebld",
                                     "rangerdp", "scamera",  "abeacbld", "turret",   "shelter"};

// As the game does it.
AUnit* CreateUnit(const char* type)
{
	const TVector3 position = FindPlace();
	if (std::strcmp(type, "visitor") == 0)
	{
		AVisitorInterface* visitor = AVisitorInterface::SpawnNewVisitor(200, -1);
		visitor->SetPosition(position);
		return visitor;
	}
	ADinoList& species = *AParkManager::GetDNAManager()->GetDinoList();
	const int dinosaur = species.FindDinosaur(type);
	return dinosaur >= 0 ? species.SpawnNewDinosaur(dinosaur, position, TVector3::VEC_POSX)
	                     : AUnitManager::GetUnitManager()->CreateUnit(type, position, TVector3::VEC_POSX);
}

// What a player can do with a unit: its window with the buttons, and every order.
void UseUnit(AUnit& unit)
{
	if (!unit.IsSelectable()) // the player can't open its window then: some windows need more than such units have
		return;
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
		ordered = proxy->GetUnit(); // it can have died
		if (!ordered || !order->is_allowed(ordered))
			continue;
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
		GetState().ReturnToFrontEnd();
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

// Those that the released game can open without a unit: the others are only bases, or have no layout in its files.
std::vector<const Toshi::TClass*> GetParkDialogs()
{
	std::vector<const Toshi::TClass*> dialogs;
	CollectDialogs(dialogs);
	const Toshi::TClass& unitDialog = *Toshi::TClass::Find("AUnitDialog", nullptr);
	std::erase_if(dialogs,
	              [&](const Toshi::TClass* dialog)
	              {
		              const std::string name = dialog->GetName();
		              return dialog->IsA(unitDialog) || name == "AGameDialog" || name == "AFullScreenDialog" ||
		                     name == "AHeadOfficeMainDialog" || name == "ADNAModificationDialog";
	              });
	return dialogs;
}

void OpenDialog(const Toshi::TClass& dialog)
{
	const std::string name = dialog.GetName();
	// The dinopedia has pictures of its own.
	if (name.starts_with("ADinopedia"))
		GetState().TransferControl(new ADinopediaState(&dialog));
	else
	{
		auto* state = new AModalDialogState(&dialog);
		if (name == "APhotoAlbumDialog")
			static_cast<APhotoAlbumDialog*>(jpog::GetDialog(*state))->AttachPhotoAlbum(AParkManager::GetPhotoAlbum());
		GetState().TransferControl(state);
	}
	RunSeconds(1.0f);
}

void PlayDialogs()
{
	StartPark();
	for (const Toshi::TClass* dialog : GetParkDialogs())
		Step(dialog->GetName(),
		     [&]
		     {
			     OpenDialog(*dialog);
			     CloseAll();
		     });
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
			     AUnit* unit = CreateUnit(type);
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
	std::vector<std::string> types = {"visitor", "Cleaner", "Goat", "Cow", "Bale", "Excrmnt", "Tornado"};
	for (int i = 0; i < species.GetNumDinoTypes(); ++i)
	{
		const std::string type = species.GetDinoInfo(i)->GetTypeName()->GetString(0);
		if (species.GetDinoInfo(i)->IsSelectedSet())
			types.push_back(type);
		else
			Log("note", "can't be dug up: " + type);
	}
	for (const std::string& type : types)
	{
		Toshi::TManagedPtr<AUnitProxy> proxy;
		Step(type + " created",
		     [&]
		     {
			     AUnit* unit = CreateUnit(type.c_str());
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
	for (const char* type :
	     {"hatchery", "rangerdp", "kiosk", "toilet", "herbfdsp", "safari", "visitor", "visitor", "visitor", "Cleaner"})
		CreateUnit(type);
	ADinoList& species = *AParkManager::GetDNAManager()->GetDinoList();
	for (int i = 0; i < species.GetNumDinoTypes(); i += 4)
		if (species.GetDinoInfo(i)->IsSelectedSet())
			CreateUnit(species.GetDinoInfo(i)->GetTypeName()->GetString(0));
	RunSeconds(20.0f);
}

int CountUnits()
{
	int count = 0;
	Toshi::TNodeList<AUnit>& list = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = list.Begin(); unit != list.End(); unit = unit->Next())
		++count;
	return count;
}

// The developers' park: as much of everything as a park can have.
void StartFullPark()
{
	StartEmptyPark();
	Step("everything is built",
	     []
	     {
		     constexpr int EVERYTHING = ~0;
		     // It opens the dig sites again without releasing the files of those that are open, so they would count
		     // twice, which breaks loading a saved game. Nothing in the released game calls it.
		     AParkManager::GetDNAManager()->GetDinoList()->UnloadAllModels();
		     Run(5);                                    // deletes them
		     constexpr int FIRST_DINOSAUR_LIBRARY = 16; // as in AGameController::Deserialise
		     for (int library = FIRST_DINOSAUR_LIBRARY; library < AMaterialLibraryFiles::COUNT - 1; ++library)
			     if (jpog::IsLoadedMaterialLibrary(library))
				     jpog::UnloadMaterialLibrary(library);
		     const bool isComplete = AParkManager::GetParkManager()->DebugPlaceThings(EVERYTHING);
		     GiveEverything();
		     Log("note", isComplete ? "complete" : "some of it has no room");
		     RunSeconds(60.0f);
	     });
}

AUnit* FindUnit(const char* type)
{
	Toshi::TNodeList<AUnit>& list = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = list.Begin(); unit != list.End(); unit = unit->Next())
		if (!unit->IsDying() && _stricmp(unit->GetTypeInfo()->GetName(), type) == 0)
			return unit;
	return nullptr;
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
		GetState().ReturnToExactState(ARootState::m_sClass)->TransferControl(jpog::CreateDefaultState());
	}
	save.Deserialise();
	save.Destroy();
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
		     LeaveForMenu();
		     RunSeconds(1.0f);
		     StartPark();
		     RunSeconds(5.0f);
	     });
}

void PlayMission(int mission)
{
	const auto start = [&]
	{
		if (AMissionController::GetInstance()->IsMissionSiteB(mission))
		{
			g_bSiteB = true;
			StartEmptyPark();
			return;
		}
		jpog::ResetForNewGame();
		jpog::SetNewPark(false);
		AMissionController::GetInstance()->SetCurrentMission(mission);
		GetState().TransferControl(jpog::CreateDefaultState());
		RunSeconds(3.0f);
		Log("note", "state " + GetStateName());
	};
	Step("start", start);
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
	AMissionController& missions = *AMissionController::GetInstance();
	const std::size_t count = jpog::test::MissionAccess::GetStates(missions).size();
	// Everything that the script can do, also how the player wins and loses.
	for (std::size_t i = 0; i < count; ++i)
		Step("state " + std::to_string(i),
		     [&]
		     {
			     if (!missions.IsMissionRunning() || !jpog::HasGameController())
				     start();
			     const auto states = jpog::test::MissionAccess::GetStates(missions);
			     if (i >= states.size())
				     Finish("the script has other states now");
			     Log("note", states[i]->m_sName->GetString(0));
			     jpog::test::MissionAccess::SetState(missions, states[i]);
			     for (int j = 0; j < 4; ++j)
			     {
				     RunSeconds(1.0f);
				     Send(Commands::COMMAND_OK);
			     }
		     });
	Step("save and load",
	     [&]
	     {
		     if (!missions.IsMissionRunning() || !jpog::HasGameController())
			     start();
		     // The player can't save during the introduction.
		     const auto isInPark = [] { return GetState().GetClass().IsExactly(ADefaultState::m_sClass); };
		     for (int i = 0; i < 90 && !isInPark(); ++i)
		     {
			     Send(Commands::COMMAND_OK);
			     RunSeconds(1.0f);
		     }
		     if (!isInPark())
			     return Log("note", "not saved in " + GetStateName());
		     const std::string name = "mission" + std::to_string(mission);
		     Save(name.c_str(), false);
		     RunSeconds(1.0f);
		     Load(name.c_str(), true);
		     RunSeconds(20.0f);
	     });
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
	StartFullPark();
	using MakeState = std::function<ARootState*(AUnit&)>;
	const auto drive = [](AUnit& unit) -> ARootState* { return new ADriveVehicleState(jpog::GetUnitProxy(unit)); };
	const auto follow = [](AUnit& unit) -> ARootState* { return new AFollowState(jpog::GetUnitProxy(unit)); };
	const auto miniGame = [](int type)
	{
		return [type](AUnit& unit) -> ARootState* { return jpog::CreateMiniGameState(&unit, type, true); };
	};
	const std::tuple<const char*, const char*, MakeState> VEHICLES[] = {
	    {"follow a jeep", "jeep", follow},
	    {"follow a helicopter", "rgrcopt", follow},
	    {"drive a jeep", "jeep", drive},
	    {"fly a helicopter", "rgrcopt", drive},
	    {"ranger game", "rgrcopt", miniGame(AMiniGameController::MINI_GAME_RANGER_ATTACK)},
	    {"safari game", "jeep", miniGame(AMiniGameController::MINI_GAME_SAFARI)},
	    {"balloon game", "balloon", miniGame(AMiniGameController::MINI_GAME_BALLOON)}};
	for (const auto& [name, type, create] : VEHICLES)
		Step(name,
		     [&]
		     {
			     AUnit* unit = FindUnit(type);
			     if (unit == nullptr)
			     {
				     Log("note", "no unit");
				     return;
			     }
			     LookAt(GetPosition(*unit));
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

// Uses one unit of every type that is in a full park, and lets that run.
void PlayFullPark()
{
	StartFullPark();
	std::map<std::string, Toshi::TManagedPtr<AUnitProxy>> units;
	Step("find the units",
	     [&]
	     {
		     Toshi::TNodeList<AUnit>& list = AUnitManager::GetUnitManager()->GetUnitList();
		     for (AUnit* unit = list.Begin(); unit != list.End(); unit = unit->Next())
			     if (!unit->IsTree())
				     units.try_emplace(unit->GetTypeInfo()->GetName(), jpog::GetUnitProxy(*unit));
		     Log("note", std::to_string(units.size()) + " types, " + std::to_string(CountUnits()) + " units");
	     });
	for (const auto& [type, proxy] : units)
		if (proxy->GetUnit() && !proxy->GetUnit()->IsDying())
			Step(type + " used", [&] { UseUnit(*proxy->GetUnit()); });
	Step("ten minutes", [] { RunSeconds(600.0f); });
	Step("save and load",
	     []
	     {
		     Save("fullpark", false);
		     RunSeconds(1.0f);
		     Load("fullpark", true);
		     RunSeconds(60.0f);
	     });
}

// Every entry of a menu, chosen as the player does it.
class MenuPlayer : public AGameMenuState
{
public:
	using AGameMenuState::AGameMenuState;

	bool Choose(const char* command)
	{
		AGUIMenuItem* item = AGUISystem::GetGUISystem()->GetMenu()->FindItemByCommand(
		    Toshi::TSystem::GetCStringPool()->Get(command), true);
		if (item == nullptr)
			return false;
		DoMenuChange(item);
		RunSeconds(1.0f);
		if (DoMenuPreCommand(item))
			DoMenuCommand(item);
		return true;
	}
};

// Points at a place in the park and presses the button.
void PlaceAt(const TVector3& position)
{
	LookAt(position);
	Run(30); // until the camera is there
	Toshi::TVector2 pixels;
	jpog::ConvertToScreenCoords(*ACameraManager::GetCameraManager()->GetActiveCamera(), position, pixels);
	Toshi::TVector2 place;
	ACameraManager::GetCameraManager()->GetActiveCamera()->ConvertRenderScreenToGuiScreen(pixels, place);
	PointAt(static_cast<int>(place.x), static_cast<int>(place.y));
	Run(5);
	constexpr float CELL = 8.0f;
	const TVector3 target = jpog::GetTarget()->GetTargettedTerrain();
	if (std::fabs(target.x - position.x) > CELL || std::fabs(target.z - position.z) > CELL)
		Log("note", "points at " + std::to_string(target.x) + " " + std::to_string(target.z) + " instead of " +
		                std::to_string(position.x) + " " + std::to_string(position.z));
	Send(Commands::COMMAND_PLACE);
	Run(10);
}

bool ChooseInMenus(const char* command)
{
	auto* menu = new MenuPlayer;
	GetState().TransferControl(menu);
	RunSeconds(1.0f);
	return menu->Choose(command);
}

void PlayGameMenus()
{
	StartFullPark();
	for (const char* command : {"PaleoFlora",
	                            "ModernFlora",
	                            "Flatten",
	                            "Lake",
	                            "Mountain",
	                            "Demolish",
	                            "GotoSafari",
	                            "GotoParkEntrance",
	                            "GotoChopper",
	                            "BuildParkEntrance",
	                            "Dinopedia",
	                            "ADinoSummaryDialog",
	                            "AStructureSummaryDialog",
	                            "AResearchDialog",
	                            "AParkSafetyDialog",
	                            "AParkGuestbookDialog",
	                            "AParkFinanceDialog",
	                            "AHeadOfficePerformanceDialog",
	                            "AHeadOfficeObjectivesDialog",
	                            "AFossilMarketDialog",
	                            "AFossilHuntDialog",
	                            "AEntertainmentSummaryDialog",
	                            "ADNAInventoryDialog",
	                            "EmergencyOn",
	                            "EmergencyOff",
	                            "road",
	                            "fountn",
	                            "bin",
	                            "bench",
	                            "maintdep",
	                            "vent",
	                            "hventry",
	                            "viewplat",
	                            "bllnride",
	                            "safari",
	                            "welccntr",
	                            "shop",
	                            "kiosk",
	                            "picnic",
	                            "toilet",
	                            "hatchery",
	                            "herbfdsp",
	                            "carnfdsp",
	                            "lurebld",
	                            "wt1sct90",
	                            "wt2sct90",
	                            "wt3sct90",
	                            "rangerdp",
	                            "scamera",
	                            "abeacbld",
	                            "turret",
	                            "shelter",
	                            "StartMenu"})
		Step(command,
		     [&]
		     {
			     if (!ChooseInMenus(command))
				     Log("note", "not in the menus");
			     RunSeconds(2.0f);
			     Log("note", GetStateName());
			     for (const auto key : {Commands::COMMAND_PLACE, Commands::COMMAND_YES, Commands::COMMAND_OK})
				     Send(key);
			     RunSeconds(3.0f);
			     CloseAll();
		     });
}

// What the buttons of the windows do to one part of a unit or the park.
void UseAccessors(AAccessorTable* table, Toshi::TObject& object, const std::function<bool()>& exists,
                  const std::function<ARootState*()>& openWindow)
{
	if (table == nullptr)
		return;
	std::vector<ABaseAccessor*> accessors;
	for (int i = 0; i < table->GetAccessors().GetNumElements(); ++i)
		accessors.push_back(table->GetAccessors()[i]);
	for (ABaseAccessor* accessor : accessors)
	{
		PPropertyValue value;
		accessor->CallAccessGet(&object, value);
		for (const int change : {1, 1, 0, -1, -1})
		{
			bool canDecrease = false;
			bool canIncrease = false;
			accessor->CallAccessCanModify(&object, canDecrease, canIncrease);
			if (!(change < 0 ? canDecrease : change > 0 ? canIncrease : canDecrease || canIncrease))
				continue;
			Log("change", std::string(accessor->GetName()->GetString(0)) + " " + std::to_string(change));
			GetState().TransferControl(openWindow()); // some buttons close their window
			Run(5);
			accessor->CallAccessModify(&object, PPropertyValue(change));
			Run(20);
			if (!GetState().GetClass().IsExactly(ADefaultState::m_sClass))
			{
				Log("note", GetStateName());
				Send(Commands::COMMAND_YES);
				Send(Commands::COMMAND_OK);
				RunSeconds(1.0f);
				CloseAll();
			}
			if (!exists())
				return;
			accessor->CallAccessGet(&object, value);
		}
	}
}

void PlaySettings()
{
	StartPark();
	std::vector<Toshi::TManagedPtr<AUnitProxy>> units;
	for (const char* type : {"maintdep", "viewplat", "bllnride", "safari",   "welccntr", "shop",    "kiosk",
	                         "picnic",   "toilet",   "hatchery", "herbfdsp", "carnfdsp", "lurebld", "rangerdp",
	                         "scamera",  "abeacbld", "turret",   "shelter",  "visitor",  "brach",   "trex"})
		Step(std::string(type) + " built",
		     [&]
		     {
			     if (AUnit* unit = CreateUnit(type))
				     units.push_back(jpog::GetUnitProxy(*unit));
			     Run(30);
			     CloseAll();
		     });
	for (const Toshi::TManagedPtr<AUnitProxy>& proxy : units)
	{
		if (!proxy->GetUnit())
			continue;
		const std::string type = proxy->GetUnit()->GetTypeInfo()->GetName();
		Step(type + " settings",
		     [&]
		     {
			     const auto exists = [&] { return proxy->GetUnit() != nullptr && !proxy->GetUnit()->IsDying(); };
			     auto& unit = static_cast<AVisibleUnit&>(*proxy->GetUnit());
			     AAccessorCollection collection;
			     unit.FillAccessorCollection(collection);
			     for (const auto& [table, object] : collection.GetTables())
				     if (exists())
					     UseAccessors(table, *object, exists, [&] { return new AUnitInfoState(proxy); });
			     CloseAll();
		     });
	}
	const auto always = [] { return true; };
	Step("park settings",
	     [&]
	     {
		     UseAccessors(AParkManager::GetParkInfo()->GetAccessorTable(), *AParkManager::GetParkInfo(), always,
		                  [] { return new AParkManagerDialogState("AParkFinanceDialog"); });
	     });
	Step("open, close and emergency",
	     []
	     {
		     for (int i = 0; i < 2; ++i)
		     {
			     AParkManager::GetParkManager()->ToggleParkOpenClosed();
			     RunSeconds(20.0f);
			     AParkManager::GetParkManager()->ToggleParkEmergencyMode();
			     RunSeconds(20.0f);
		     }
	     });
}

// From the dig site to the hatched dinosaur, without cheats except for money.
void PlayScience()
{
	StartEmptyPark();
	AParkManager::GetPlayerInfo()->CheatGiveMoney(50'000'000);
	AFossilHuntManager& hunt = *AParkManager::GetFossilHuntManager();
	ADNAManager& dna = *AParkManager::GetDNAManager();
	Step("dig",
	     [&]
	     {
		     for (int i = 0; AFossilHuntGround* ground = hunt.GetHuntingGroundForIndex(i); ++i)
		     {
			     if (!ground->IsUnlocked())
				     ground->UnlockGround();
			     Toshi::TNodeList<AFossilHuntRegion>& sites = ground->GetDigSites();
			     for (AFossilHuntRegion* site = sites.Begin(); site != sites.End(); site = site->Next())
				     static_cast<AFossilHuntDigSite*>(site)->SetAllocatedTeams(1);
		     }
		     hunt.SetMaxTeams(50);
		     for (int i = 0; i < 20; ++i)
		     {
			     RunSeconds(30.0f);
			     while (dna.GetItemsStored().Count() > 0 && !dna.IsQueueFull())
				     dna.Sequence(dna.GetItemsStored().Begin());
			     if (dna.GetItemsStored().Count() > 1)
				     dna.Sell(dna.GetItemsStored().Last());
			     if (dna.GetItemsQueued().Count() > 1)
				     dna.MoveUp(dna.GetItemsQueued().Last());
		     }
		     Log("note", std::to_string(dna.GetItemsStored().Count()) + " fossils stored");
	     });
	Step("market",
	     [&]
	     {
		     for (int i = 0; i < 10; ++i)
		     {
			     dna.UpdateFossilMarket(6);
			     while (dna.GetMarketItems().Count() > 0 && !dna.IsStorageFull())
				     if (!dna.Purchase(dna.GetMarketItems().Begin()))
					     break;
			     while (dna.GetItemsStored().Count() > 0)
				     dna.Sell(dna.GetItemsStored().Begin());
			     RunSeconds(5.0f);
		     }
	     });
	Step("research",
	     [&]
	     {
		     AResearchManager& research = *AParkManager::GetResearchManager();
		     research.SetTeamSize(research.GetMaxTeamSize());
		     int count = 0;
		     for (; count < 200 && research.GetAvailableItems().Count() > 0; ++count)
		     {
			     AResearchItem* item = research.GetAvailableItems().Begin();
			     Log("research", item->GetName()->GetString(0));
			     research.StartResearch(item);
			     RunSeconds(2.0f);
			     research.GiveItem(item, true);
			     research.UpdateItems();
			     RunSeconds(1.0f);
			     CloseAll();
		     }
		     Log("note", std::to_string(count) + " items");
	     });
	Step("hatch",
	     [&]
	     {
		     dna.GetDinoList()->CheatGiveValidFullDNA();
		     auto& building = static_cast<AVisibleUnit&>(*CreateUnit("hatchery"));
		     auto* hatchery = static_cast<AHatcheryComponent*>(building.GetComponent(AHatcheryComponent::m_sClass));
		     hatchery->RefreshDinoType();
		     const int before = CountUnits();
		     for (int i = 0; i < hatchery->GetMaxDinoTypes(); ++i)
		     {
			     hatchery->ModifyCurrentDinoType(PPropertyValue(1));
			     hatchery->ModifyCurrentDinoNumber(PPropertyValue(1));
			     PPropertyValue isActive;
			     hatchery->GetActivateToggle(isActive);
			     hatchery->SetActivateToggle(PPropertyValue(true));
			     RunSeconds(60.0f);
		     }
		     Log("note", std::to_string(CountUnits() - before) + " new units");
	     });
}

// The depot is a part of a fence, as the game's menu builds it.
AVisibleUnit* BuildSafariDepot()
{
	for (int attempt = 0; attempt < 10; ++attempt)
	{
		FindPlace(); // leaves room for the fence
		const TVector3 place = FindPlace();
		const auto end = [&](float x)
		{ return TVector3(place.x + x, jpog::GetGroundHeight(place.x + x, place.z), place.z); };
		AParkManager::GetWallManager()->CreateWall(AWallManager::WALLSIZE_SMALL, end(-32.0f), end(32.0f), 1.0f);
		Run(10);
		GetState().TransferControl(new AWallAddonPlacementState(AWallManager::WALLADDON_SAFARI, "safari"));
		RunSeconds(0.5f);
		PlaceAt(place);
		CloseAll();
		if (AUnit* depot = FindUnit("safari"))
			return static_cast<AVisibleUnit*>(depot);
	}
	Log("fail", "no safari depot");
	return nullptr;
}

// The car's way, round a rectangle in front of the depot.
void BuildSafariWay(AVisibleUnit& depot)
{
	auto* safari = static_cast<AVisSafariComponent*>(depot.GetComponent(AVisSafariComponent::m_sClass));
	const Toshi::TVector2 start = safari->GetSafariStart();
	const TVector3 middle = GetPosition(depot);
	Toshi::TVector2 away(start.x - middle.x, start.y - middle.z);
	away.Normalise();
	const auto place = [&](float forward, float side)
	{
		const float x = start.x + away.x * forward - away.y * side;
		const float z = start.y + away.y * forward + away.x * side;
		return TVector3(x, jpog::GetGroundHeight(x, z), z);
	};
	constexpr float WIDTH = 32.0f;
	for (const float length : {48.0f, 80.0f, 32.0f})
	{
		GetState().TransferControl(new AUnitInfoState(jpog::GetUnitProxy(depot)));
		Run(10);
		safari->CreatePath(PPropertyValue(0));
		Run(10);
		PlaceAt(place(length, WIDTH));
		PlaceAt(place(2.0f * length, 0.0f));
		PlaceAt(place(length, -WIDTH));
		Send(Commands::COMMAND_DELETE);
		Run(10);
		PlaceAt(place(length, -WIDTH));
		PlaceAt(place(0.0f, 0.0f));
		const bool isComplete = !GetState().IsA(ASafariLayingState::m_sClass);
		CloseAll();
		if (isComplete)
			return Log("note", "the safari's way is complete");
	}
	Log("fail", "no way for the safari");
}

void BuildBalloonWay(AVisibleUnit& ride)
{
	auto* balloon = static_cast<AVisBalloonComponent*>(ride.GetComponent(AVisBalloonComponent::m_sClass));
	const TVector3 position = GetPosition(ride);
	GetState().TransferControl(new AUnitInfoState(jpog::GetUnitProxy(ride)));
	Run(10);
	balloon->RunPostCreatedGameState();
	Run(10);
	if (GetState().IsA(AMessagePopupState::m_sClass)) // it explains what to do
		Send(Commands::COMMAND_BACK);
	Run(10);
	for (const float distance : {60.0f, 120.0f, 180.0f})
	{
		const float x = position.x + distance;
		PlaceAt(TVector3(x, jpog::GetGroundHeight(x, position.z), position.z));
	}
	Send(Commands::COMMAND_DELETE);
	Send(Commands::COMMAND_FINISH);
	Run(10);
	Run(10);
	Log(GetState().IsA(ABalloonWaypointState::m_sClass) ? "fail" : "note",
	    "the balloon's way ends in " + GetStateName());
	CloseAll();
}

// The ways of the rides, also through a fence.
void PlayRides()
{
	StartPark();
	Step("safari",
	     []
	     {
		     AVisibleUnit* depot = BuildSafariDepot();
		     if (depot == nullptr)
			     return;
		     BuildSafariWay(*depot);
		     RunSeconds(120.0f);
	     });
	Step("balloon",
	     [&]
	     {
		     auto& ride = static_cast<AVisibleUnit&>(*CreateUnit("bllnride"));
		     BuildBalloonWay(ride);
		     RunSeconds(120.0f);
		     auto* balloon = static_cast<AVisBalloonComponent*>(ride.GetComponent(AVisBalloonComponent::m_sClass));
		     balloon->StartCrash(true);
		     RunSeconds(60.0f);
	     });
}

// The states that only a unit, a mission or the end of the game begins.
void PlayViews()
{
	StartPark();
	Step("a small park", CreateSmallPark);
	AUnit* camera = CreateUnit("scamera");
	AUnit* turret = CreateUnit("turret");
	AUnit* dinosaur = CreateUnit("trex");
	const std::pair<const char*, std::function<ARootState*()>> VIEWS[] = {
	    {"security camera", [&] { return new ASecurityCameraState(camera); }},
	    {"turret", [&] { return new ATurretControlState(turret); }},
	    {"building's camera", [&] { return new ABuildingCamState(turret); }},
	    {"selection", [&] { return new ASelectState(jpog::GetUnitProxy(*dinosaur)); }},
	    {"move a dinosaur", [&] { return new ADinoMoveState(static_cast<AUnitDinosaur*>(dinosaur)); }},
	    {"lure", [] { return new AArtifactPlacementState(AArtifactPlacementState::ARTIFACT_CARNIVORE_LURE); }},
	    {"other lure", [] { return new AArtifactPlacementState(AArtifactPlacementState::ARTIFACT_HERBIVORE_LURE); }},
	    {"bin", [] { return new ARoadAddonPlacementState("bin"); }},
	    {"vent", [] { return new AWallAddonPlacementState(AWallManager::WALLADDON_VENT, "vent"); }},
	    {"start menu", [] { return new AStartMenuState; }},
	    {"load", [] { return ALoadSaveState::CreateState(ALoadSaveState::MODE_LOAD | ALoadSaveState::MODE_IN_PARK); }},
	    {"save", [] { return ALoadSaveState::CreateState(ALoadSaveState::MODE_SAVE | ALoadSaveState::MODE_IN_PARK); }},
	    {"options", [] { return new AModalDialogState(&AWindowsOptionsDialog::m_sClass); }},
	    {"credits", [] { return new ACreditsState("FrontEndCredits1"); }},
	    {"lost controller", [] { return new ALostControllerState; }},
	    {"dissolve", [] { return new ADissolveState; }}};
	for (const auto& [name, create] : VIEWS)
		Step(name,
		     [&]
		     {
			     GetState().TransferControl(create());
			     RunSeconds(2.0f);
			     const std::string state = GetStateName();
			     for (const auto command : {Commands::COMMAND_ROTATE_RIGHT, Commands::COMMAND_SHOOT,
			                                Commands::COMMAND_PLACE, Commands::COMMAND_SELECT, Commands::COMMAND_OK})
				     if (GetStateName() == state)
				     {
					     Send(command);
					     RunSeconds(2.0f);
				     }
			     CloseAll();
		     });
	Step("end of the game",
	     []
	     {
		     GetState().TransferControl(new AEndGamePopupState(AEndGamePopupState::REASON_WITH_MESSAGE));
		     RunSeconds(3.0f);
		     Send(Commands::COMMAND_OK);
		     RunSeconds(10.0f);
		     Log("note", GetStateName());
	     });
}

// Every button, slider and list, with the mouse.
constexpr int CLICK_PARTS = 6; // play_game.py starts them all

// One of CLICK_PARTS games, because it takes long.
void PlayClicks(int part)
{
	int count = 0;
	const auto step = [&](const std::string& name, const std::function<void()>& action)
	{
		if (count++ % CLICK_PARTS == part)
			Step(name, action);
	};
	const auto close = []
	{
		if (!jpog::HasGameController())
			Finish("the park ended");
		for (const auto answer : {Commands::COMMAND_YES, Commands::COMMAND_OK})
			if (GetState().IsA(AMessagePopupState::m_sClass))
				Send(answer);
		RunSeconds(0.5f);
		CloseAll();
	};
	StartFullPark();
	for (const Toshi::TClass* dialog : GetParkDialogs())
		step(std::string(dialog->GetName()), [&] { ClickEverything([&] { OpenDialog(*dialog); }, close); });
	step("in the park", [&] { ClickEverything([] { Run(5); }, close); });
	for (const char* type :
	     {"maintdep", "viewplat", "bllnride", "safari", "welccntr", "shop", "kiosk", "toilet", "hatchery", "herbfdsp",
	      "carnfdsp", "lurebld", "rangerdp", "scamera", "turret", "shelter", "visitor", "brach", "trex"})
		step(std::string("window of ") + type,
		     [&]
		     {
			     AUnit* unit = FindUnit(type);
			     if (unit == nullptr)
				     unit = CreateUnit(type);
			     if (unit == nullptr)
				     return Log("note", "none");
			     ClickEverything(
			         [&]
			         {
				         if (unit == nullptr)
					         return;
				         const Toshi::TManagedPtr<AUnitProxy> proxy = jpog::GetUnitProxy(*unit);
				         GetState().TransferControl(new AUnitInfoState(proxy));
				         RunSeconds(1.0f);
			         },
			         [&]
			         {
				         close();
				         unit = FindUnit(type); // a button can sell or kill it
				         if (unit == nullptr)
					         unit = CreateUnit(type);
			         });
		     });
}

// The same before a game.
void PlayMenuClicks()
{
	const auto close = [] { LeaveForMenu(); };
	const std::pair<const char*, std::function<ARootState*()>> WINDOWS[] = {
	    {"missions", [] { return jpog::CreateScenarioState(true); }},
	    {"exercises", [] { return jpog::CreateScenarioState(false); }},
	    {"island", [] { return new AFrontEndNewGameState(false); }},
	    {"site b", [] { return new AFrontEndNewGameState(true); }},
	    {"load", [] { return ALoadSaveState::CreateState(ALoadSaveState::MODE_LOAD); }},
	    {"dinopedia", [] { return new ADinopediaState(); }},
	    {"options", [] { return new AFrontEndOptionsState(&AWindowsOptionsDialog::m_sClass); }},
	    {"controls",
	     [] { return new AFrontEndOptionsState(Toshi::TClass::Find("AWindowsControlsOptionsDialog", nullptr)); }},
	    {"sound", [] { return new AFrontEndOptionsState(Toshi::TClass::Find("AWindowsSoundOptionsDialog", nullptr)); }},
	    {"video",
	     [] { return new AFrontEndOptionsState(Toshi::TClass::Find("AWindowsVideoOptionsDialog", nullptr)); }}};
	Step("main menu", [&] { ClickEverything([] { RunSeconds(1.0f); }, close); });
	for (const auto& [name, create] : WINDOWS)
		Step(name,
		     [&]
		     {
			     ClickEverything(
			         [&]
			         {
				         GetState().TransferControl(create());
				         RunSeconds(1.0f);
			         },
			         close);
		     });
}

// A player who clicks and presses at random.
void PlayAtRandom()
{
	StartPark();
	Step("a small park", CreateSmallPark);
	Toshi::TInputDevice& mouse = FindDevice(Toshi::TInputDeviceMouse::m_sClass);
	Toshi::TInputDevice& keyboard = FindDevice(Toshi::TInputDeviceKeyboard::m_sClass);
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
					     Press(keyboard, KEYBOARD + KEYS[Random(static_cast<int>(std::size(KEYS)))]);
				     else
					     Press(mouse, Random(5) == 0 ? Toshi::TInputDeviceMouse::BUTTON_1 + 1
					                                 : Toshi::TInputDeviceMouse::BUTTON_1);
				     Run(3);
			     }
			     Log("note", "state " + GetStateName());
		     });
}

void Play(std::string scenario)
{
	constexpr std::string_view SITE_B = "siteb-";
	g_bSiteB = scenario.starts_with(SITE_B);
	if (g_bSiteB)
		scenario.erase(0, SITE_B.size());
	OpenMenu();
	if (GetState().IsA(AFrontEndSplashState::m_sClass))
		Finish("stuck in the intro");
	if (scenario == "menus")
		PlayMenus();
	else if (scenario == "commands")
		PlayCommands();
	else if (scenario.starts_with("clicks"))
		PlayClicks(std::stoi(scenario.substr(6)));
	else if (scenario == "menuclicks")
		PlayMenuClicks();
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
	else if (scenario == "park")
		PlayFullPark();
	else if (scenario == "gamemenus")
		PlayGameMenus();
	else if (scenario == "settings")
		PlaySettings();
	else if (scenario == "science")
		PlayScience();
	else if (scenario == "rides")
		PlayRides();
	else if (scenario == "views")
		PlayViews();
	else if (scenario == "vehicles")
		PlayVehicles();
	else if (scenario == "random")
		PlayAtRandom();
	else if (scenario.starts_with("mission"))
		PlayMission(std::atoi(scenario.c_str() + std::strlen("mission")));
	else if (!PlayFeature(scenario))
		Finish("unknown scenario");
}

} // namespace jpog::play

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	using namespace jpog::play;
	if (jpog::GetCrashToReport())
		return 0; // the runner reads the report
	if (__argc < 4 || fopen_s(&g_pLog, __argv[2], "a") != 0)
		return 2;
	g_oRandom.seed(static_cast<unsigned int>(std::atoi(__argv[3])));
	std::istringstream skipped(__argc > 4 ? __argv[4] : "");
	for (std::string step; std::getline(skipped, step, ',');)
		g_aSkipped.insert(step);
	jpog::InstallCrashHandler();
	HideWindows();
	if (!MuteSound())
		return 4;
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
