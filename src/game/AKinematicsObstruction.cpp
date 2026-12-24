#include "game/AKinematicsObstruction.h"

#include "game/AUnitFactoryUnitType.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TQuaternion.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TVector3;

JPOG_DEFINE_ABSTRACT_CLASS(AKinematicsObstruction, TObject)
JPOG_DEFINE_CLASS(AKinematicsObstructionCircle, AKinematicsObstruction)

AKinematicsObstruction::AKinematicsObstruction() = default;
AKinematicsObstruction::~AKinematicsObstruction() = default;

AKinematicsObstructionCircle::AKinematicsObstructionCircle()
    : m_oPosition(0.0f, 0.0f, 0.0f), m_fHardRadius(0.0f), m_fSoftRadius(0.0f)
{
}

AKinematicsObstructionCircle::~AKinematicsObstructionCircle() = default;

bool AKinematicsObstructionCircle::Initialise(const TVector3& position, const Toshi::TQuaternion& rotation,
                                              const PProperties* properties)
{
	const bool hasPosition = AUnitFactoryUnitType::GetUnitAttribute(m_oPosition, "Position", properties);
	if (m_oPosition.MagnitudeSq() > 0.0f)
		Toshi::TQuaternion::RotateVector(m_oPosition, rotation, m_oPosition);
	m_oPosition.Add(position);
	const bool hasHardRadius = AUnitFactoryUnitType::GetUnitAttribute(m_fHardRadius, "HardRadius", properties);
	const bool hasSoftRadius = AUnitFactoryUnitType::GetUnitAttribute(m_fSoftRadius, "SoftRadius", properties);
	return hasPosition && hasHardRadius && hasSoftRadius;
}

void AKinematicsObstructionCircle::AffectUnit(const TVector3&, TVector3& position, TVector3& direction)
{
	TVector3 outwards(position);
	outwards.Subtract(m_oPosition);
	outwards.y = 0.0f;
	const float distanceSq = outwards.MagnitudeSq();
	const float hardRadiusSq = m_fHardRadius * m_fHardRadius;
	const float softRadiusSq = m_fSoftRadius * m_fSoftRadius;
	if (distanceSq >= softRadiusSq)
		return;

	float distance = std::sqrt(distanceSq);
	if (distanceSq < hardRadiusSq)
	{
		if (distance > 0.0f)
		{
			outwards.Divide(distance);
		}
		else
		{
			outwards = direction;
			outwards.y = 0.0f;
			outwards.Normalise();
		}
		const float height = position.y;
		position = outwards;
		position.Multiply(m_fHardRadius);
		position.Add(m_oPosition);
		position.y = height;
		distance = m_fHardRadius;
	}
	else
	{
		outwards.Divide(distance);
	}

	// The closer it is, the more it goes along the circle, on the side that it already goes to.
	const float strength = (m_fSoftRadius - distance) / (m_fSoftRadius - m_fHardRadius);
	if (TVector3::DotProduct(outwards, direction) >= 0.0f)
		return;
	TVector3 cross;
	cross.CrossProduct(direction, outwards);
	outwards.RotateY(cross.y >= 0.0f ? -TMath::PI * 0.5f : TMath::PI * 0.5f);
	direction = direction * (1.0f - strength) + outwards * strength;
	direction.Normalise();
}

float AKinematicsObstructionCircle::GetEarlyStopRadius(const TVector3& position)
{
	const TVector3 offset = position - m_oPosition;
	return offset.MagnitudeSq() < m_fSoftRadius * m_fSoftRadius ? m_fSoftRadius : 0.0f;
}

AKinematicsObstructionArray::AKinematicsObstructionArray() : m_aObstructions(10, 0)
{
}

AKinematicsObstructionArray::AKinematicsObstructionArray(const AKinematicsObstructionArray& other) = default;

AKinematicsObstructionArray& AKinematicsObstructionArray::operator=(const AKinematicsObstructionArray& other) = default;

AKinematicsObstructionArray::~AKinematicsObstructionArray()
{
	DeleteAll();
}

bool AKinematicsObstructionArray::Initialise(const TVector3& position, const TVector3& direction,
                                             const PProperties* properties)
{
	if (properties == nullptr)
		return false;
	DeleteAll(); // the original leaks those it had
	Toshi::TQuaternion rotation;
	rotation.SetVectorDirection(direction, TVector3::VEC_POSX);
	int count = 0;
	AUnitFactoryUnitType::GetUnitAttribute(count, "NumObstructions", properties);
	bool isValid = true;
	for (int i = 0; i < count; ++i)
	{
		const PProperties* section = AUnitFactoryUnitType::GetSubSection("Obstruction", i, properties);
		TPCString type;
		if (section == nullptr || !AUnitFactoryUnitType::GetUnitAttribute(type, "Type", section))
		{
			isValid = false;
			continue;
		}
		const TClass* obstructionClass =
		    TClass::Find(type.GetCString().GetString(0), &AKinematicsObstruction::m_sClass);
		auto* obstruction = obstructionClass == nullptr
		                        ? nullptr // the original would also crash with the abstract class
		                        : static_cast<AKinematicsObstruction*>(obstructionClass->CreateObject());
		if (obstruction == nullptr)
		{
			isValid = false;
			continue;
		}
		m_aObstructions.Push(obstruction);
		if (!obstruction->Initialise(position, rotation, section))
			isValid = false;
	}
	if (!isValid)
		DeleteAll();
	return isValid;
}

void AKinematicsObstructionArray::DeleteAll()
{
	for (int i = 0; i < m_aObstructions.GetNumElements(); ++i)
		delete m_aObstructions[i];
	m_aObstructions.Clear();
}

int AKinematicsObstructionArray::Size() const
{
	return m_aObstructions.GetNumElements();
}

AKinematicsObstruction* AKinematicsObstructionArray::operator[](int index)
{
	return m_aObstructions[index];
}

void AKinematicsObstructionArray::AffectUnit(const TVector3& oldPosition, TVector3& position, TVector3& direction)
{
	for (int i = 0; i < Size(); ++i)
		m_aObstructions[i]->AffectUnit(oldPosition, position, direction);
}

float AKinematicsObstructionArray::GetEarlyStopRadius(const TVector3& position)
{
	float radius = 0.0f;
	for (int i = 0; i < Size(); ++i)
		radius = std::max(radius, m_aObstructions[i]->GetEarlyStopRadius(position));
	return radius;
}
