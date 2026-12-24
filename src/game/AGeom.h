#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/ATransform.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AGeomIntersectResult;
class AGeomRayIntersectResult;
class APrim;

// Collision geometry: a primitive with a place and a name (SimJP.exe). It doesn't own the primitive.
class AGeom : public Toshi::TObject
{
public:
	// Is shown every geometry with its place in the world.
	class ConstVisitor
	{
	public:
		virtual void Visit(const AGeom* geom, const ATransform& transform) = 0; // our name

	protected:
		~ConstVisitor() = default;
	};

	AGeom();
	AGeom(const APrim* prim, const ATransform& transform);
	~AGeom() override;

	Toshi::TClass& GetClass() const override;
	virtual AGeom* Clone() const;
	virtual void UpdateGeom();
	virtual void Traverse(ConstVisitor& visitor, const ATransform& transform) const;
	// Like the two functions below, but at another place. They leave out the geometry's own.
	virtual bool Imp_FindRayIntersect(const ATransform& transform, const Toshi::TVector3& origin,
	                                  const Toshi::TVector3& direction, float maxDistance,
	                                  AGeomRayIntersectResult& result) const;
	virtual bool Imp_FindIntersect(const ATransform& transform, const AGeom* other, const ATransform& otherTransform,
	                               AGeomIntersectResult& result) const;

	// `result` keeps the nearest hit. See APrim::FindPrimRayIntersect for what the distances mean.
	bool FindRayIntersect(const Toshi::TVector3& origin, const Toshi::TVector3& direction, float maxDistance,
	                      AGeomRayIntersectResult& result) const;
	bool FindIntersect(const AGeom* other, AGeomIntersectResult& result) const;

	const APrim* GetPrim() const;
	const ATransform& GetTransform() const;
	void SetTransform(const Toshi::TMatrix44& transform);
	void SetTransform(const ATransform& transform);
	const Toshi::TVector3& GetTranslate() const;
	void SetTranslate(const Toshi::TVector3& translate);
	const Toshi::TPCString& GetName() const;
	void SetName(const Toshi::TPCString& name);

	static Toshi::TClass m_sClass;

protected:
	// Copies have no name; Clone sets it.
	AGeom(const AGeom& other);
	AGeom& operator=(const AGeom& other);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	const APrim* m_pPrim;
	Toshi::TPCString m_sName;
	ATransform m_oTransform;
};

JPOG_ASSERT_SIZE(AGeom, 0x4C);
