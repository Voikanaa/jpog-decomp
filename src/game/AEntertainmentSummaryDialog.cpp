#include "game/AEntertainmentSummaryDialog.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AEnclosureAnalyser.h"
#include "game/ALocale.h"
#include "game/AUnitBuilding.h"
#include "game/AVisComponent.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TWString;

namespace
{

enum Column // our names
{
	COLUMN_NAME,
	COLUMN_SCORE,
	COLUMN_BIAS, // the quality that the player chose
	COLUMN_PROFIT,
	COLUMN_COUNT
};

constexpr int TEXT_NO_BIAS = 0x1063; // then one for each quality

AEnclosureAnalyser* GetAnalyser(AUnitBuilding& building) // or null
{
	auto* component = static_cast<AVisComponent*>(building.GetComponent(AVisComponent::m_sClass));
	return component != nullptr ? component->GetEnclosureAnalyser() : nullptr;
}

} // namespace

JPOG_DEFINE_CLASS(AEntertainmentSummaryDialog, AStructureSummaryDialog)

AEntertainmentSummaryDialog::AEntertainmentSummaryDialog() : AStructureSummaryDialog("AEntertainmentSummaryDialog")
{
}

AEntertainmentSummaryDialog::~AEntertainmentSummaryDialog() = default;

bool AEntertainmentSummaryDialog::ShowBuilding(AUnitBuilding* building)
{
	return AStructureSummaryDialog::ShowBuilding(building) && GetAnalyser(*building) != nullptr;
}

int AEntertainmentSummaryDialog::GetNumColumns()
{
	return COLUMN_COUNT;
}

void AEntertainmentSummaryDialog::SetRowData(AUnitBuilding* building, PPropertyValue** columns)
{
	SetBuildingName(building, *columns[COLUMN_NAME]);

	Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
	AEnclosureAnalyser& analyser = *GetAnalyser(*building);
	TWString score;
	score.Format(TWString("%i%%").GetString(0), TMath::RoundToInt(analyser.GetExperienceScore() * 100.0f));
	*columns[COLUMN_SCORE] = locale.GetTemporary(score);

	const int quality = analyser.GetCurrentQualities().GetSpecialisedQuality();
	Toshi::TLString bias;
	if (quality >= -1 && quality < AQualities::QUALITY_COUNT)
		bias = locale.Get(TEXT_NO_BIAS + 1 + quality);
	*columns[COLUMN_BIAS] = bias;

	int profit = building->GetCommonBuildingComponent()->GetQuarterProfit();
	if (AUnitBuilding* linked = building->GetLinkedBuilding())
		profit += linked->GetCommonBuildingComponent()->GetQuarterProfit();
	*columns[COLUMN_PROFIT] = ALocale::FormatMoney(profit);
}
