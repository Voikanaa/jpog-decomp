#pragma once

#include "game/APrim.h"
#include "game/ATransform.h"

// The shapes a collision primitive can have (SimJP.exe).

class APrimSphere : public APrim
{
public:
	APrimSphere();
	explicit APrimSphere(float radius);
	APrimSphere(const APrimSphere& other);
	APrimSphere& operator=(const APrimSphere& other) = default;
	~APrimSphere() override;

	Toshi::TClass& GetClass() const override;
	void GetBoundingSphere(Toshi::TSphere& sphere) const override;

	void Set(float radius);
	float GetRadius() const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fRadius;
};

class APrimBox : public APrim
{
public:
	APrimBox();
	explicit APrimBox(const Toshi::TVector3& side);
	APrimBox(const APrimBox& other);
	APrimBox& operator=(const APrimBox& other) = default;
	~APrimBox() override;

	Toshi::TClass& GetClass() const override;
	// Too small: its radius is half the longest side, so the corners stick out, as in the original.
	void GetBoundingSphere(Toshi::TSphere& sphere) const override;

	void Set(const Toshi::TVector3& side);
	// The lengths of the sides, and half of them.
	const Toshi::TVector3& GetSide() const;
	const Toshi::TVector3& GetSideDiv2() const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TVector3 m_oSide;
	Toshi::TVector3 m_oSideDiv2;
};

// A cylinder along the z axis with round ends; the length is that of the cylinder.
class APrimCapsule : public APrim
{
public:
	APrimCapsule();
	APrimCapsule(float length, float radius);
	APrimCapsule(const APrimCapsule& other);
	APrimCapsule& operator=(const APrimCapsule& other) = default;
	~APrimCapsule() override;

	Toshi::TClass& GetClass() const override;
	void GetBoundingSphere(Toshi::TSphere& sphere) const override;

	void Set(float length, float radius);
	void SetLength(float length);
	void SetRadius(float radius);
	float GetLength() const;
	float GetLengthDiv2() const;
	float GetRadius() const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fRadius;
	float m_fLength;
};

// Several primitives that move together. It doesn't own them.
class APrimComposite : public APrim
{
public:
	struct Child
	{
		const APrim* prim;
		ATransform transform;
	};

	APrimComposite();
	APrimComposite(const APrimComposite& other) = default;
	APrimComposite& operator=(const APrimComposite& other) = default;
	~APrimComposite() override;

	Toshi::TClass& GetClass() const override;
	// Always a point, as in the original.
	void GetBoundingSphere(Toshi::TSphere& sphere) const override;

	// Inline in the original (our name).
	void AddChild(const APrim* prim, const ATransform& transform) { m_Children.Push({prim, transform}); }
	int GetChildCount() const;
	const Child& GetChild(int index) const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TArray<Child> m_Children;
};

// A primitive that does its own tests, such as all of the park's walls.
class APrimPlugin : public APrim
{
public:
	APrimPlugin();
	APrimPlugin(const APrimPlugin& other);
	APrimPlugin& operator=(const APrimPlugin& other) = default;
	~APrimPlugin() override;

	Toshi::TClass& GetClass() const override;
	virtual bool FindIntersect(const ATransform* transform, const APrim* other, const ATransform* otherTransform,
	                           APrimIntersectResult* result) const = 0;
	virtual float FindRayIntersect(const ATransform* transform, const Toshi::TVector3& origin,
	                               const Toshi::TVector3& direction, RayIntersectList& list, float maxDistance,
	                               int maxCount) const = 0;
	// Everything but other plugins. The tests ask, but don't act on the answer.
	virtual bool IsPrimIntersectSupported(const APrim* other) const;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(APrimSphere, 0xC);
JPOG_ASSERT_SIZE(APrimBox, 0x20);
JPOG_ASSERT_SIZE(APrimCapsule, 0x10);
JPOG_ASSERT_SIZE(APrimComposite::Child, 0x44);
JPOG_ASSERT_SIZE(APrimComposite, 0x18);
JPOG_ASSERT_SIZE(APrimPlugin, 0x8);
