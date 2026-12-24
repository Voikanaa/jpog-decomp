#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

// A rectangle on the map in any direction (SimJP.exe).
class ACollider2D : public Toshi::TObject
{
public:
	ACollider2D();
	~ACollider2D() override;

	Toshi::TClass& GetClass() const override;

	// The width is across the direction, the length along it.
	void CreateBoundingBox(const Toshi::TVector2& centre, const Toshi::TVector2& direction, const float& width,
	                       const float& length);
	void CreateBoundingBox(Toshi::TVector2* corners); // four, each side to the left of the next
	bool IsInsideBox(const Toshi::TVector2& point, const float& radius, const Toshi::TVector2& direction);
	const Toshi::TVector2& GetPosition(const int& corner);
	void Debug_DrawCollisionObject(const Toshi::TVector3& colour); // empty in the original

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	struct
	{
		Toshi::TVector2 m_oStart;
		Toshi::TVector2 m_oEnd;
	} m_aSides[4];
};

JPOG_ASSERT_SIZE(ACollider2D, 0x44);
