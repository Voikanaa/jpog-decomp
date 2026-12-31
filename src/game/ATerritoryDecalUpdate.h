#pragma once

#include "common/layout.h"
#include "toshi/kernel/containers/TNodeList.h"

class AUnitTerritory;

// Fades the marks on the ground of a dinosaur's territory (SimJP.exe): the old ones out, then new ones in.
class ATerritoryDecalUpdate : public Toshi::TNodeList<ATerritoryDecalUpdate>::TNode
{
public:
	ATerritoryDecalUpdate();
	ATerritoryDecalUpdate(const ATerritoryDecalUpdate& other);
	ATerritoryDecalUpdate& operator=(const ATerritoryDecalUpdate& other);
	virtual ~ATerritoryDecalUpdate();

	void SetUpdateOn(AUnitTerritory& territory, float amount); // the new marks' alpha
	bool Update(float time);                                   // true when it is done
	bool IsTerritory(const AUnitTerritory& territory);

private:
	bool CreateDecals();
	void UpdateDecals();
	void RemoveDecals();

	static const float m_cfUpdateFreq;
	static const float m_cfBlendAmount;

	float m_fStep; // in alpha, for each update
	float m_fAlpha;
	float m_fEndAlpha;
	float m_fTimeLeft; // until the next update
	AUnitTerritory* m_pTerritory;
};

JPOG_ASSERT_SIZE(ATerritoryDecalUpdate, 0x24);
