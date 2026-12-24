#pragma once

#include "common/layout.h"

namespace Toshi
{
class TTransformObject;
}

// A transform of its own that is only made when it is needed (SimJP.exe).
class AAttachedTransform
{
public:
	AAttachedTransform();
	AAttachedTransform(const AAttachedTransform& other);
	AAttachedTransform& operator=(const AAttachedTransform& other);
	virtual ~AAttachedTransform();

	// Copies the transform; null removes it.
	void Assign(const Toshi::TTransformObject* transform);
	void SetTransformObject(const Toshi::TTransformObject& transform);
	void RemoveTransform();
	bool TransformExists() const;
	Toshi::TTransformObject& Transform(); // makes one if there is none
	operator Toshi::TTransformObject&();

private:
	Toshi::TTransformObject* m_pTransform;
};

JPOG_ASSERT_SIZE(AAttachedTransform, 8);
