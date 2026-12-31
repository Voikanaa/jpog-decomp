#pragma once

#include "game/AAreaTrigger.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

// Happens when enough dinosaurs of each of some types are in an area (SimJP.exe).
class AMusterTrigger : public AAreaTrigger
{
public:
	AMusterTrigger();
	~AMusterTrigger() override;

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

	void AddRequiredDinoType(const Toshi::TCString& species, const int& count);
	int GetDinoCount(const Toshi::TPCString& species); // how many live ones are inside now

protected:
	bool IsConditionMet(float time) override; // looks at the dinosaurs every two seconds

	JPOG_DECLARE_GAME_CLASS()

private:
	struct DinoRequirement : public Toshi::TNodeList<DinoRequirement>::TNode // our name
	{
		Toshi::TCString m_sDinoName;
		int m_iRequiredCount = 1000;
		int m_iCurrentCount = 0;
		bool m_bRequirementsMet = false;
	};

	Toshi::TNodeList<DinoRequirement> m_oRequirements; // our names
	float m_fTimeUntilCheck = 0.0f;                    // not set in the original
};
JPOG_ASSERT_SIZE(AMusterTrigger, 0xA8);
