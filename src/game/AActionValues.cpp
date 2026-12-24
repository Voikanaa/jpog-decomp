#include "game/AActionValues.h"

using Toshi::TCString;

AActionValues AActionValues::sm_oSingleton;

const TCString AActionValues::scm_aActions[ACTION_COUNT] = {TCString("feeding_meat"),     TCString("feeding_meat"),
                                                            TCString("feeding_plant"),    TCString("drinking"),
                                                            TCString("challenge_rival"),  TCString("attack_structure"),
                                                            TCString("attack_prey"),      TCString("attack_predator"),
                                                            TCString("attack_rival"),     TCString("attack_flockmate"),
                                                            TCString("attack_human"),     TCString("destroy_structure"),
                                                            TCString("seek_prey"),        TCString("kill_prey"),
                                                            TCString("kill_predator"),    TCString("kill_rival"),
                                                            TCString("kill_flockmate"),   TCString("kill_human"),
                                                            TCString("escape_predator"),  TCString("escape_aggressor"),
                                                            TCString("call_angry"),       TCString("call_social"),
                                                            TCString("call_communicate"), TCString("special_low"),
                                                            TCString("special_high"),     TCString("play"),
                                                            TCString("play_carn"),        TCString("rest"),
                                                            TCString("idle_wander")};

AActionValues::AActionValues()
    : m_aActions{
          {{0.8f, 0.0f, 0.3f}, ACTION_STYLE_0, 4201},   // feeding_meat
          {{0.0f, 0.8f, 0.3f}, ACTION_STYLE_0, 4202},   // feeding_meat_2
          {{0.0f, 0.9f, 0.3f}, ACTION_STYLE_1, 4203},   // feeding_plant
          {{0.75f, 0.3f, 0.2f}, ACTION_STYLE_0, 4204},  // drinking
          {{1.5f, 0.0f, 0.0f}, ACTION_STYLE_0, 4205},   // challenge_rival
          {{1.5f, 0.0f, 0.2f}, ACTION_STYLE_0, 4206},   // attack_structure
          {{1.5f, 0.0f, 0.0f}, ACTION_STYLE_0, 4206},   // attack_prey
          {{1.5f, 0.0f, 0.0f}, ACTION_STYLE_0, 4206},   // attack_predator
          {{1.5f, 0.0f, 0.0f}, ACTION_STYLE_0, 4206},   // attack_rival
          {{1.5f, 0.0f, 0.0f}, ACTION_STYLE_0, 4207},   // attack_flockmate
          {{1.5f, 0.0f, 0.0f}, ACTION_STYLE_0, 4205},   // attack_human
          {{0.7f, 0.1f, 0.2f}, ACTION_STYLE_0, 4208},   // destroy_structure
          {{3.0f, 0.0f, 0.2f}, ACTION_STYLE_0, 4209},   // seek_prey
          {{3.0f, 0.0f, 0.0f}, ACTION_STYLE_0, 4209},   // kill_prey
          {{3.0f, 0.0f, 0.0f}, ACTION_STYLE_0, 4209},   // kill_predator
          {{3.0f, 0.0f, 0.0f}, ACTION_STYLE_0, 4209},   // kill_rival
          {{3.0f, 0.0f, 0.0f}, ACTION_STYLE_0, 4210},   // kill_flockmate
          {{0.5f, 0.1f, 0.2f}, ACTION_STYLE_0, 4211},   // kill_human
          {{0.5f, 0.1f, 0.2f}, ACTION_STYLE_0, 4211},   // escape_predator
          {{0.75f, 0.5f, 0.2f}, ACTION_STYLE_0, 4212},  // escape_aggressor
          {{0.5f, 0.65f, 0.2f}, ACTION_STYLE_1, 4213},  // call_angry
          {{0.45f, 0.45f, 0.2f}, ACTION_STYLE_1, 4214}, // call_social
          {{0.3f, 0.3f, 0.1f}, ACTION_STYLE_1, 4215},   // call_communicate
          {{0.6f, 0.6f, 0.15f}, ACTION_STYLE_1, 4216},  // special_low
          {{0.1f, 0.6f, 0.15f}, ACTION_STYLE_0, 4217},  // special_high
          {{0.3f, 0.4f, 0.15f}, ACTION_STYLE_0, 4218},  // play
          {{0.2f, 0.2f, 0.2f}, ACTION_STYLE_1, 4219},   // play_carn
          {{0.2f, 0.2f, 0.2f}, ACTION_STYLE_1, 4220},   // rest
          {{0.05f, 0.1f, 0.2f}, ACTION_STYLE_0, 4221},  // idle_wander
      }
{
}

AActionValues& AActionValues::operator=(const AActionValues& other) = default;

AActionValues& AActionValues::GetActionValues()
{
	return sm_oSingleton;
}

int AActionValues::GetID(const char* name)
{
	for (int i = 0; i < ACTION_COUNT; ++i)
	{
		if (scm_aActions[i] == name)
			return i;
	}
	return -1;
}

const TCString& AActionValues::GetName(AActionTypes action)
{
	return scm_aActions[action];
}

float AActionValues::GetValue(AActionTypes action, AQualities::QualityTypes quality)
{
	return m_aActions[action].m_aValues[quality];
}

AActionValues::AActionStyle AActionValues::GetStyle(AActionTypes action)
{
	return m_aActions[action].m_eStyle;
}

int AActionValues::GetMessageId(AActionTypes action)
{
	return m_aActions[action].m_iMessageId;
}
