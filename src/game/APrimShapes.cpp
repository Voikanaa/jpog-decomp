#include "game/APrimShapes.h"

#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TSphere;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(APrimSphere, APrim)
JPOG_DEFINE_CLASS(APrimBox, APrim)
JPOG_DEFINE_CLASS(APrimCapsule, APrim)
JPOG_DEFINE_CLASS(APrimComposite, APrim)
JPOG_DEFINE_ABSTRACT_CLASS(APrimPlugin, APrim)

APrimSphere::APrimSphere() : APrim(PRIM_SPHERE), m_fRadius(0.0f)
{
}

APrimSphere::APrimSphere(float radius) : APrim(PRIM_SPHERE), m_fRadius(radius)
{
}

APrimSphere::APrimSphere(const APrimSphere& other) = default;
APrimSphere::~APrimSphere() = default;

void APrimSphere::GetBoundingSphere(TSphere& sphere) const
{
	sphere.Set(TVector3::VEC_ZERO, m_fRadius);
}

void APrimSphere::Set(float radius)
{
	m_fRadius = radius;
}

float APrimSphere::GetRadius() const
{
	return m_fRadius;
}

APrimBox::APrimBox() : APrim(PRIM_BOX), m_oSide(TVector3::VEC_ZERO), m_oSideDiv2(TVector3::VEC_ZERO)
{
}

APrimBox::APrimBox(const TVector3& side) : APrim(PRIM_BOX), m_oSide(side), m_oSideDiv2(side / 2.0f)
{
}

APrimBox::APrimBox(const APrimBox& other) = default;
APrimBox::~APrimBox() = default;

void APrimBox::GetBoundingSphere(TSphere& sphere) const
{
	const float radius = std::max({std::fabs(m_oSideDiv2.x), std::fabs(m_oSideDiv2.y), std::fabs(m_oSideDiv2.z)});
	sphere.Set(TVector3::VEC_ZERO, radius);
}

void APrimBox::Set(const TVector3& side)
{
	m_oSide = side;
	m_oSideDiv2 = m_oSide / 2.0f;
}

const TVector3& APrimBox::GetSide() const
{
	return m_oSide;
}

const TVector3& APrimBox::GetSideDiv2() const
{
	return m_oSideDiv2;
}

APrimCapsule::APrimCapsule() : APrim(PRIM_CAPSULE), m_fRadius(0.0f), m_fLength(0.0f)
{
}

APrimCapsule::APrimCapsule(float length, float radius) : APrim(PRIM_CAPSULE), m_fRadius(radius), m_fLength(length)
{
}

APrimCapsule::APrimCapsule(const APrimCapsule& other) = default;
APrimCapsule::~APrimCapsule() = default;

void APrimCapsule::GetBoundingSphere(TSphere& sphere) const
{
	sphere.Set(TVector3::VEC_ZERO, m_fLength / 2.0f + m_fRadius);
}

void APrimCapsule::Set(float length, float radius)
{
	m_fLength = length;
	m_fRadius = radius;
}

void APrimCapsule::SetLength(float length)
{
	m_fLength = length;
}

void APrimCapsule::SetRadius(float radius)
{
	m_fRadius = radius;
}

float APrimCapsule::GetLength() const
{
	return m_fLength;
}

float APrimCapsule::GetLengthDiv2() const
{
	return m_fLength / 2.0f;
}

float APrimCapsule::GetRadius() const
{
	return m_fRadius;
}

APrimComposite::APrimComposite() : APrim(PRIM_COMPOSITE), m_Children(10, 0)
{
}

APrimComposite::~APrimComposite() = default;

void APrimComposite::GetBoundingSphere(TSphere& sphere) const
{
	sphere.Set(TVector3::VEC_ZERO, 0.0f);
}

int APrimComposite::GetChildCount() const
{
	return m_Children.GetNumElements();
}

const APrimComposite::Child& APrimComposite::GetChild(int index) const
{
	return m_Children[index];
}

APrimPlugin::APrimPlugin() : APrim(PRIM_PLUGIN)
{
}

APrimPlugin::APrimPlugin(const APrimPlugin& other) = default;
APrimPlugin::~APrimPlugin() = default;

bool APrimPlugin::IsPrimIntersectSupported(const APrim* other) const
{
	return other->GetPrimType() != PRIM_PLUGIN;
}
