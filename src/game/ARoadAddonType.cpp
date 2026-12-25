#include "game/ARoadAddonType.h"

#include "game/AAnimationSystem.h"
#include "game/AConstants.h"
#include "game/ALensFlareGroupParticles.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/UnitLink.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TSystem;

const char* ARoadAddonType::m_aszStyleNames[STYLE_COUNT] = {"None", "Straight", "TIntersection", "Crossroad"};

int ALensFlareGroupParticles::FindType(const char* model)
{
	static const char* const MODELS[NUM_TYPES] = {"wt1pst", "wt1crn90", "wt1crs90", "wt2pst", "wt2crn90", "wt2crs90",
	                                              "wt3pst", "wt3crn90", "wt3crs90", "lamp",   "anspeak"};
	int type = 0;
	while (type < NUM_TYPES && TSystem::StringCompareNoCase(model, MODELS[type], -1) != 0)
		++type;
	return type;
}

ARoadAddonType::ARoadAddonType()
    : m_pModel(nullptr), m_eStyle(STYLE_NONE), m_iAutoWeight(0), m_iParticleType(ALensFlareGroupParticles::NUM_TYPES),
      m_pUnitType(nullptr)
{
}

ARoadAddonType::ARoadAddonType(const ARoadAddonType& other) = default;
ARoadAddonType& ARoadAddonType::operator=(const ARoadAddonType& other) = default;
ARoadAddonType::~ARoadAddonType() = default;

void ARoadAddonType::Initialise(const PProperties* properties)
{
	using Type = AUnitFactoryUnitType;
	Type::GetUnitAttribute(m_sModel, "Model", properties);
	Type::GetUnitAttribute(m_iAutoWeight, "Weight", properties);
	TPCString style;
	if (Type::GetUnitAttribute(style, "Style", properties))
	{
		for (int i = 0; i < STYLE_COUNT; ++i)
		{
			if (style.GetCString().CompareNoCase(m_aszStyleNames[i], -1) == 0)
			{
				m_eStyle = static_cast<PositionStyle>(i);
				break;
			}
		}
	}
	m_iParticleType = ALensFlareGroupParticles::FindType(m_sModel.GetCString());
	if (m_iAutoWeight == 0)
		m_pUnitType = AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitType(m_sModel);
}

TPCString ARoadAddonType::GetModelName()
{
	return m_sModel;
}

AModel* ARoadAddonType::GetModelFile()
{
	if (!m_pModel)
		LoadModelFile();
	return m_pModel;
}

ARoadAddonType::PositionStyle ARoadAddonType::GetPositionStyle()
{
	return m_eStyle;
}

int ARoadAddonType::GetAutoWeight()
{
	return m_iAutoWeight;
}

int ARoadAddonType::GetParticleType()
{
	return m_iParticleType;
}

AUnitFactoryUnitType* ARoadAddonType::GetUnitFactoryType()
{
	return m_pUnitType;
}

float ARoadAddonType::GetChanceForStyle(PositionStyle style)
{
	switch (style)
	{
	case STYLE_STRAIGHT:
		return static_cast<float>(AConstants::GetIntConstant(AConstantTypes::RoadAddonChanceStraight)) / 100.0f;
	case STYLE_T_INTERSECTION:
		return static_cast<float>(AConstants::GetIntConstant(AConstantTypes::RoadAddonChanceTIntersection)) / 100.0f;
	case STYLE_CROSSROAD:
		return static_cast<float>(AConstants::GetIntConstant(AConstantTypes::RoadAddonChanceCrossroad)) / 100.0f;
	default:
		return 0.0f;
	}
}

void ARoadAddonType::LoadModelFile()
{
	m_pModel = jpog::GetAnimationSystem()->LoadModel(
	    Toshi::TFile::ConcatPath(TCString("Data/Models/"), m_sModel.GetCString()));
}
