#pragma once

#include "common/layout.h"
#include "game/AQualities.h"

// What there is to see in the enclosure in front of a building (SimJP.exe).
class AHQualities : public AQualities
{
public:
	AHQualities();
	~AHQualities() override;

	void SetVisibleDinosaurs(unsigned int mask);                          // a bit for each species
	void SetHabitatFinalLevel(QualityTypes type, float level);            // what Smooth moves the value to
	void Smooth(float time, float minimum);                               // the minimum also raises the final levels
	void ApplyHabitatEffect(QualityTypes type, float amount, float time); // slower when there is much already

	// The quality that the player chose for the building: it counts more, and the others less. -1 for none.
	void SetSpecialisedQuality(int type);
	int GetSpecialisedQuality() const;

protected:
	float GetValue(QualityTypes type) const override;

private:
	float m_afHabitatFinalLevels[QUALITY_COUNT];
	int m_iSpecialisedQuality;
};

JPOG_ASSERT_SIZE(AHQualities, 0x24);
