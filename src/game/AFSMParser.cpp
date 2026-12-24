#include "game/AFSMParser.h"

#include "game/AUnitBehaviourMgr.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

using jpog::FSMArgument;
using jpog::FSMStateName;
using jpog::FSMTarget;
using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AFSMParser, AParser)

// The original leaves these unset.
AFSMParser::AFSMParser() : m_pMachine(nullptr), m_pState(nullptr), m_pBehaviours(nullptr)
{
}

AFSMParser::~AFSMParser() = default;

bool AFSMParser::LoadFSMFile(AUnitBehaviourMgr* behaviours, const TCString& path, AFSM* machine, bool isCallable)
{
	m_pBehaviours = behaviours;
	m_pMachine = machine;
	const auto deleteLists = [this]
	{
		m_oStateNames.DeleteAll();
		m_oTargets.DeleteAll();
		m_oArguments.DeleteAll();
	};
	deleteLists();
	bool isLoaded = false;
	if (OpenFile(path))
	{
		isLoaded = ParseMachine() && ResolveTransitions();
		if (isLoaded && isCallable)
			isLoaded = AddEndLink();
		CloseFile();
	}
	deleteLists();
	return isLoaded;
}

bool AFSMParser::ParseMachine()
{
	if (GetToken("machine", false))
	{
		if (!PeekToken("{") && !GetTokenVarName())
			return false;
		if (!GetToken("{", false))
			return false;
		while (!PeekToken("}"))
		{
			if (!ParseState())
				return false;
		}
		GetToken("}", false);
	}
	return m_pMachine->m_oStates.Count() != 0 &&
	       (m_pMachine->m_pExitStart != nullptr) == (m_pMachine->m_pExitEnd != nullptr);
}

bool AFSMParser::ParseState()
{
	auto* name = new FSMStateName;
	m_pState = new AFSMState;
	name->state = m_pState;
	m_oStateNames.InsertTail(name);

	if (PeekToken("default"))
	{
		GetToken("default", false);
		m_pMachine->m_oStates.InsertHead(m_pState);
	}
	else
	{
		if (PeekToken("exitstart"))
		{
			GetToken("exitstart", false);
			m_pMachine->m_pExitStart = m_pState;
		}
		else if (PeekToken("exitend"))
		{
			GetToken("exitend", false);
			m_pMachine->m_pExitEnd = m_pState;
		}
		m_pMachine->m_oStates.InsertTail(m_pState);
	}

	if (!GetToken("state", false))
		return false;
	if (!PeekToken("{"))
	{
		if (!GetTokenVarName())
			return false;
		name->name = m_szToken;
	}
	if (!GetToken("{", false))
		return false;
	while (!PeekToken("}"))
	{
		if (PeekToken("action"))
		{
			GetToken("action", false);
			if (!ParseAction(nullptr))
				return false;
		}
		else
		{
			if (!PeekToken("transition"))
				return false;
			GetToken("transition", false);
			if (!ParseTransition())
				return false;
		}
	}
	GetToken("}", false);
	return true;
}

bool AFSMParser::ParseAction(AFSMAction* action)
{
	m_oArguments.DeleteAll();
	if (!action)
	{
		action = new AFSMAction;
		m_pState->m_oActions.InsertTail(action);
	}

	if (!GetTokenVarName())
		return false;
	action->m_pFunction = m_pBehaviours->GetFunctionMap(m_szToken);
	if (!action->m_pFunction)
		return false;
	const auto parseArgument = [this, getConstant = action->m_pFunction->m_fnGetConstant]
	{
		auto* argument = new FSMArgument;
		m_oArguments.InsertTail(argument);
		return ParseArgument(argument->value, getConstant);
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
	for (FSMArgument* argument = m_oArguments.Begin(); argument != m_oArguments.End(); argument = argument->Next())
		action->m_oArguments.SetParam(index++, argument->value);
	return true;
}

bool AFSMParser::ParseTransition()
{
	auto* transition = new AFSMTransition;
	m_pState->m_oActions.InsertTail(transition);
	if (!PeekToken("{"))
	{
		if (!ParseAction(transition))
			return false;
		if (PeekToken("{"))
		{
			transition->m_fnCompare = &AParam::operator==;
			transition->m_oValue = true;
		}
		else
		{
			// In this order, as "<" is also the start of "<=".
			static const struct
			{
				const char* token;
				AFSMTransition::Compare function;
			} s_aComparisons[] = {{"==", &AParam::operator== },
			                       {"!=", &AParam::operator!= },
			                        {"<=", &AParam::operator<= },
			                         {"<", &AParam::operator<},
			                          {">=", &AParam::operator>= },
			                           { ">",
				                         &AParam::operator> },
			                          };
			transition->m_fnCompare = nullptr;
			for (const auto& comparison : s_aComparisons)
			{
				if (PeekToken(comparison.token))
				{
					transition->m_fnCompare = comparison.function;
					GetToken(comparison.token, false);
					break;
				}
			}
			if (!transition->m_fnCompare || !ParseArgument(transition->m_oValue, nullptr))
				return false;
		}
	}

	if (!GetToken("{", false))
		return false;
	while (PeekToken("action"))
	{
		GetToken("action", false);
		auto* action = new AFSMAction;
		if (!ParseAction(action))
		{
			delete action;
			return false;
		}
		transition->m_oActions.InsertTail(action);
	}
	if (PeekToken("direct"))
	{
		GetToken("direct", false);
		transition->m_uiFlags |= AFSMAction::FLAG_DIRECT;
	}
	if (PeekToken("call"))
	{
		GetToken("call", false);
		if (!GetTokenVarName())
			return false;
		transition->m_pMachine = m_pBehaviours->GetFSM(m_szToken);
		transition->m_uiFlags |= AFSMAction::FLAG_CALL;
		if (!transition->m_pMachine)
			return false;
	}
	else if (!GetToken("goto", false))
	{
		return false;
	}
	if (!GetTokenVarName())
		return false;

	auto* target = new FSMTarget;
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

bool AFSMParser::ParseArgument(AParam& value, int(TSTDCALL* getConstant)(const char* name))
{
	if (PeekToken("true"))
	{
		GetToken("true", false);
		value = true;
	}
	else if (PeekToken("false"))
	{
		GetToken("false", false);
		value = false;
	}
	else if (PeekToken("fsm::"))
	{
		GetToken("fsm::", false);
		if (!GetTokenString())
			return false;
		const AFSM* machine = m_pBehaviours->GetFSM(m_szToken);
		if (!machine)
		{
			// The one that is being read isn't in the list yet.
			if (m_pMachine->m_sName.CompareNoCase(m_szToken, -1) != 0)
				return false;
			machine = m_pMachine;
		}
		value = static_cast<const void*>(machine);
	}
	else if (GetTokenString())
	{
		if (getConstant)
			value = getConstant(m_szToken);
		else
			value = static_cast<const char*>(m_szToken);
	}
	else
	{
		bool isFloat = false;
		int integer = 0;
		float number = 0.0f;
		if (!GetTokenNumber(isFloat, integer, number))
			return false;
		if (isFloat)
			value = number;
		else
			value = integer;
	}
	return true;
}

bool AFSMParser::ParseVars()
{
	if (!GetToken("{", false))
		return false;
	while (!PeekToken("}"))
	{
		auto* variable = new AFSMVar;
		if (PeekToken("int"))
		{
			GetToken("int", false);
			variable->m_oValue = 0;
		}
		else if (PeekToken("float"))
		{
			GetToken("float", false);
			variable->m_oValue = 0.0f;
		}
		else if (PeekToken("string"))
		{
			GetToken("string", false);
			variable->m_oValue = " ";
		}
		else if (PeekToken("bool"))
		{
			GetToken("bool", false);
			variable->m_oValue = false;
		}
		else if (PeekToken("vector2"))
		{
			GetToken("vector2", false);
			variable->m_oValue = TVector2::VEC_ZERO;
		}
		else if (PeekToken("vector3"))
		{
			GetToken("vector3", false);
			variable->m_oValue = TVector3::VEC_ZERO;
		}
		if (!GetTokenVarName())
		{
			delete variable; // the original leaks it
			return false;
		}
		variable->m_sName = m_szToken;
		m_pMachine->m_oVars.InsertTail(variable);
	}
	GetToken("}", false);
	return true;
}

bool AFSMParser::ResolveTransitions()
{
	for (FSMTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		target->transition->m_pState = nullptr;
		for (FSMStateName* state = m_oStateNames.Begin(); state != m_oStateNames.End(); state = state->Next())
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

bool AFSMParser::AddEndLink()
{
	if (!m_pMachine->m_pExitEnd || !m_pMachine->m_pExitStart)
		return false;
	auto* transition = new AFSMTransition;
	transition->m_pState = m_pMachine->m_pExitEnd;
	transition->m_oValue = true;
	transition->m_uiFlags |= AFSMAction::FLAG_DIRECT | AFSMAction::FLAG_RETURN;
	m_pMachine->m_pExitEnd->m_oActions.InsertTail(transition);
	return true;
}
