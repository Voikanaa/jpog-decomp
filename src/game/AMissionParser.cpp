#include "game/AMissionParser.h"

#include "game/AMissionController.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using jpog::MissionArgument;
using jpog::MissionStateName;
using jpog::MissionTarget;
using jpog::MissionVariable;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TSystem;

namespace jpog
{

// Lines that become an action of the start.
struct MissionScript
{
	static AMissionFSMAction* AddSetupAction(AMissionParser& parser, const char* function,
	                                         int arguments); // null if there is no such function
	static bool ParseNames(AMissionParser& parser, const char* line, const char* function);
	static bool ParseTexts(AMissionParser& parser, AParams& arguments, int first,
	                       int& read); // up to three texts or numbers
};

} // namespace jpog

JPOG_DEFINE_CLASS(AMissionParser, AParser)

namespace
{

// Functions that only the parser calls (AMissionController::RegisterInternalFunctions, AMission).
constexpr const char* GET_VARIABLE = "SysInternalGetParamVarFn";
constexpr const char* GET_VALUE = "SysInternalGetParamOneFn";

constexpr int MAX_TEXTS = 3;

const TCString s_sBudget("budget");
const TCString s_sSaveState("savestate");
const TCString s_sObjectives("objectives");
const TCString s_sGiveResearch("giveresearch");
const TCString s_sUnknownInfo("unknown");

const TCString s_sDNAAcquisition("DNA Acquisition");
const TCString s_sEconomy("Economy");
const TCString s_sVisitorPool("Visitor Pool");
const TCString s_sCorporateSystem("Corporate System");
const TCString s_sBuildMenu("Build Menu");
const TCString s_sEnclosureAnalyser("Enclosure Analyser");
const TCString s_sMail("Mail");
const TCString s_sUnknownSystem("Unknown");

} // namespace

// The original leaves these unset.
AMissionParser::AMissionParser() : m_pMachine(nullptr), m_pState(nullptr), m_pController(nullptr)
{
}

AMissionParser::~AMissionParser() = default;

bool AMissionParser::LoadMissionFile(AMissionController* controller, const TCString& path, AMissionFSM* machine)
{
	m_pController = controller;
	m_pMachine = machine;
	m_pState = nullptr;
	const auto deleteLists = [this]
	{
		m_oStateNames.DeleteAll();
		m_oTargets.DeleteAll();
		m_oArguments.DeleteAll();
		m_oVariables.DeleteAll();
	};
	deleteLists();
	machine->m_sPath = path.GetString(0);
	bool isLoaded = false;
	if (OpenFile(path))
	{
		isLoaded = ParseMission() && ResolveTransitions() && ResolveSaveStates();
		CloseFile();
	}
	deleteLists();
	return isLoaded;
}

bool AMissionParser::ParseMission()
{
	if (GetToken("mission", false))
	{
		if (!PeekToken("{"))
		{
			if (!GetTokenVarName())
				return false;
			m_pMachine->m_sName = m_szToken;
		}
		if (!GetToken("{", false))
			return false;

		static const struct
		{
			const char* line;
			bool (AMissionParser::*parse)();
		} s_aLines[] = {
		    {".info", &AMissionParser::ParseInfo},
		    {".systemactive", &AMissionParser::ParseSystemActive},
		    {".featuredisable", &AMissionParser::ParseFeatureDisable},
		    {".featureenable", &AMissionParser::ParseFeatureEnable},
		    {".researchcomplete", &AMissionParser::ParseResearchDisable},
		    {".maildisable", &AMissionParser::ParseMailDisable},
		    {".fossilsenable", &AMissionParser::ParseFossilsEnable},
		    {".misparam", &AMissionParser::ParseMisParam},
		    {".objparam", &AMissionParser::ParseObjParam},
		    {".var", &AMissionParser::ParseVars},
		};
		for (const auto& entry : s_aLines)
		{
			if (PeekToken(entry.line) && !(this->*entry.parse)())
				return false;
		}
		while (true)
		{
			if (PeekToken(".objhint"))
			{
				if (!ParseHintObj())
					return false;
			}
			else if (PeekToken(".hint"))
			{
				if (!ParseHint())
					return false;
			}
			else
			{
				break;
			}
		}
		while (!PeekToken("}"))
		{
			if (!ParseState())
				return false;
		}
		GetToken("}", false);
	}
	return m_pMachine->m_oStates.Count() != 0;
}

bool AMissionParser::ParseState()
{
	auto* name = new MissionStateName;
	m_pState = new AMissionFSMState;
	name->state = m_pState;
	m_oStateNames.InsertTail(name);
	if (PeekToken("final"))
	{
		GetToken("final", false);
		m_pMachine->m_pFinal = m_pState;
	}
	m_pMachine->m_oStates.InsertTail(m_pState);

	if (!GetToken("state", false))
		return false;
	if (!PeekToken("{"))
	{
		if (!GetTokenVarName())
			return false;
		name->name = m_szToken;
		m_pState->m_sName = TSystem::GetCStringPool()->Get(m_szToken);
	}
	if (!GetToken("{", false))
		return false;
	bool hasSaveState = false;
	while (!PeekToken("}"))
	{
		if (PeekToken("action"))
		{
			GetToken("action", false);
			if (!ParseAction(nullptr, nullptr))
				return false;
		}
		else if (PeekToken("transition"))
		{
			GetToken("transition", false);
			if (!ParseTransition())
				return false;
		}
		else if (PeekToken("spawn"))
		{
			GetToken("spawn", false);
			if (!ParseSpawn())
				return false;
		}
		else if (PeekToken("savestate"))
		{
			if (hasSaveState)
				return false;
			GetToken("savestate", false);
			if (!GetTokenVarName())
				return false;
			name->saveName = m_szToken;
			hasSaveState = true;
		}
		else if (!GetTokenVarName() || !ParseAssignment(nullptr))
		{
			return false;
		}
	}
	GetToken("}", false);
	if (!hasSaveState)
		name->saveName = name->name;
	return true;
}

bool AMissionParser::ParseAction(AMissionFSMAction* action, const char* name)
{
	m_oArguments.DeleteAll();
	if (!action)
	{
		action = new AMissionFSMAction;
		m_pState->m_oActions.InsertTail(action);
	}
	if (!name)
	{
		if (!GetTokenVarName())
			return false;
		name = m_szToken;
	}
	action->m_pFunction = m_pController->GetFunctionMap(name);
	if (!action->m_pFunction)
		return false;

	const auto parseArgument = [this]
	{
		auto* argument = new MissionArgument;
		m_oArguments.InsertTail(argument);
		unsigned int kind;
		return ParseArgument(argument->value, kind, false);
	};
	if (!GetToken("(", false))
		return false;
	if (!PeekToken(")"))
	{
		if (!parseArgument())
			return false;
		while (PeekToken(","))
		{
			GetToken(",", false);
			if (!parseArgument())
				return false;
		}
	}
	if (!GetToken(")", false))
		return false;

	action->m_oArguments.SetNumParams(m_oArguments.Count());
	int index = 0;
	for (MissionArgument* argument = m_oArguments.Begin(); argument != m_oArguments.End(); argument = argument->Next())
		action->m_oArguments.SetParam(index++, argument->value);
	return true;
}

bool AMissionParser::ParseTransition()
{
	auto* transition = new AMissionFSMTransition;
	m_pState->m_oActions.InsertTail(transition);
	if (!PeekToken("{"))
	{
		if (!GetTokenVarName())
			return false;
		if (PeekToken("("))
		{
			const TCString name(m_szToken);
			if (!ParseAction(transition, name.GetString(0)))
				return false;
		}
		else
		{
			transition->m_pFunction = m_pController->GetFunctionMap(GET_VARIABLE);
			if (!transition->m_pFunction)
				return false;
			const int variable = GetVarIndex(m_szToken);
			if (variable < 0)
				return false;
			transition->m_oArguments.SetNumParams(1);
			transition->m_oArguments.SetParam(0, variable);
		}

		AParam second;
		const char* function = GET_VALUE;
		if (PeekToken("{"))
		{
			transition->m_fnCompare = &AParam::operator==;
			second = true;
		}
		else
		{
			// In this order, as "<" is also the start of "<=".
			static const struct
			{
				const char* token;
				AMissionFSMTransition::Compare compare;
			} s_aComparisons[] = {{"==", &AParam::operator== },
			                       {"!=", &AParam::operator!= },
			                        {"<=", &AParam::operator<= },
			                         {"<", &AParam::operator<},
			                          {">=", &AParam::operator>= },
			                           { ">",
				                         &AParam::operator> },
			                          };
			for (const auto& comparison : s_aComparisons)
			{
				if (PeekToken(comparison.token))
				{
					transition->m_fnCompare = comparison.compare;
					GetToken(comparison.token, false);
					break;
				}
			}
			unsigned int kind;
			if (!transition->m_fnCompare || !ParseArgument(second, kind, false))
				return false;
			if (kind & ARGUMENT_VARIABLE)
				function = GET_VARIABLE;
		}
		transition->m_pSecondFunction = m_pController->GetFunctionMap(function);
		if (!transition->m_pSecondFunction)
			return false;
		transition->m_oSecondArguments.SetNumParams(1);
		transition->m_oSecondArguments.SetParam(0, second);
	}

	if (!GetToken("{", false))
		return false;
	while (!PeekToken("goto") && !PeekToken("direct"))
	{
		if (PeekToken("action"))
		{
			GetToken("action", false);
			auto* action = new AMissionFSMAction;
			transition->m_oActions.InsertTail(action);
			// The original also deletes the action if this fails, but leaves it in the list.
			if (!ParseAction(action, nullptr))
				return false;
		}
		else
		{
			AMissionFSMAction* action = nullptr;
			if (!GetTokenVarName() || !ParseAssignment(&action))
				return false;
			transition->m_oActions.InsertTail(action);
		}
	}
	if (PeekToken("direct"))
	{
		GetToken("direct", false);
		transition->m_uiFlags |= AMissionFSMAction::FLAG_DIRECT;
	}
	if (!GetToken("goto", false) || !GetTokenVarName())
		return false;

	auto* target = new MissionTarget;
	target->transition = transition;
	target->name = m_szToken;
	if (!GetToken("}", false))
	{
		delete target; // the original leaks it
		return false;
	}
	m_oTargets.InsertTail(target);
	return true;
}

bool AMissionParser::ParseAssignment(AMissionFSMAction** action)
{
	const int variable = GetVarIndex(m_szToken);
	if (variable < 0 || !GetToken("=", false))
		return false;
	AParam value;
	unsigned int kind;
	if (!ParseArgument(value, kind, true))
		return false;

	const auto add = [this, action](AMissionFSMAction* assignment)
	{
		if (action)
			*action = assignment;
		else
			m_pState->m_oActions.InsertTail(assignment);
	};
	if (kind & ARGUMENT_VARIABLE)
	{
		const int source = value.GetInt32();
		if (source == variable)
			return false;
		auto* assignment = new AMissionFSMAssignFromVar;
		assignment->m_iVariable = variable;
		assignment->m_iSource = source;
		add(assignment);
	}
	else if (kind & ARGUMENT_FUNCTION)
	{
		auto* assignment = new AMissionFSMAssignFromFn;
		assignment->m_iVariable = variable;
		add(assignment);
		if (!ParseAction(assignment, value.GetString().GetString(0)))
		{
			if (action)
			{
				delete assignment; // the original leaks it
				*action = nullptr;
			}
			return false;
		}
	}
	else
	{
		auto* assignment = new AMissionFSMAssignDirect;
		assignment->m_iVariable = variable;
		assignment->m_oValue = value;
		add(assignment);
	}
	return true;
}

bool AMissionParser::ParseArgument(AParam& value, unsigned int& kind, bool allowFunction)
{
	kind = 0;
	if (PeekToken("true"))
	{
		GetToken("true", false);
		value = true;
		return true;
	}
	if (PeekToken("false"))
	{
		GetToken("false", false);
		value = false;
		return true;
	}
	if (PeekToken("fsm::"))
	{
		GetToken("fsm::", false);
		if (!GetTokenString())
			return false;
		const AMissionFSM* machine = m_pController->GetFSM(m_szToken);
		if (!machine)
		{
			// The one that is being read isn't in the list yet.
			if (m_pMachine->m_sName.CompareNoCase(m_szToken, -1) != 0)
				return false;
			machine = m_pMachine;
		}
		value = static_cast<const void*>(machine);
		return true;
	}
	if (GetTokenString())
	{
		value = static_cast<const char*>(m_szToken);
		return true;
	}
	bool isFloat = false;
	int integer = 0;
	float number = 0.0f;
	if (GetTokenNumber(isFloat, integer, number))
	{
		if (isFloat)
			value = number;
		else
			value = integer;
		return true;
	}
	if (!GetTokenVarName())
		return false;
	const int variable = GetVarIndex(m_szToken);
	if (variable >= 0)
	{
		value = variable;
		kind |= ARGUMENT_VARIABLE;
		return true;
	}
	if (!allowFunction || !m_pController->GetFunctionMap(m_szToken))
		return false;
	value = static_cast<const char*>(m_szToken);
	kind |= ARGUMENT_FUNCTION;
	return true;
}

AMissionFSMAction* jpog::MissionScript::AddSetupAction(AMissionParser& parser, const char* function, int arguments)
{
	auto* action = new AMissionFSMAction;
	parser.m_pMachine->m_oSetup.m_oActions.InsertTail(action);
	action->m_pFunction = parser.m_pController->GetFunctionMap(function);
	if (!action->m_pFunction)
		return nullptr;
	action->m_oArguments.SetNumParams(arguments);
	return action;
}

// The original registers no such function either, so a script with ".spawn" is wrong; none of the game's has it.
bool AMissionParser::ParseSpawn()
{
	AMissionFSMAction* action = jpog::MissionScript::AddSetupAction(*this, "SysInternalSpawnMissionFn", 1);
	if (!action || !GetTokenString())
		return false;
	action->m_oArguments.SetParam(0, static_cast<const char*>(m_szToken));
	return true;
}

bool AMissionParser::ParseInfo()
{
	while (GetToken(".info", false))
	{
		AMissionFSMAction* action = jpog::MissionScript::AddSetupAction(*this, "SysInternalInfoFn", 2);
		if (!action || !GetTokenString())
			return false;
		action->m_oArguments.SetParam(0, static_cast<int>(StringToMissionInfo(m_szToken)));
		if (GetTokenString())
		{
			action->m_oArguments.SetParam(1, static_cast<const char*>(m_szToken));
			continue;
		}
		bool isFloat = false;
		int integer = 0;
		float number = 0.0f;
		if (!GetTokenNumber(isFloat, integer, number))
			return false;
		action->m_oArguments.SetParam(1, isFloat ? AParam(number) : AParam(integer));
	}
	return true;
}

bool AMissionParser::ParseSystemActive()
{
	while (GetToken(".systemactive", false))
	{
		if (!GetTokenString())
			return false;
		const int system = StringToGameSystem(m_szToken);
		AMissionFSMAction* action = jpog::MissionScript::AddSetupAction(*this, "SysInternalSystemActiveFn", 2);
		if (!action)
			return false;
		action->m_oArguments.SetParam(0, system);
		if (GetToken("true", false))
			action->m_oArguments.SetParam(1, true);
		else if (GetToken("false", false))
			action->m_oArguments.SetParam(1, false);
		else
			return false;
	}
	return true;
}

bool jpog::MissionScript::ParseNames(AMissionParser& parser, const char* line, const char* function)
{
	while (parser.GetToken(line, false))
	{
		if (!parser.GetTokenString())
			return false;
		AMissionFSMAction* action = AddSetupAction(parser, function, 1);
		if (!action)
			return false;
		action->m_oArguments.SetParam(0, static_cast<const char*>(parser.m_szToken));
	}
	return true;
}

bool AMissionParser::ParseFeatureEnable()
{
	return jpog::MissionScript::ParseNames(*this, ".featureenable", "SysInternalFeatureEnableFn");
}

bool AMissionParser::ParseFeatureDisable()
{
	return jpog::MissionScript::ParseNames(*this, ".featuredisable", "SysInternalFeatureDisableFn");
}

bool AMissionParser::ParseResearchDisable()
{
	return jpog::MissionScript::ParseNames(*this, ".researchcomplete", "SysInternalResearchDisableFn");
}

bool AMissionParser::ParseMailDisable()
{
	return jpog::MissionScript::ParseNames(*this, ".maildisable", "SysInternalMailDisableFn");
}

bool AMissionParser::ParseFossilsEnable()
{
	while (GetToken(".fossilsenable", false))
	{
		if (!GetTokenString())
			return false;
		AMissionFSMAction* action = jpog::MissionScript::AddSetupAction(*this, "SysInternalFossilsEnableFn", 1);
		if (!action)
			return false;
		action->m_oArguments.SetParam(0, static_cast<const char*>(m_szToken));
		AMissionController::GetInstance()->UnlockFossilGround(TSystem::GetCStringPool()->Get(m_szToken));
	}
	return true;
}

bool jpog::MissionScript::ParseTexts(AMissionParser& parser, AParams& arguments, int first, int& read)
{
	for (read = 0; read < MAX_TEXTS; ++read)
	{
		if (parser.GetTokenString())
		{
			arguments.SetParam(first + read, TSystem::GetLocale()->Get(parser.m_szToken));
			continue;
		}
		bool isFloat = false;
		int integer = 0;
		float number = 0.0f;
		if (!parser.GetTokenNumber(isFloat, integer, number))
			return false;
		arguments.SetParam(first + read, isFloat ? AParam(number) : AParam(integer));
	}
	return true;
}

bool AMissionParser::ParseObjParam()
{
	while (GetToken(".objparam", false))
	{
		AMissionFSMAction* action = jpog::MissionScript::AddSetupAction(*this, "SysInternalObjParamFn", 1 + MAX_TEXTS);
		if (!action)
			return false;
		bool isFloat = false;
		int objective = 0;
		float number = 0.0f;
		if (!GetTokenNumber(isFloat, objective, number))
			return false;
		action->m_oArguments.SetParam(0, objective);
		int read;
		if (!jpog::MissionScript::ParseTexts(*this, action->m_oArguments, 1, read))
		{
			const AParam empty(TSystem::GetLocale()->GetTemporary(Toshi::TWString()));
			// Quirk `mission-texts`: sets only the first missing one, as often as there are missing ones.
			for (int i = read; i < MAX_TEXTS; ++i)
				action->m_oArguments.SetParam(1 + read, empty);
		}
	}
	return true;
}

bool AMissionParser::ParseMisParam()
{
	while (GetToken(".misparam", false))
	{
		AMissionFSMAction* action = jpog::MissionScript::AddSetupAction(*this, "SysInternalMisParamFn", MAX_TEXTS);
		if (!action)
			return false;
		int read;
		if (!jpog::MissionScript::ParseTexts(*this, action->m_oArguments, 0, read))
		{
			const AParam empty(TSystem::GetLocale()->GetTemporary(Toshi::TWString()));
			for (int i = read; i < MAX_TEXTS; ++i) // quirk `mission-texts`
				action->m_oArguments.SetParam(read, empty);
		}
	}
	return true;
}

bool AMissionParser::ParseVars()
{
	while (GetToken(".var", false))
	{
		if (!GetTokenVarName())
			return false;
		auto* variable = new MissionVariable;
		variable->name = m_szToken;
		m_oVariables.InsertTail(variable);
	}
	m_pMachine->m_iNumVariables = m_oVariables.Count();
	return true;
}

bool AMissionParser::ParseHint()
{
	if (!GetToken(".hint", false))
		return true;
	bool isFloat = false;
	int flags = 0;
	float number = 0.0f;
	if (!GetTokenNumber(isFloat, flags, number) || isFloat || !GetTokenString())
		return false;
	AMissionFSMAction* action = jpog::MissionScript::AddSetupAction(*this, "SysInternalHintFn", 2);
	if (!action)
		return false;
	action->m_oArguments.SetParam(0, flags);
	action->m_oArguments.SetParam(1, static_cast<const char*>(m_szToken));
	return true;
}

bool AMissionParser::ParseHintObj()
{
	if (!GetToken(".objhint", false))
		return true;
	bool isFloat = false;
	int flags = 0;
	float number = 0.0f;
	if (!GetTokenNumber(isFloat, flags, number) || isFloat)
		return false;
	int objective = -1;
	if (!GetTokenNumber(isFloat, objective, number) || isFloat)
		return false;
	int text = 0;
	static constexpr const char* s_aszTexts[] = {"obj", "tip", "desc"}; // AMission::HintInfo
	for (int i = 0; i < 3; ++i)
	{
		if (PeekToken(s_aszTexts[i]))
		{
			GetToken(s_aszTexts[i], false);
			text = i;
			break;
		}
	}
	AMissionFSMAction* action = jpog::MissionScript::AddSetupAction(*this, "SysInternalHintObjFn", 3);
	if (!action)
		return false;
	action->m_oArguments.SetParam(0, flags);
	action->m_oArguments.SetParam(1, objective);
	action->m_oArguments.SetParam(2, text);
	return true;
}

bool AMissionParser::ResolveTransitions()
{
	for (MissionTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		target->transition->m_pState = nullptr;
		for (MissionStateName* state = m_oStateNames.Begin(); state != m_oStateNames.End(); state = state->Next())
		{
			if (state->name.CompareNoCase(target->name.GetString(0), -1) == 0)
			{
				target->transition->m_pState = state->state;
				break;
			}
		}
		if (!target->transition->m_pState)
			return false;
	}
	return true;
}

bool AMissionParser::ResolveSaveStates()
{
	for (MissionStateName* state = m_oStateNames.Begin(); state != m_oStateNames.End(); state = state->Next())
	{
		state->state->m_pSaveState = nullptr;
		if (state->saveName.CompareNoCase(state->name.GetString(0), -1) == 0)
		{
			state->state->m_pSaveState = state->state;
			continue;
		}
		for (MissionStateName* other = m_oStateNames.Begin(); other != m_oStateNames.End(); other = other->Next())
		{
			if (state->saveName.CompareNoCase(other->name.GetString(0), -1) == 0)
			{
				state->state->m_pSaveState = other->state;
				break;
			}
		}
		if (!state->state->m_pSaveState)
			return false;
	}
	return true;
}

int AMissionParser::GetVarIndex(const char* name)
{
	int index = 0;
	for (MissionVariable* variable = m_oVariables.Begin(); variable != m_oVariables.End(); variable = variable->Next())
	{
		if (variable->name.Compare(name, -1) == 0)
			return index;
		++index;
	}
	return -1;
}

AMission::eMissionInfo AMissionParser::StringToMissionInfo(const char* name) const
{
	for (const auto info : {AMission::MISSION_INFO_BUDGET, AMission::MISSION_INFO_SAVE_STATE,
	                        AMission::MISSION_INFO_OBJECTIVES, AMission::MISSION_INFO_GIVE_RESEARCH})
	{
		if (MissionInfoToString(info).CompareNoCase(name, -1) == 0)
			return info;
	}
	return AMission::MISSION_INFO_UNKNOWN;
}

const TCString& AMissionParser::MissionInfoToString(AMission::eMissionInfo info) const
{
	switch (info)
	{
	case AMission::MISSION_INFO_BUDGET:
		return s_sBudget;
	case AMission::MISSION_INFO_SAVE_STATE:
		return s_sSaveState;
	case AMission::MISSION_INFO_OBJECTIVES:
		return s_sObjectives;
	case AMission::MISSION_INFO_GIVE_RESEARCH:
		return s_sGiveResearch;
	default:
		return s_sUnknownInfo;
	}
}

AGameController::GAMESYSTEMS AMissionParser::StringToGameSystem(const char* name) const
{
	// Quirk `mission-systems`: two systems have the same name, so 0x40 is never found.
	for (const auto system : {AGameController::GAMESYSTEM_DNA, AGameController::GAMESYSTEM_VISITORS,
	                          AGameController::GAMESYSTEM_ECONOMY, AGameController::GAMESYSTEM_CORPORATE,
	                          AGameController::GAMESYSTEM_BUILD_MENU, AGameController::GAMESYSTEM_ENCLOSURE_ANALYSER,
	                          AGameController::GAMESYSTEM_DNA_2, AGameController::GAMESYSTEM_MAIL})
	{
		if (GameSystemToString(system).CompareNoCase(name, -1) == 0)
			return system;
	}
	return AGameController::GAMESYSTEM_NONE;
}

const TCString& AMissionParser::GameSystemToString(AGameController::GAMESYSTEMS system) const
{
	switch (system)
	{
	case AGameController::GAMESYSTEM_DNA:
	case AGameController::GAMESYSTEM_DNA_2:
		return s_sDNAAcquisition;
	case AGameController::GAMESYSTEM_ECONOMY:
		return s_sEconomy;
	case AGameController::GAMESYSTEM_VISITORS:
		return s_sVisitorPool;
	case AGameController::GAMESYSTEM_CORPORATE:
		return s_sCorporateSystem;
	case AGameController::GAMESYSTEM_BUILD_MENU:
		return s_sBuildMenu;
	case AGameController::GAMESYSTEM_ENCLOSURE_ANALYSER:
		return s_sEnclosureAnalyser;
	case AGameController::GAMESYSTEM_MAIL:
		return s_sMail;
	default:
		return s_sUnknownSystem;
	}
}
