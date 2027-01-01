#include "game/AMission.h"

#include "game/AGUICommands.h"
#include "game/AGUIMenu.h"
#include "game/AGUISystem.h"
#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/APositionArrow.h"
#include "game/ASafariSteer.h"
#include "game/ASaveData.h"
#include "game/AUnit.h"
#include "game/AUnitManager.h"
#include "game/GameKernel.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/kernel/strings/TWStringPool.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS_WITH_VERSION(AMission, Toshi::TObject, 0x30000)

namespace
{

constexpr auto RESTART = static_cast<AGUICommands::eSimJPCommandEnum>(0x14);
constexpr int TIMER_MARGIN = 30; // under the edge of the screen

} // namespace

AMission::AMission(bool hasResumed) : m_bHasResumed(hasResumed)
{
	// The original leaves these unset.
	for (float& timer : m_afTimers)
		timer = 0.0f;
	m_fMissionTimerEnd = 0.0f;
	for (AGUIMenuItem*& item : m_apMenuItems)
		item = nullptr;
}

AMission::~AMission()
{
	if (AGUISystem* gui = AGUISystem::GetGUISystem()) // the original doesn't check it
		gui->RemoveHudElement(&m_oMissionTimer);
	delete m_pArrow;
}

bool AMission::Create(AMissionFSM* machine)
{
	m_pMachine = machine;
	m_oVariables.SetNumParams(machine->m_iNumVariables);
	machine->m_oSetup.Update(this);
	m_pState = machine->m_oStates.Begin();

	AGUISystem& gui = *AGUISystem::GetGUISystem();
	m_oMissionTimer.Init();
	gui.AddHudElement(&m_oMissionTimer);
	m_oMissionTimer.SetPosition(gui.GetScreen()->GetWidth() / 2 - m_oMissionTimer.GetWidth() / 2,
	                            AGUISystem::SCREEN_MARGIN_TOP + TIMER_MARGIN);
	m_oMissionTimer.SetFormat(ATimeLeftHudElement::FORMAT_MINUTES_HUNDREDTHS);
	m_oMissionTimer.SetVisible(false);
	m_oMissionTimer.SetEnabled(false);
	m_oControllerListener.Connect(&AParkManager::GetMiniGameController()->GetEventEmitter(), this,
	                              OnMiniGameControllerEvent, 0);
	m_pArrow = new APositionArrow;

	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	m_oPhotoStates.Insert(pool.Get("Drinking"), APhotoAlbum::DINO_IMAGE_DRINKING);
	m_oPhotoStates.Insert(pool.Get("Eating"), APhotoAlbum::DINO_IMAGE_EATING);
	m_oPhotoStates.Insert(pool.Get("Violent"), APhotoAlbum::DINO_IMAGE_VIOLENT);
	m_oPhotoStates.Insert(pool.Get("Playing"), APhotoAlbum::DINO_IMAGE_PLAYING);
	m_oPhotoStates.Insert(pool.Get("Hunting"), APhotoAlbum::DINO_IMAGE_HUNTING);
	m_oPhotoStates.Insert(pool.Get("Sleeping"), APhotoAlbum::DINO_IMAGE_SLEEPING);
	m_oPhotoStates.Insert(pool.Get("Idle"), APhotoAlbum::DINO_IMAGE_IDLE);

	static const char* const s_aszMenuItems[] = {"ParkManager_Build",
	                                             "ParkManager_Manager",
	                                             "ParkManager_Dinosaurs",
	                                             "ParkManager_Actions",
	                                             "Build",
	                                             "Manager",
	                                             "Dinosaurs",
	                                             "Actions"};
	AGUIMenu* menu = gui.GetMenu();
	for (int i = 0; i < 8; ++i)
		m_apMenuItems[i] = menu->FindItemByCommand(pool.Get(s_aszMenuItems[i]), true);
	return true;
}

bool AMission::Update()
{
	m_pState = m_pState->Update(this);
	const float deltaTime = jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	const float timeLeft = m_fMissionTimerEnd - AParkManager::GetParkTime()->GetTotalParkTime();
	m_oMissionTimer.SetTime(timeLeft > 0.0f ? timeLeft : 0.0f);
	m_oMissionTimer.Update(deltaTime);
	for (float& timer : m_afTimers)
		timer -= deltaTime;
	if (m_pArrow->IsVisible())
	{
		m_pArrow->Update(deltaTime);
		m_pArrow->Render();
	}
	if (m_bIsHintVisible && !m_oCurrentHint.IsOver())
		ShowHint(*m_oCurrentHint);
	return true;
}

bool AMission::IsSerialiseable()
{
	return true;
}

bool AMission::IsVictorious()
{
	return m_pState == m_pMachine->m_pFinal;
}

bool AMission::Serialise(ASaveData& data)
{
	AUnitManager& units = *AUnitManager::GetUnitManager();
	data.PutValue("MissionState", m_pState->m_pSaveState->m_sName);
	data.PutValue("MissionFlags", m_uiFlags);
	data.PutValue("Resumed", m_bHasResumed);
	const int timers = TIMER_COUNT;
	data.PutValue("NumTimers", timers);
	data.PutValue("TimerArray", m_afTimers, timers);
	data.PutValue("MissionTimer", m_fMissionTimerEnd);
	data.PutValue("EndReason", m_iEndReason);
	data.PutValue("CurrentMiniGameParamList", m_iMiniGameParamList);
	units.SerialiseUnitProxy(data, m_pRadarTarget);
	data.PutValue("HasRadarDestTarget", m_bHasRadarTarget);
	units.SerialiseUnitProxy(data, m_pMiniGameUnit);
	m_oVariables.Serialise(data);
	data.PutValue("EnabledHints", m_uiEnabledHints);
	data.PutValue("HintVisible", m_bIsHintVisible);
	return true;
}

bool AMission::Deserialise(ASaveData& data)
{
	AUnitManager& units = *AUnitManager::GetUnitManager();
	TPCString name;
	data.GetValue("MissionState", name);
	m_pState = nullptr;
	for (AMissionFSMState* state = m_pMachine->m_oStates.Begin(); state != m_pMachine->m_oStates.End();
	     state = state->Next())
	{
		if (state->m_sName == name)
		{
			m_pState = state;
			break;
		}
	}
	data.GetValue("MissionFlags", m_uiFlags);
	const unsigned int version = data.GetClassVersionMajor(m_sClass);
	if (version > 1)
	{
		// Quirk `mission-resumed`: the mission stays as it was made.
		bool hasResumed = false;
		data.GetValue("Resumed", hasResumed);
		int timers = 0;
		data.GetValue("NumTimers", timers);
		data.GetValue("TimerArray", m_afTimers, timers < TIMER_COUNT ? timers : TIMER_COUNT); // not checked originally
		data.GetValue("MissionTimer", m_fMissionTimerEnd);
		data.GetValue("EndReason", m_iEndReason);
		data.GetValue("CurrentMiniGameParamList", m_iMiniGameParamList);
		units.DeserialiseUnitProxy(data, m_pRadarTarget);
		data.GetValue("HasRadarDestTarget", m_bHasRadarTarget);
		units.DeserialiseUnitProxy(data, m_pMiniGameUnit);
	}
	m_oVariables.Deserialise(data);
	if (version > 2)
	{
		data.GetValue("EnabledHints", m_uiEnabledHints);
		data.GetValue("HintVisible", m_bIsHintVisible);
	}
	return true;
}

int jpog::MissionHelpers::GetVarInt(const AParams& arguments, int index, const AParams& variables)
{
	return variables.GetParam(arguments.GetParam(index).GetInt32()).GetInt32();
}

float jpog::MissionHelpers::GetVarFloat(const AParams& arguments, int index, const AParams& variables)
{
	return variables.GetParam(arguments.GetParam(index).GetInt32()).GetFloat();
}

// The result goes into the variable of argument 0, the limits are the arguments 1 and 2.
AParam AMission::GetRandomFloat(const AParams& arguments, AParams& variables)
{
	const float random = jpog::GetGameRandom().GetFloat();
	const float min = arguments.GetParam(1).GetFloat();
	const float range = (arguments.GetParam(2).GetFloat() - min) * random;
	variables.SetParam(arguments.GetParam(0).GetInt32(), min + range);
	return true;
}

AParam AMission::GetRandomInt(const AParams& arguments, AParams& variables)
{
	const int value =
	    jpog::GetGameRandom().GetInt(arguments.GetParam(1).GetInt32(), arguments.GetParam(2).GetInt32() + 1);
	variables.SetParam(arguments.GetParam(0).GetInt32(), value);
	return true;
}

// These do nothing for a variable that isn't a number.
AParam AMission::AddImm(const AParams& arguments, AParams& variables)
{
	const int index = arguments.GetParam(0).GetInt32();
	const AParam& variable = variables.GetParam(index);
	const AParam& value = arguments.GetParam(1);
	if (variable.GetType() == PARAM_INT)
		variables.SetParam(index, variable.GetInt32() + value.GetInt32());
	else if (variable.GetType() == PARAM_FLOAT)
		variables.SetParam(index, value.GetFloat() + variable.GetFloat());
	return true;
}

AParam AMission::Sub(const AParams& arguments, AParams& variables)
{
	const AParam& variable = variables.GetParam(arguments.GetParam(0).GetInt32());
	const AParam& other = variables.GetParam(arguments.GetParam(1).GetInt32());
	if (variable.GetType() == PARAM_INT)
		return variable.GetInt32() - other.GetInt32();
	if (variable.GetType() == PARAM_FLOAT)
		return variable.GetFloat() - other.GetFloat();
	return 0;
}

AParam AMission::SubImm(const AParams& arguments, AParams& variables)
{
	const int index = arguments.GetParam(0).GetInt32();
	const AParam& variable = variables.GetParam(index);
	const AParam& value = arguments.GetParam(1);
	if (variable.GetType() == PARAM_INT)
		variables.SetParam(index, variable.GetInt32() - value.GetInt32());
	else if (variable.GetType() == PARAM_FLOAT)
		variables.SetParam(index, variable.GetFloat() - value.GetFloat());
	return true;
}

AParam AMission::SubVarFromVar(const AParams& arguments, AParams& variables)
{
	const int index = arguments.GetParam(0).GetInt32();
	const AParam& variable = variables.GetParam(index);
	const AParam& other = variables.GetParam(arguments.GetParam(1).GetInt32());
	if (variable.GetType() == PARAM_INT)
		variables.SetParam(index, variable.GetInt32() - other.GetInt32());
	else if (variable.GetType() == PARAM_FLOAT)
		variables.SetParam(index, variable.GetFloat() - other.GetFloat());
	return true;
}

AParam AMission::Clip(const AParams& arguments, AParams& variables)
{
	const int index = arguments.GetParam(0).GetInt32();
	const AParam& variable = variables.GetParam(index);
	if (variable.GetType() == PARAM_INT)
	{
		int value = variable.GetInt32();
		Toshi::TMath::Clip(value, arguments.GetParam(1).GetInt32(), arguments.GetParam(2).GetInt32());
		variables.SetParam(index, value);
	}
	else if (variable.GetType() == PARAM_FLOAT)
	{
		float value = variable.GetFloat();
		Toshi::TMath::Clip(value, arguments.GetParam(1).GetFloat(), arguments.GetParam(2).GetFloat());
		variables.SetParam(index, value);
	}
	return true;
}

void AMission::ParamToPropertyValue(const AParam& param, PPropertyValue& value) const
{
	switch (param.GetType())
	{
	case PARAM_BOOL:
		value.SetBoolean(param.GetBool());
		break;
	case PARAM_INT:
		value.SetInteger(param.GetInt32());
		break;
	case PARAM_FLOAT:
		value.SetFloat(param.GetFloat());
		break;
	case PARAM_CSTRING:
		value.SetTPCString(TSystem::GetCStringPool()->Get(param.GetString()));
		break;
	case PARAM_WSTRING:
		value.SetTPWString(TSystem::GetWStringPool()->Get(param.GetWString()));
		break;
	case PARAM_POOLED_CSTRING:
		value.SetTPCString(param.GetTPCString());
		break;
	case PARAM_LSTRING:
		value.SetTLString(param.GetTLString());
		break;
	default:
		value.SetUndef();
		break;
	}
}

// Leaves the text as it is for the other types.
void AMission::ParamToString(const AParam& param, Toshi::TWString& text) const
{
	if (param.GetType() == PARAM_INT)
		text.Format(Toshi::TWString("%d").GetString(0), param.GetInt32());
	else if (param.GetType() == PARAM_FLOAT)
		text.Format(Toshi::TWString("%f").GetString(0), static_cast<double>(param.GetFloat()));
	else if (param.GetType() == PARAM_CSTRING)
		text = param.GetString().GetString(0);
}

AUnit* AMission::FindUnit(const TPCString& type) const
{
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && type.GetCString().CompareNoCase(unit->GetTypeInfo()->GetName(), -1) == 0)
			return unit;
	}
	return nullptr;
}

bool AMission::OnHelpInfo(AMission* mission, AMessagePopupState* popup, AMessagePopupState::ResponseEvent* event)
{
	if (mission->m_uiFlags & FLAG_DIALOG_OPEN)
		mission->m_uiFlags = (mission->m_uiFlags & ~static_cast<unsigned int>(FLAG_DIALOG_OPEN)) | FLAG_DIALOG_CLOSED;
	const AGUICommands::eSimJPCommandEnum command = event->m_eCommand;
	popup->RemoveSelf();
	if (command == RESTART)
		AMissionController::GetInstance()->RestartCurrentMission();
	return false;
}

bool AMission::OnTransitionEnd(AMission* mission, ADissolveState*, ADissolveState::ADissolveEvent* event)
{
	if ((mission->m_uiFlags & FLAG_TRANSITION_RUNNING) &&
	    event->m_eType == ADissolveState::ADissolveEvent::DISSOLVE_END)
		mission->m_uiFlags =
		    (mission->m_uiFlags & ~static_cast<unsigned int>(FLAG_TRANSITION_RUNNING)) | FLAG_TRANSITION_ENDED;
	return true;
}

bool AMission::OnDissolveEnd(AMission* mission, ADissolveState*, ADissolveState::ADissolveEvent* event)
{
	if (event->m_eType == ADissolveState::ADissolveEvent::DISSOLVE_END)
		mission->m_uiFlags =
		    (mission->m_uiFlags & ~static_cast<unsigned int>(FLAG_RESPAWN_RUNNING)) | FLAG_RESPAWN_ENDED;
	return true;
}

bool AMission::OnCloseGameDialog(AMission* mission, AGameDialog*, AGameDialog::DialogEvent* event)
{
	if (event->m_eType == AGameDialog::DialogEvent::DEACTIVATED && (mission->m_uiFlags & FLAG_DIALOG_OPEN))
		mission->m_uiFlags = (mission->m_uiFlags & ~static_cast<unsigned int>(FLAG_DIALOG_OPEN)) | FLAG_DIALOG_CLOSED;
	return true;
}

bool AMission::OnMiniGameControllerEvent(AMission* mission, AMiniGameController*,
                                         AMiniGameController::MiniGameControllerEvent* event)
{
	if (event->m_eType != AMiniGameController::MiniGameControllerEvent::MINI_GAME_CREATED)
		return true;
	AMiniGameState& state = *event->m_pState;
	mission->m_oMiniGameListener.Disconnect();
	mission->m_oMiniGameListener.Connect(&state.GetMiniGameEvent(), mission, OnMiniGameEvent, 0);
	mission->m_oSteerListener.Disconnect();
	mission->m_oSteerListener.Connect(&state.GetOwner()->GetSteer().GetSteerEvent(), mission, OnSteerEvent, 0);
	if (mission->m_bHasRadarTarget)
		state.SetGenericDestinationTarget(mission->m_pRadarTarget);
	return true;
}

bool AMission::OnMiniGameEvent(AMission* mission, AMiniGameState*, AMiniGameState::MiniGameEvent* event)
{
	if (event->m_eType == AMiniGameState::MiniGameEvent::MINI_GAME_ENDED)
	{
		mission->m_uiFlags |= FLAG_MINI_GAME_ENDED;
		mission->m_oMiniGameListener.Disconnect();
	}
	return true;
}

bool AMission::OnSteerEvent(AMission* mission, ASteer*, ASteer::SteerEvent* event)
{
	if (event->m_eType == ASteer::SteerEvent::BACK_AT_DEPOT)
		mission->m_uiFlags |= FLAG_SAFARI_RETURNED;
	else if (event->m_eType == ASteer::SteerEvent::JEEP_DESTROYED)
		mission->m_uiFlags |= FLAG_MINI_GAME_UNIT_DESTROYED;
	return true;
}
