#include "game/AAttachedTransform.h"

#include "toshi/render/TSceneObject.h"

using Toshi::TTransformObject;

AAttachedTransform::AAttachedTransform() : m_pTransform(nullptr)
{
}

// The original doesn't set the pointer first, and so deletes whatever was in the memory.
AAttachedTransform::AAttachedTransform(const AAttachedTransform& other) : m_pTransform(nullptr)
{
	Assign(other.m_pTransform);
}

AAttachedTransform& AAttachedTransform::operator=(const AAttachedTransform& other)
{
	Assign(other.m_pTransform);
	return *this;
}

AAttachedTransform::~AAttachedTransform()
{
	delete m_pTransform;
}

void AAttachedTransform::Assign(const TTransformObject* transform)
{
	if (transform == m_pTransform)
		return;
	RemoveTransform();
	if (transform != nullptr)
		m_pTransform = new TTransformObject(*transform);
}

void AAttachedTransform::SetTransformObject(const TTransformObject& transform)
{
	Transform() = transform;
}

void AAttachedTransform::RemoveTransform()
{
	delete m_pTransform;
	m_pTransform = nullptr;
}

bool AAttachedTransform::TransformExists() const
{
	return m_pTransform != nullptr;
}

TTransformObject& AAttachedTransform::Transform()
{
	if (m_pTransform == nullptr)
		m_pTransform = new TTransformObject();
	return *m_pTransform;
}

AAttachedTransform::operator TTransformObject&()
{
	return Transform();
}
