#include "game/AMoveAnimationSet.h"

AMoveAnimationSet::AMoveAnimationSet(bool useDefaultNames)
{
	if (!useDefaultNames)
		return;
	m_aTurn[0] = "rt";
	m_aTurn[1] = "lt";
	m_aTurn[2] = "rt";
	m_aTurnVertical[0] = "up";
	m_aTurnVertical[1] = "dn";
	m_aTurnVertical[2] = "up";
	m_aTurnWalking[0] = "w_rt";
	m_aTurnWalking[1] = "w_lt";
	m_aTurnWalking[2] = "w_rt";
	m_aTurnRunning[0] = "r_rt";
	m_aTurnRunning[1] = "r_lt";
	m_aTurnRunning[2] = "r_rt";
	m_aRun[0] = "lp";
	m_aRun[1] = "bck_lp";
	m_aWalk[0] = "lp";
	m_aWalk[1] = "bck_lp";
	m_aWalkInjured[0] = "inj_lp";
	m_aWalkInjured[1] = "bck_lp";
	m_sStationary = "brth_lp";
	m_sStationaryInjured = "inj_lp";
}

AMoveAnimationSet::AMoveAnimationSet(const AMoveAnimationSet& other) = default;
AMoveAnimationSet& AMoveAnimationSet::operator=(AMoveAnimationSet& other) = default;
AMoveAnimationSet::~AMoveAnimationSet() = default;
