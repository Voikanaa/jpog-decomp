#pragma once

#include "common/abi.h"

class ASaveData;

// What a visitor or a tour has seen that people enjoy, by kind (SimJP.exe).
class AQualities
{
public:
	enum QualityTypes : int // our names, after scm_aszQualityTypeNames
	{
		QUALITY_VIOLENT,
		QUALITY_NON_VIOLENT,
		QUALITY_ENVIRONMENTAL,
		QUALITY_COUNT
	};

	AQualities();
	virtual ~AQualities();

	float GetValueCapped(QualityTypes type) const; // at most 1
	float GetValueCapped(int type) const;
	float GetOverallScore() const;         // the average of the capped values
	static float TSTDCALL GetOONumTypes(); // one over the number of kinds

	unsigned int GetDinoSeenMask() const; // a bit for each species
	int GetBestDinoSeenWorth() const;

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static const char* scm_aszQualityTypeNames[];

protected:
	virtual float GetValue(QualityTypes type) const;

	float m_afValues[QUALITY_COUNT];
	unsigned int m_uiDinoSeenMask;
};
