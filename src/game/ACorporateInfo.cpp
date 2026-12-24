#include "game/ACorporateInfo.h"

#include "game/AConstants.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/ASaveData.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS_WITH_VERSION(ACorporateInfo, TObject, 0x10001)

ACorporateInfo::ACorporateInfo()
    : m_fCphilFinal(AConstants::GetFloatConstant(AConstantTypes::ParkStartCPHILFinal)),
      m_fCphil(AConstants::GetFloatConstant(AConstantTypes::ParkStartCPHIL)),
      m_fNextUpdateTime(AConstants::GetFloatConstant(AConstantTypes::ParkUpdatePeriod))
{
}

ACorporateInfo::~ACorporateInfo() = default;

void ACorporateInfo::Create()
{
}

void ACorporateInfo::TimeUpdate(float deltaTime, float time)
{
	if (time > m_fNextUpdateTime)
		UpdateCPHIL(deltaTime, time);
}

void ACorporateInfo::UpdateCPHIL(float, float time)
{
	const float period = AConstants::GetFloatConstant(AConstantTypes::ParkUpdatePeriod);
	const float changeFinal = AConstants::GetFloatConstant(AConstantTypes::ParkDeltaCPHILFinal);
	const AParkInfo& park = *AParkManager::GetParkInfo();

	m_fNextUpdateTime = time + period;
	const float parkCphil = std::min(park.GetAverageSec() * park.GetAveragePop() / 200.0f, 1.0f);
	m_fCphilFinal = parkCphil * changeFinal + (1.0f - changeFinal) * m_fCphilFinal;
	m_fCphil += (m_fCphilFinal - m_fCphil) * (period * AConstants::GetFloatConstant(AConstantTypes::ParkRateCPHIL));
	AParkManager::GetParkStats()->SetStatistic(AParkStatistics::STATISTIC_TAX_RATE, 0.0f);
}

bool ACorporateInfo::Serialise(ASaveData& data)
{
	data.PutValue("CphilFinal", m_fCphilFinal);
	data.PutValue("Cphil", m_fCphil);
	data.PutValue("NextUpdateTime", m_fNextUpdateTime);
	return true;
}

bool ACorporateInfo::Deserialise(ASaveData& data)
{
	data.GetClassVersion(m_sClass);
	data.GetValue("CphilFinal", m_fCphilFinal);
	data.GetValue("Cphil", m_fCphil);
	data.GetValue("NextUpdateTime", m_fNextUpdateTime);
	if (data.GetClassVersionMinor(m_sClass) == 0)
	{
		float nextMarketUpdateTime;
		data.GetValue("NextMarketUpdateTime", nextMarketUpdateTime);
	}
	return true;
}

float ACorporateInfo::GetCurrentCPHIL()
{
	return m_fCphil;
}

void ACorporateInfo::ForceSetCphil(float cphil)
{
	m_fCphil = cphil;
}

ACorporateInfo::INGENCEO ACorporateInfo::GetCurrentCEO() const
{
	return m_fCphil < 0.6f ? CEO_DISPLEASED : CEO_PLEASED;
}

float ACorporateInfo::GetCurrentTaxRate()
{
	return 0.0f;
}
