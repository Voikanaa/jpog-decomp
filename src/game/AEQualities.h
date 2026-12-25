#pragma once

#include "game/AQualities.h"

class AExperienceModifiers;
class AHQualities;

// What a visitor has experienced in the park (SimJP.exe).
class AEQualities : public AQualities
{
public:
	enum ExpQualityComments : int // our names: what the visitor thinks about it
	{
		COMMENT_NONE,
		COMMENT_FEW_DINOS,
		COMMENT_MANY_DINOS,
		COMMENT_LOW_QUALITIES,
		COMMENT_HIGH_QUALITIES,
		COMMENT_LOW_QUALITY,                                        // the first of the QUALITY_COUNT ones
		COMMENT_HIGH_QUALITY = COMMENT_LOW_QUALITY + QUALITY_COUNT, // also the first
		COMMENT_COUNT = COMMENT_HIGH_QUALITY + QUALITY_COUNT
	};

	AEQualities();
	~AEQualities() override;

	void ApplyHQExperience(const AHQualities& enclosure, float time);
	bool HaveSeenDinoType(int type) const; // an index in the ADinoList
	void UpdateDinoTypeAsSeen(int type);
	int GetNumDinoSpeciesSeen() const;

	// From 0 to 1. The modifiers are what this kind of visitors comes to see.
	float GetDinosaurExperience(const AExperienceModifiers& modifiers) const;
	ExpQualityComments GetCommentForDinoExp(const AExperienceModifiers& modifiers) const;

private:
	float CalculateDinosaurExperience(const AExperienceModifiers& modifiers, ExpQualityComments& comment) const;

	static const float scm_EToThePowerMinusOne; // unused
};
