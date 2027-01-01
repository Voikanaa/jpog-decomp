// The tests between collision primitives, and between a ray and a primitive.

#include "game/APrimIntersectResult.h"
#include "game/APrimShapes.h"
#include "toshi/kernel/math/TMath.h"

#include <cmath>
#include <initializer_list>
#include <limits>

using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TVector3;

namespace
{

// A number in a register of the x87 processor, set to float precision as the game does: rounded like
// a float, but with a much larger range. Rays reach as far as the largest float, so their squares only
// fit in such a register.
class RegisterFloat
{
public:
	RegisterFloat(float value) : m_Value(value) {}

	// The value in memory, where it can become infinite.
	float Store() const
	{
		if (std::fabs(m_Value) > static_cast<double>(std::numeric_limits<float>::max()))
			return std::copysign(std::numeric_limits<float>::infinity(), m_Value > 0.0 ? 1.0f : -1.0f);
		return static_cast<float>(m_Value);
	}

	RegisterFloat operator-() const { return Rounded(-m_Value); }
	RegisterFloat operator+(RegisterFloat other) const { return Rounded(m_Value + other.m_Value); }
	RegisterFloat operator*(RegisterFloat other) const { return Rounded(m_Value * other.m_Value); }
	RegisterFloat operator/(RegisterFloat other) const { return Rounded(m_Value / other.m_Value); }
	RegisterFloat SquareRoot() const { return Rounded(std::sqrt(m_Value)); }

private:
	static RegisterFloat Rounded(double value)
	{
		RegisterFloat result(0.0f);
		const double magnitude = std::fabs(value);
		if (magnitude >= static_cast<double>(std::numeric_limits<float>::min()) && magnitude < 1e38)
		{
			result.m_Value = static_cast<double>(static_cast<float>(value));
		}
		else if (value == 0.0 || !std::isfinite(value))
		{
			result.m_Value = value;
		}
		else
		{
			int exponent = 0;
			const double fraction = std::frexp(value, &exponent);
			result.m_Value = std::ldexp(static_cast<double>(static_cast<float>(fraction)), exponent);
		}
		return result;
	}

	double m_Value;
};

const TVector3& GetPosition(const ATransform& transform)
{
	return transform.AsBasisVector3(3);
}

// Shortens the part of the ray inside a box, [enter, leave], to what is on the inner side of one of its
// planes: where `speed` * t >= `distance`. False if nothing is left.
bool ClipToPlane(float speed, float distance, float& enter, float& leave)
{
	if (speed == 0.0f)
		return !(distance > 0.0f);
	if (speed < 0.0f)
	{
		if (distance > enter * speed)
			return false;
		if (distance > leave * speed)
			leave = distance / speed;
		return true;
	}
	if (distance > leave * speed)
		return false;
	if (distance > enter * speed)
		enter = distance / speed;
	return true;
}

// The hits FindPrimLineIntersect_Capsule finds, two at most.
class CapsuleHits
{
public:
	CapsuleHits(float* results, float scale) : m_pResults(results), m_fScale(scale) {}

	void Add(float distance) { m_pResults[m_iCount++] = distance * m_fScale; }
	int GetCount() const { return m_iCount; }
	bool IsFull() const { return m_iCount == 2; }

private:
	float* m_pResults;
	float m_fScale;
	int m_iCount = 0;
};

} // namespace

// Every shape's test against a sphere ends here.
bool APrim::Basic_Sphere_Sphere(const TVector3& centreA, float radiusA, const TVector3& centreB, float radiusB,
                                APrimIntersectResult* result)
{
	const TVector3 offset = centreB - centreA;
	const float distanceSq = offset.MagnitudeSq();
	const float reach = radiusB + radiusA;
	if (distanceSq > reach * reach)
		return false;
	if (result == nullptr)
		return true;
	if (!(distanceSq > TMath::FLOATEPSILON))
	{
		// The same place: any direction will do.
		result->AddContact(centreA, TVector3::VEC_POSZ, reach);
		return true;
	}
	const float distance = std::sqrt(distanceSq);
	const float toContact = (radiusA - radiusB + distance) * 0.5f; // the middle of the overlap
	TVector3 normal = offset;
	normal.Divide(distance);
	TVector3 position = normal * toContact;
	position.Add(centreA);
	result->AddContact(position, normal, reach - distance);
	return true;
}

bool APrim::TestPrimIntersect_Sphere_Sphere(const APrim* a, const ATransform* transformA, const APrim* b,
                                            const ATransform* transformB, APrimIntersectResult* result)
{
	return Basic_Sphere_Sphere(GetPosition(*transformA), static_cast<const APrimSphere*>(a)->GetRadius(),
	                           GetPosition(*transformB), static_cast<const APrimSphere*>(b)->GetRadius(), result);
}

// Kept from the original: a sphere whose centre is exactly on the box's surface doesn't touch it, the
// normal points to the box's centre instead of its surface, and from inside a box the way out is through
// the side the centre is furthest along, even if another side is nearer.
bool APrim::TestPrimIntersect_Sphere_Box(const APrim* a, const ATransform* transformA, const APrim* b,
                                         const ATransform* transformB, APrimIntersectResult* result)
{
	const float radius = static_cast<const APrimSphere*>(a)->GetRadius();
	const TVector3& half = static_cast<const APrimBox*>(b)->GetSideDiv2();
	const TVector3& centre = GetPosition(*transformA);
	const TVector3 offset = centre - GetPosition(*transformB);

	// The sphere's centre in the box's space.
	float local[3];
	for (int axis = 0; axis < 3; ++axis)
		local[axis] = TVector3::DotProduct(transformB->AsBasisVector3(axis), offset);

	const float halfSides[3] = {half.x, half.y, half.z};
	bool isInside = true;
	float distanceSq = 0.0f;
	for (int axis = 0; axis < 3; ++axis)
	{
		float outside = 0.0f;
		if (local[axis] < -halfSides[axis])
			outside = local[axis] + halfSides[axis];
		else if (local[axis] > halfSides[axis])
			outside = local[axis] - halfSides[axis];
		else
			continue;
		isInside = false;
		distanceSq = outside * outside + distanceSq;
	}

	if (!isInside && !(radius * radius > distanceSq && distanceSq >= TMath::FLOATEPSILON))
		return false;
	if (result == nullptr)
		return true;

	if (!isInside)
	{
		const float distance = std::sqrt(distanceSq);
		TVector3 normal = offset;
		normal.Multiply(-1.0f);
		normal.Normalise();
		TVector3 position = normal * distance;
		position.Add(centre);
		result->AddContact(position, normal, radius - distance);
		return true;
	}

	int furthestAxis = 0;
	float furthest = -1.0f;
	for (int axis = 0; axis < 3; ++axis)
	{
		const float along = std::fabs(local[axis]);
		if (furthest < along)
		{
			furthest = along;
			furthestAxis = axis;
		}
	}
	TVector3 localNormal = TVector3::VEC_ZERO;
	localNormal(static_cast<unsigned int>(furthestAxis)) = local[furthestAxis] > 0.0f ? -1.0f : 1.0f;
	TVector3 normal;
	TMatrix44::RotateVector(normal, *transformB, localNormal);
	result->AddContact(centre, normal, halfSides[furthestAxis] - furthest + radius);
	return true;
}

// Tests against the sphere around the point of the capsule's axis that is nearest.
bool APrim::TestPrimIntersect_Sphere_Capsule(const APrim* a, const ATransform* transformA, const APrim* b,
                                             const ATransform* transformB, APrimIntersectResult* result)
{
	const APrimCapsule* capsule = static_cast<const APrimCapsule*>(b);
	TVector3 axis;
	TMatrix44::RotateVector(axis, *transformB, TVector3::VEC_POSZ);
	const TVector3 offset = GetPosition(*transformA) - GetPosition(*transformB);
	float along = TVector3::DotProduct(axis, offset);
	const float halfLength = capsule->GetLengthDiv2();
	TMath::Clip(along, -halfLength, halfLength);
	const TVector3 nearest = GetPosition(*transformB) + axis * along;
	return Basic_Sphere_Sphere(GetPosition(*transformA), static_cast<const APrimSphere*>(a)->GetRadius(), nearest,
	                           capsule->GetRadius(), result);
}

// Quirk `geometry-composite`: `result` gets no contacts; it only makes the test go on after the first hit.
bool APrim::TestPrimIntersect_Composite_Prim(const APrim* a, const ATransform* transformA, const APrim* b,
                                             const ATransform* transformB, APrimIntersectResult* result)
{
	const APrimComposite* composite = static_cast<const APrimComposite*>(a);
	const int count = composite->GetChildCount();
	bool intersects = false;
	for (int i = 0; i < count; ++i)
	{
		const APrimComposite::Child& child = composite->GetChild(i);
		const ATransform transform(*transformA, child.transform);
		if (TestPrimIntersect(child.prim, &transform, b, transformB))
			intersects = true;
		if (result == nullptr && intersects)
			break;
	}
	return intersects;
}

bool APrim::TestPrimIntersect_Plugin_Prim(const APrim* a, const ATransform* transformA, const APrim* b,
                                          const ATransform* transformB, APrimIntersectResult* result)
{
	const APrimPlugin* plugin = static_cast<const APrimPlugin*>(a);
	plugin->IsPrimIntersectSupported(b);
	return plugin->FindIntersect(transformA, b, transformB, result);
}

float APrim::FindPrimRayIntersect_Sphere(const APrim* prim, const ATransform* transform, const TVector3& origin,
                                         const TVector3& direction, RayIntersectList& list, float, int)
{
	const float length = direction.Magnitude();
	if (!(length > TMath::FLOATEPSILON))
		return -1.0f;
	TVector3 unitDirection = direction;
	unitDirection.Divide(length);
	float enter = 0.0f;
	float leave = 0.0f;
	const int count = TMath::RayVsCircle3D(origin, unitDirection, GetPosition(*transform),
	                                       static_cast<const APrimSphere*>(prim)->GetRadius(), enter, leave);
	if (count <= 0)
		return -1.0f;
	list.Push(enter);
	if (count > 1)
		list.Push(leave);
	return enter;
}

float APrim::FindPrimRayIntersect_Box(const APrim* prim, const ATransform* transform, const TVector3& origin,
                                      const TVector3& direction, RayIntersectList& list, float, int)
{
	ATransform toLocal = *transform;
	toLocal.InvertOrthogonal();
	TVector3 start;
	TVector3 speed;
	TMatrix44::TransformVector(start, toLocal, origin);
	TMatrix44::RotateVector(speed, toLocal, direction);
	const TVector3& half = static_cast<const APrimBox*>(prim)->GetSideDiv2();

	float enter = -TMath::MAXFLOAT;
	float leave = TMath::MAXFLOAT;
	if (!ClipToPlane(speed.x, -start.x - half.x, enter, leave) ||
	    !ClipToPlane(-speed.x, start.x - half.x, enter, leave) ||
	    !ClipToPlane(speed.y, -start.y - half.y, enter, leave) ||
	    !ClipToPlane(-speed.y, start.y - half.y, enter, leave) ||
	    !ClipToPlane(speed.z, -start.z - half.z, enter, leave) ||
	    !ClipToPlane(-speed.z, start.z - half.z, enter, leave))
		return -1.0f;
	list.Push(enter);
	list.Push(leave);
	return enter;
}

float APrim::FindPrimRayIntersect_Capsule(const APrim* prim, const ATransform* transform, const TVector3& origin,
                                          const TVector3& direction, RayIntersectList& list, float maxDistance,
                                          int maxCount)
{
	const APrimCapsule* capsule = static_cast<const APrimCapsule*>(prim);
	if (!(capsule->GetLength() >= TMath::FLOATEPSILON))
	{
		const APrimSphere sphere(capsule->GetRadius());
		return FindPrimRayIntersect_Sphere(&sphere, transform, origin, direction, list, maxDistance, maxCount);
	}

	float hits[2] = {};
	const int count = FindPrimLineIntersect_Capsule(capsule, transform, origin, direction * maxDistance, hits);
	float nearest = TMath::MAXFLOAT;
	bool isHit = false;
	for (int i = 0; i < count; ++i)
	{
		list.Push(hits[i]);
		if (nearest > hits[i] && hits[i] >= 0.0f)
		{
			nearest = hits[i];
			isHit = true;
		}
	}
	return isHit ? nearest : -1.0f;
}

float APrim::FindPrimRayIntersect_Composite(const APrim* prim, const ATransform* transform, const TVector3& origin,
                                            const TVector3& direction, RayIntersectList& list, float maxDistance,
                                            int maxCount)
{
	const APrimComposite* composite = static_cast<const APrimComposite*>(prim);
	const int count = composite->GetChildCount();
	float nearest = TMath::MAXFLOAT;
	bool isHit = false;
	for (int i = 0; i < count; ++i)
	{
		const APrimComposite::Child& child = composite->GetChild(i);
		const ATransform childTransform(*transform, child.transform);
		const float distance =
		    Imp_FindPrimRayIntersect(child.prim, &childTransform, origin, direction, list, maxDistance, maxCount);
		if (distance > 0.0f && nearest > distance)
		{
			nearest = distance;
			isHit = true;
		}
	}
	return isHit ? nearest : -1.0f;
}

float APrim::FindPrimRayIntersect_Plugin(const APrim* prim, const ATransform* transform, const TVector3& origin,
                                         const TVector3& direction, RayIntersectList& list, float maxDistance,
                                         int maxCount)
{
	return static_cast<const APrimPlugin*>(prim)->FindRayIntersect(transform, origin, direction, list, maxDistance,
	                                                               maxCount);
}

// The line's points are start + t * extent. Solves for the cylinder's side first, then for the round ends at
// z = 0 and z = length, until there are two hits.
//
// Quirk `geometry-line`: kept from the original, which so gives wrong answers for most lines: it takes the line's own
// length for the capsule's, puts the capsule's lower end at the origin, not its middle, and expects a direction of
// length 1 but doesn't shorten it, so that long lines count as parallel to the axis.
int APrim::FindPrimLineIntersect_Capsule(const APrimCapsule* capsule, const ATransform* transform,
                                         const TVector3& start, const TVector3& extent, float* const results)
{
	const RegisterFloat ex = extent.x;
	const RegisterFloat ey = extent.y;
	const RegisterFloat ez = extent.z;
	const RegisterFloat length = (ex * ex + ey * ey + ez * ez).SquareRoot();
	const float storedLength = length.Store();
	if (!(storedLength >= TMath::FLOATEPSILON))
		return 0;

	ATransform toLocal = *transform;
	toLocal.InvertOrthogonal();
	TVector3 localStart;
	TVector3 localDirection;
	TMatrix44::TransformVector(localStart, toLocal, start);
	TMatrix44::RotateVector(localDirection, toLocal, extent);
	const RegisterFloat px = localStart.x;
	const RegisterFloat py = localStart.y;
	const RegisterFloat pz = localStart.z;
	const RegisterFloat dx = localDirection.x;
	const RegisterFloat dy = localDirection.y;
	const RegisterFloat dz = localDirection.z;

	const float scale = (RegisterFloat(1.0f) / length).Store();
	const float radiusSq = capsule->GetRadius() * capsule->GetRadius();
	const auto heightAt = [&](float t) { return (RegisterFloat((dz * t).Store()) + pz).Store(); };

	if (std::fabs(localDirection.z) >= 1.0f - TMath::FLOATEPSILON)
	{
		// Parallel to the axis: through both ends.
		const float discriminant = (-(px * px + py * py) + radiusSq).Store();
		if (!(discriminant >= 0.0f))
			return 0;
		const RegisterFloat root = std::sqrt(discriminant);
		results[0] = (-(pz + root) * scale).Store();
		results[1] = ((-pz + length + root) * scale).Store();
		return 2;
	}

	CapsuleHits hits(results, scale);

	// The side: a * t^2 + 2 * b * t + c = 0.
	const float a = (dx * dx + dy * dy).Store();
	float b = (dx * px + dy * py).Store();
	float c = (px * px + py * py + -RegisterFloat(radiusSq)).Store();
	float discriminant = (RegisterFloat(b) * b + -(RegisterFloat(c) * a)).Store();
	if (!(discriminant >= 0.0f))
		return 0;
	const auto isOnSide = [&](float t)
	{
		const float height = heightAt(t);
		return height >= 0.0f && !(height > storedLength);
	};
	if (discriminant > 0.0f)
	{
		const RegisterFloat root = std::sqrt(discriminant);
		const float inverseA = 1.0f / a;
		for (const RegisterFloat signedRoot : {-root, root})
		{
			const float t = ((signedRoot + -b) * inverseA).Store();
			if (isOnSide(t))
				hits.Add(t);
		}
		if (hits.IsFull())
			return hits.GetCount();
	}
	else
	{
		const float t = -b / a;
		if (isOnSide(t))
		{
			hits.Add(t);
			return hits.GetCount();
		}
	}

	// An end: t^2 + 2 * b * t + c = 0. A NaN counts as one hit, as on the original's processor.
	const auto addEndHits = [&](const auto& isOnEnd)
	{
		const float endDiscriminant = (RegisterFloat(b) * b + -RegisterFloat(c)).Store();
		if (endDiscriminant > 0.0f)
		{
			const RegisterFloat root = std::sqrt(endDiscriminant);
			for (const RegisterFloat signedRoot : {-root, root})
			{
				const float t = (signedRoot + -b).Store();
				if (!hits.IsFull() && isOnEnd(heightAt(t)))
					hits.Add(t);
			}
		}
		else if (!(endDiscriminant < 0.0f) && isOnEnd(heightAt(-b)))
		{
			hits.Add(-b);
		}
	};

	// The end at z = 0.
	b = (dz * pz + b).Store();
	c = (pz * pz + c).Store();
	addEndHits([](float height) { return !(height > 0.0f); });
	if (hits.IsFull())
		return hits.GetCount();

	// The end at z = length.
	const RegisterFloat twicePz = pz + pz;
	b = (-(length * dz) + b).Store();
	c = ((-twicePz + length) * length + c).Store();
	addEndHits([&](float height) { return height >= storedLength; });
	return hits.GetCount();
}

// Unused in the original.
float APrim::PointToSegmentDistSq(const TVector3& point, const Line& line)
{
	TVector3 offset = point - line.start;
	const float along = TVector3::DotProduct(line.extent, offset);
	if (along > 0.0f)
	{
		const float lengthSq = line.extent.MagnitudeSq();
		if (along >= lengthSq)
			offset.Subtract(line.extent);
		else
			offset.Subtract(line.extent * (along / lengthSq));
	}
	return offset.MagnitudeSq();
}
