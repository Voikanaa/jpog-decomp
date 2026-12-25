#include "game/AEQualities.h"

#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/AExperienceModifiers.h"
#include "game/AFossilHuntManager.h"
#include "game/AHQualities.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"

#include <algorithm>
#include <cmath>

const float AEQualities::scm_EToThePowerMinusOne = static_cast<float>(std::exp(-1.0));

AEQualities::AEQualities() = default;

AEQualities::~AEQualities() = default;

void AEQualities::ApplyHQExperience(const AHQualities& enclosure, float time)
{
	m_uiDinoSeenMask |= enclosure.GetDinoSeenMask();
	const float rate = AConstants::GetFloatConstant(AConstantTypes::EQTimeRate) * time;
	for (int i = 0; i < QUALITY_COUNT; ++i)
	{
		const float quality = enclosure.GetValueCapped(i);
		m_afValues[i] = std::min(m_afValues[i] + rate * quality * (quality - m_afValues[i]), quality);
	}
}

bool AEQualities::HaveSeenDinoType(int type) const
{
	return (1u << type & m_uiDinoSeenMask) != 0;
}

void AEQualities::UpdateDinoTypeAsSeen(int type)
{
	m_uiDinoSeenMask |= 1u << type;
}

int AEQualities::GetNumDinoSpeciesSeen() const
{
	int count = 0;
	for (int i = 0; i < AParkManager::GetDNAManager()->GetDinoList()->GetNumDinoTypes(); ++i)
		if (HaveSeenDinoType(i))
			++count;
	return count;
}

namespace
{

// How many stars the dinosaurs that a visitor has seen should have. It grows with the age of the park.
float GetExpectedDinoStars()
{
	const float time = AParkManager::GetParkTime()->GetOpenParkTime();
	const float start = AConstants::GetFloatConstant(AConstantTypes::EQDinoStarRampStartTime);
	const float end = AConstants::GetFloatConstant(AConstantTypes::EQDinoStarRampEndTime);
	const float startStars = AConstants::GetFloatConstant(AConstantTypes::EQMaxDinoStarBase);
	const float endStars = AConstants::GetFloatConstant(AConstantTypes::EQMaxDinoStarEnd);
	if (time < start)
		return startStars;
	if (time < end)
		return (time - start) * (endStars - startStars) / (end - start) + startStars;
	return endStars;
}

} // namespace

float AEQualities::CalculateDinosaurExperience(const AExperienceModifiers& modifiers, ExpQualityComments& comment) const
{
	comment = COMMENT_NONE;

	// What this visitor mostly comes for, if anything.
	int primary = -1;
	float highestModifier = 0.0f;
	float sum = 0.0f;
	float qualities = 0.0f;
	for (int i = 0; i < QUALITY_COUNT; ++i)
	{
		const float modifier = modifiers.GetValue(i);
		if (modifier > highestModifier)
		{
			primary = i;
			highestModifier = modifier;
		}
		sum += modifier;
		qualities += m_afValues[i] * modifier;
	}
	if (sum > 0.0f)
		qualities /= sum;
	if (highestModifier < sum * 1.5f / 3.0f)
		primary = -1;

	const ADinoList& dinos = *AParkManager::GetDNAManager()->GetDinoList();
	int stars = 0;
	for (int i = 0; i < dinos.GetNumDinoTypes(); ++i)
		if (HaveSeenDinoType(i))
			stars += dinos.GetDinoInfo(i)->GetWorth();
	const float expectedStars = GetExpectedDinoStars();
	const float compensation = AParkManager::GetFossilHuntManager()->GetBonusCompensationFactor();
	const float dinoScore = compensation * static_cast<float>(stars) / expectedStars;

	float experience = (dinoScore + qualities) * 0.5f;
	if (stars == 0)
		experience *= AConstants::GetFloatConstant(AConstantTypes::EQNoDinoModifier);
	experience = std::min(experience, 1.0f);

	if (dinoScore < 0.05f)
	{
		comment = COMMENT_FEW_DINOS;
		return experience;
	}
	if (primary != -1)
	{
		const float quality = m_afValues[primary];
		if (quality > AConstants::GetFloatConstant(AConstantTypes::EAPrimaryScoreForGoodComment))
		{
			comment = static_cast<ExpQualityComments>(COMMENT_HIGH_QUALITY + primary);
			return experience;
		}
		if (quality < AConstants::GetFloatConstant(AConstantTypes::EAPrimaryScoreForBadComment))
		{
			comment = static_cast<ExpQualityComments>(COMMENT_LOW_QUALITY + primary);
			return experience;
		}
	}
	const float goodScore = AConstants::GetFloatConstant(AConstantTypes::EAGeneralScoreForGoodComment);
	if (experience < AConstants::GetFloatConstant(AConstantTypes::EAGeneralScoreForBadComment))
		comment = COMMENT_LOW_QUALITIES;
	else if (experience > goodScore && experience > dinoScore)
		comment = COMMENT_HIGH_QUALITIES;
	else if (dinoScore > goodScore && dinoScore >= experience)
		comment = COMMENT_MANY_DINOS;
	return experience;
}

float AEQualities::GetDinosaurExperience(const AExperienceModifiers& modifiers) const
{
	ExpQualityComments comment;
	return CalculateDinosaurExperience(modifiers, comment);
}

AEQualities::ExpQualityComments AEQualities::GetCommentForDinoExp(const AExperienceModifiers& modifiers) const
{
	ExpQualityComments comment;
	CalculateDinosaurExperience(modifiers, comment);
	return comment;
}
