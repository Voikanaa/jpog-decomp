#pragma once

#include "game/ASteer.h"

// The steering of dinosaurs and people (SimJP.exe). Not written yet: only what finished code uses.
class ACreatureSteer : public ASteer
{
public:
	ACreatureSteer();
	ACreatureSteer(const ACreatureSteer&) = delete;
	ACreatureSteer& operator=(const ACreatureSteer&) = delete;
	~ACreatureSteer() override;
	Toshi::TClass& GetClass() const override;

	void SetPathStraightening(float straightening);
	void SetPlanStaightening(float straightening);
	void SetFieldWeight(float weight);
	void SetTurnSpeedDampener(float dampener);
	void SetLevel(unsigned int level); // where it can go; see ASteerManager
	unsigned int GetLevel() const;
	void SetNoAvoidanceSteer(bool isOff); // of other units
	void SetNoAvoidanceWorld(bool isOff); // of the ground
	void SetSteerProcessing(bool isOn);
	bool GetSteerStuck() const;
	void ClearSteerStuck();

	// Units in the range look for another way.
	static void TSTDCALL ClearCreaturePaths(const Toshi::TVector3& centre, float range);

	static Toshi::TClass m_sClass;

protected:
	bool Imp_Update(float time) override;
};
