#include "game/AUnitFactory.h"

#include "game/AGeom.h"
#include "game/AGeomTemplate.h"
#include "game/APrimShapes.h"
#include "game/ASteerTraits.h"
#include "game/AUnitTraits.h"
#include "game/GameKernel.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TQuaternion;
using Toshi::TVector3;
using Toshi::TWString;

JPOG_DEFINE_CLASS(AUnitFactory, TObject)

namespace
{

constexpr char UNITS_FOLDER[] = "Data/Units/";

TPCString Pooled(const char* text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

TPCString LowerCase(const TPCString& name)
{
	if (name.GetCString().IsAllLowerCase())
		return name;
	TCString lower(name.GetCString());
	lower.MakeLower();
	return Pooled(lower.GetString(0));
}

TCString GetFileName(const TPCString& typeName, const char* extension)
{
	TCString file;
	file.Format("%s%s.%s", UNITS_FOLDER, typeName.GetCString().GetString(0), extension);
	return file;
}

// Null if the file can't be read.
PProperties* LoadIniFile(const TPCString& typeName)
{
	PPropertyReader reader;
	return reader.Open(GetFileName(typeName, "ini")) ? reader.LoadPropertyBlock() : nullptr;
}

// More properties, mostly of animations.
void LoadInxFile(const TPCString& typeName, PProperties& properties)
{
	PPropertyReader reader;
	if (reader.Open(GetFileName(typeName, "inx")))
		reader.LoadPropertyBlock(properties);
}

const TClass* FindUnitClass(const TPCString& name)
{
	const char* text = name.GetCString().GetString(0);
	const TClass* unitClass = TClass::Find(text, nullptr);
	if (unitClass == nullptr)
	{
		TCString module(UNITS_FOLDER);
		module += text;
		module += ".dll";
		jpog::GetGameKernel()->LoadInterface(module);
		unitClass = TClass::Find(text, nullptr);
	}
	if (unitClass != nullptr && !unitClass->IsStaticInitialised())
		const_cast<TClass*>(unitClass)->InitialiseStatic();
	return unitClass;
}

// Null if the shape is unknown or its size is missing.
APrim* CreatePrim(const PProperties& properties)
{
	const PPropertyValue* type = properties.GetRequiredProperty(Pooled("PrimType"), PPropertyValue::TYPE_TPCSTRING);
	if (type == nullptr) // not checked in the original
		return nullptr;
	const auto getNumber = [&properties](const char* name)
	{ return properties.GetRequiredProperty(Pooled(name), PPropertyValue::TYPE_FLOAT); };
	if (type->GetTPCString() == Pooled("ePrimCapsule"))
	{
		const PPropertyValue* radius = getNumber("Radius");
		const PPropertyValue* length = radius == nullptr ? nullptr : getNumber("Length");
		return length == nullptr ? nullptr : new APrimCapsule(length->GetFloat(), radius->GetFloat());
	}
	if (type->GetTPCString() == Pooled("ePrimSphere"))
	{
		const PPropertyValue* radius = getNumber("Radius");
		return radius == nullptr ? nullptr : new APrimSphere(radius->GetFloat());
	}
	if (type->GetTPCString() == Pooled("ePrimBox"))
	{
		const PPropertyValue* value = properties.GetRequiredProperty(Pooled("Sides"), PPropertyValue::TYPE_ARRAY);
		if (value == nullptr)
			return nullptr;
		TVector3 sides(0.0f, 0.0f, 0.0f);
		value->GetArray()->GetTVector3(sides);
		return new APrimBox(TVector3(sides.y, sides.z, sides.x));
	}
	return nullptr;
}

AGeom* CreateGeom(const PProperties& properties, APrim& prim, const TPCString& name)
{
	const PPropertyValue* place = properties.GetRequiredProperty(Pooled("Position"), PPropertyValue::TYPE_ARRAY);
	const PPropertyValue* turn = properties.GetRequiredProperty(Pooled("Rotation"), PPropertyValue::TYPE_ARRAY);
	TVector3 position = TVector3::VEC_ZERO;
	TQuaternion rotation = TQuaternion::IDENTITY;
	if (place != nullptr && place->GetArray() != nullptr)
	{
		place->GetArray()->GetTVector3(position);
		position = TVector3(-position.x, -position.y, -position.z);
	}
	if (turn != nullptr && turn->GetArray() != nullptr)
		turn->GetArray()->GetTQuaternion(rotation);
	if (prim.IsA(APrimBox::m_sClass))
	{
		// The file has the middle of the bottom instead of that of the box.
		auto& box = static_cast<APrimBox&>(prim);
		TVector3 toMiddle;
		TQuaternion::RotateVector(toMiddle, rotation, TVector3(0.0f, -box.GetSideDiv2().y, 0.0f));
		position.Add(toMiddle);
		const TVector3 side = box.GetSide();
		box.Set(TVector3(std::fabs(side.x), std::fabs(side.y), std::fabs(side.z)));
	}
	ATransform transform;
	transform.SetFromQuaternion(rotation);
	transform.SetTranslate(position);
	auto* geom = new AGeom(&prim, transform);
	geom->SetName(name);
	return geom;
}

} // namespace

AUnitFactory::AUnitFactory() = default;
AUnitFactory::~AUnitFactory() = default;

bool AUnitFactory::Create(const char*)
{
	return true;
}

AUnitFactoryUnitType* AUnitFactory::GetUnitType(const TPCString& name)
{
	AUnitFactoryUnitType* type = FindUnitType(name);
	return type != nullptr ? type : LoadUnitType(name);
}

Toshi::TNodeList<AUnitFactoryUnitType>& AUnitFactory::GetUnitList()
{
	return m_oUnitTypes;
}

// Keeps what other parts of the game have pointers to. The original leaked the old traits, and crashed if a file was
// gone.
void AUnitFactory::ReloadIniFiles()
{
	for (AUnitFactoryUnitType* type = m_oUnitTypes.Begin(); type != m_oUnitTypes.End(); type = type->Next())
	{
		PProperties* properties = LoadIniFile(type->m_sTypeName);
		if (properties == nullptr)
			continue;
		delete type->m_pProperties;
		type->m_pProperties = properties;
		LoadInxFile(type->m_sTypeName, *properties);
		LoadUnitSteerTraits(*type);
	}
}

AUnit* AUnitFactory::CreateUnit(const TPCString& typeName)
{
	AUnitFactoryUnitType* type = GetUnitType(typeName);
	return type == nullptr ? nullptr : CreateUnit(*type);
}

AUnit* AUnitFactory::CreateUnit(AUnitFactoryUnitType& type)
{
	if (type.m_pClass == nullptr) // a crash in the original
		return nullptr;
	AUnit* unit = jpog::CreateUnit(*type.m_pClass);
	if (unit != nullptr)
	{
		jpog::SetUnitType(*unit, &type);
		type.IncrUnitCount();
		if (jpog::DoesHaveUnitCountIdentifier(*unit))
			jpog::SetUnitCountIdentifier(*unit, type.GetNumUnits());
	}
	return unit;
}

void AUnitFactory::DestroyUnit(AUnit* unit)
{
	if (unit == nullptr)
		return;
	AUnitFactoryUnitType* type = jpog::GetUnitType(*unit);
	type->DecrUnitCount();
	if (jpog::DoesHaveUnitCountIdentifier(*unit) && !jpog::IsUnitDying(*unit))
		type->ReassignUnitCountIdentifiers();
}

AUnitFactoryUnitType* AUnitFactory::FindUnitType(const TPCString& name)
{
	const TPCString typeName = LowerCase(name);
	for (AUnitFactoryUnitType* type = m_oUnitTypes.Begin(); type != m_oUnitTypes.End(); type = type->Next())
	{
		if (type->m_sTypeName == typeName)
			return type;
	}
	return nullptr;
}

AUnitFactoryUnitType* AUnitFactory::LoadUnitType(const TPCString& name)
{
	const TPCString typeName = LowerCase(name);
	PProperties* properties = LoadIniFile(typeName);
	if (properties == nullptr)
		return nullptr;
	auto* type = new AUnitFactoryUnitType();
	type->m_sTypeName = typeName;
	type->m_pProperties = properties;

	TPCString screenName;
	if (!type->GetUnitAttribute(type->m_sScreenName, "ScreenName", "Unit") &&
	    type->GetUnitAttribute(screenName, "ScreenName", "Unit"))
		type->m_sScreenName = Toshi::TSystem::GetLocale()->GetTemporary(TWString(screenName.GetCString().GetString(0)));

	TPCString className;
	if (type->GetUnitAttribute(className, "TClass", "Unit"))
		type->m_pClass = FindUnitClass(className);

	int useInx = 0;
	type->GetUnitAttribute(useInx, "UseINX", "Unit");
	if (useInx != 0)
		LoadInxFile(typeName, *properties);

	type->GetUnitAttribute(type->m_iNumUnitsAllowed, "UnitsAllowed", "UnitSpecific");
	LoadUnitSteerTraits(*type);
	LoadCollisionGeom(*type);
	m_oUnitTypes.InsertTail(type);
	return type;
}

void AUnitFactory::LoadUnitSteerTraits(AUnitFactoryUnitType& type)
{
	auto* traits = new ASteerTraits();
	traits->m_fRadius = 1.0f;
	traits->m_fMass = 1200.0f;
	traits->m_fMaxTurnRate = 1.0f;
	traits->m_fGoalToleranceSquared = 2.0f; // squared below
	traits->m_fArrival = 10.0f;
	traits->m_fMaxForce = 500.0f;
	traits->m_fMaxSpeed = 5.0f;

	const auto read = [&type](float& value, unsigned int trait)
	{ type.GetUnitAttribute(value, AUnitTraits::GetTraitString(trait), "Traits"); };
	read(traits->m_fRadius, 5);
	traits->m_fHalfRadius = traits->m_fRadius * 0.5f;
	read(traits->m_fMaxSpeed, 11);
	read(traits->m_fMaxForce, 39);
	read(traits->m_fMaxTurnRate, 14);
	read(traits->m_fGoalToleranceSquared, 22);
	traits->m_fGoalToleranceSquared *= traits->m_fGoalToleranceSquared;
	read(traits->m_fArrival, 23);
	read(traits->m_fMass, 37);
	read(traits->m_fAcceleration, 24);
	read(traits->m_fDeceleration, 25);
	if (!(traits->m_fMass >= Toshi::TMath::FLOATEPSILON))
		traits->m_fMass = 100000.0f;
	delete type.m_pSteerTraits;
	type.m_pSteerTraits = traits;
}

void AUnitFactory::LoadCollisionGeom(AUnitFactoryUnitType& type)
{
	const PProperties* shapes = type.GetSubSection("BoundingGeometry");
	if (shapes == nullptr)
		return;
	for (auto it = shapes->Begin(); it != shapes->End(); ++it)
	{
		const PProperties* shape = it->GetValue()->GetProperties();
		APrim* prim = shape == nullptr ? nullptr : CreatePrim(*shape);
		if (prim == nullptr)
			continue;
		AGeom* geom = CreateGeom(*shape, *prim, it->GetName().GetName());
		type.m_aPrims.Push(prim);
		const PPropertyValue* bone = shape->GetOptionalProperty(Pooled("BoneName"), PPropertyValue::TYPE_TPCSTRING);
		if (bone == nullptr || bone->GetTPCString() == Pooled("Scene Root"))
		{
			type.m_pCollisionTemplate->AddGeom(geom);
			continue;
		}
		// The skeletons have underscores in their names.
		TCString boneName(bone->GetTPCString().GetCString());
		for (int i = 0; i < boneName.Length(); ++i)
		{
			if (boneName[i] == ' ')
				boneName[i] = '_';
		}
		type.m_pCollisionTemplate->AddBoneGeom(geom, Pooled(boneName.GetString(0)));
	}
}
