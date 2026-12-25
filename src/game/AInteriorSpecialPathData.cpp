#include "game/AInteriorSpecialPathData.h"

#include "game/AInteriorSpecialPath.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitComponent.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AVisComponent.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TSceneObject.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AInteriorSpecialPathData, AInteriorPathData)

AInteriorSpecialPathData::AInteriorSpecialPathData() = default;

AInteriorSpecialPathData::~AInteriorSpecialPathData() = default;

void AInteriorSpecialPathData::Create(AUnitBuilding& building, const PProperties* properties, int network,
                                      AInteriorNetworkNames::NetworkTypes type, int path, int numPaths)
{
	using Type = AUnitFactoryUnitType;

	AInteriorPathData::Create(building, properties, network, type, path, numPaths);

	// The files count from the first component after the common one.
	TPCString name;
	bool hasComponent = Type::GetUnitAttribute(m_iComponent, "ComponentNum", properties);
	if (hasComponent)
		++m_iComponent;
	else if (Type::GetUnitAttribute(name, "Component", properties) && name.GetCString().CompareNoCase("None", -1) != 0)
	{
		const TClass* componentClass = TClass::Find(name.GetCString().GetString(0), &AUnitComponent::m_sClass);
		m_iComponent = building.GetComponentIndex(componentClass ? *componentClass : AVisComponent::m_sClass);
		hasComponent = m_iComponent != -1;
	}
	if (hasComponent)
	{
		Type::GetUnitAttribute(m_iCode, "Code", properties);
		if (Type::GetUnitAttribute(name, "PathCode", properties) && m_iComponent != -1)
			m_iCode = building.GetComponent(m_iComponent)->GetPathCodeForName(name);
	}

	Type::GetUnitAttribute(m_fWaitPeriod, "WaitPeriod", properties);
	TVector3 vector;
	if (Type::GetUnitAttribute(vector, "TransformEuler", properties))
	{
		m_oTransform.Transform().SetMode(Toshi::TTransformData::MODE_EULER);
		m_oTransform.Transform().SetEuler(vector);
	}
	if (Type::GetUnitAttribute(vector, "TransformMove", properties))
		m_oTransform.Transform().SetTranslate(vector);
}

const TClass& AInteriorSpecialPathData::GetPathClass()
{
	return AInteriorSpecialPath::m_sClass;
}
