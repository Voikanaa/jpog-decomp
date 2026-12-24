#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AQualities.h"
#include "toshi/kernel/strings/TCString.h"

// What each action is worth to visitors (SimJP.exe).
class AActionValues
{
public:
	// What dinosaurs do that visitors like to watch. Our names, after scm_aActions.
	enum AActionTypes : int
	{
		ACTION_FEEDING_MEAT,
		ACTION_FEEDING_MEAT_2,
		ACTION_FEEDING_PLANT,
		ACTION_DRINKING,
		ACTION_CHALLENGE_RIVAL,
		ACTION_ATTACK_STRUCTURE,
		ACTION_ATTACK_PREY,
		ACTION_ATTACK_PREDATOR,
		ACTION_ATTACK_RIVAL,
		ACTION_ATTACK_FLOCKMATE,
		ACTION_ATTACK_HUMAN,
		ACTION_DESTROY_STRUCTURE,
		ACTION_SEEK_PREY,
		ACTION_KILL_PREY,
		ACTION_KILL_PREDATOR,
		ACTION_KILL_RIVAL,
		ACTION_KILL_FLOCKMATE,
		ACTION_KILL_HUMAN,
		ACTION_ESCAPE_PREDATOR,
		ACTION_ESCAPE_AGGRESSOR,
		ACTION_CALL_ANGRY,
		ACTION_CALL_SOCIAL,
		ACTION_CALL_COMMUNICATE,
		ACTION_SPECIAL_LOW,
		ACTION_SPECIAL_HIGH,
		ACTION_PLAY,
		ACTION_PLAY_CARN,
		ACTION_REST,
		ACTION_IDLE_WANDER,
		ACTION_COUNT
	};

	enum AActionStyle : int
	{
		ACTION_STYLE_0,
		ACTION_STYLE_1
	};

	AActionValues(const AActionValues& other) = default;
	AActionValues& operator=(const AActionValues& other);

	static AActionValues& TSTDCALL GetActionValues();
	static int TSTDCALL GetID(const char* name); // -1 if there is no such action
	static const Toshi::TCString& TSTDCALL GetName(AActionTypes action);

	float GetValue(AActionTypes action, AQualities::QualityTypes quality);
	AActionStyle GetStyle(AActionTypes action);
	int GetMessageId(AActionTypes action); // the text about it

private:
	AActionValues();

	static AActionValues sm_oSingleton;
	static const Toshi::TCString scm_aActions[ACTION_COUNT];

	struct
	{
		float m_aValues[AQualities::QUALITY_COUNT];
		AActionStyle m_eStyle;
		int m_iMessageId;
	} m_aActions[ACTION_COUNT];
};

JPOG_ASSERT_SIZE(AActionValues, 0x244);
