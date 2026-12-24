#include "game/ACollider2D.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;

JPOG_DEFINE_CLASS(ACollider2D, TObject)

ACollider2D::ACollider2D() = default;
ACollider2D::~ACollider2D() = default;

void ACollider2D::CreateBoundingBox(const TVector2& centre, const TVector2& direction, const float& width,
                                    const float& length)
{
	const float halfWidth = width * 0.5f;
	const float halfLength = length * 0.5f;
	TVector2 across = direction;
	across.SetPerpendicular();
	TVector2 corners[] = {
	    centre + direction * halfLength - across * halfWidth, centre + direction * halfLength + across * halfWidth,
	    centre + direction * -halfLength + across * halfWidth, centre + direction * -halfLength - across * halfWidth};
	CreateBoundingBox(corners);
}

void ACollider2D::CreateBoundingBox(TVector2* corners)
{
	for (int i = 0; i < 4; ++i)
	{
		m_aSides[i].m_oStart = corners[i];
		m_aSides[i].m_oEnd = corners[(i + 1) % 4];
	}
}

bool ACollider2D::IsInsideBox(const TVector2& point, const float&, const TVector2&)
{
	for (const auto& side : m_aSides)
	{
		TVector2 inwards = side.m_oEnd - side.m_oStart;
		inwards.SetPerpendicular();
		if (!(TVector2::DotProduct(point - side.m_oStart, inwards) >= 0.0f))
			return false;
	}
	return true;
}

const TVector2& ACollider2D::GetPosition(const int& corner)
{
	return m_aSides[corner].m_oStart;
}

void ACollider2D::Debug_DrawCollisionObject(const Toshi::TVector3&)
{
}
