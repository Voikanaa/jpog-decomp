#pragma once

#include "common/layout.h"
#include "game/AGeom.h"
#include "toshi/kernel/containers/TArray.h"

class AAnimatableObject;
class AGeomTemplate;

// The collision shapes of a single unit (SimJP.exe).
class AGeomTemplateInstance : public AGeom
{
public:
	// A shape of the template at the place of its bone.
	class BoneGeomInstance : public AGeom
	{
	public:
		BoneGeomInstance();
		BoneGeomInstance(const AGeom* geom, int index);
		BoneGeomInstance(const BoneGeomInstance& other);
		BoneGeomInstance& operator=(const BoneGeomInstance& other);
		~BoneGeomInstance() override;

		Toshi::TClass& GetClass() const override;
		static Toshi::TClass m_sClass;

		void UpdateGeom() override;
		void Traverse(ConstVisitor& visitor, const ATransform& transform) const override;
		// These two take the bone's transform.
		bool Imp_FindRayIntersect(const ATransform& transform, const Toshi::TVector3& origin,
		                          const Toshi::TVector3& direction, float maxDistance,
		                          AGeomRayIntersectResult& result) const override;
		// Quirk `geometry-place`: leaves out the place of the shape itself, as in the original.
		bool Imp_FindIntersect(const ATransform& transform, const AGeom* other, const ATransform& otherTransform,
		                       AGeomIntersectResult& result) const override;

		void Set(const AGeom* geom, int index);
		const AGeom* GetGeom() const;

	private:
		static Toshi::TObject* TSTDCALL CreateObject();
		static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
		static void TSTDCALL InitialiseStatic();
		static void TSTDCALL DeinitialiseStatic();

		friend class AGeomTemplateInstance;

		const AGeom* m_pGeom;
		int m_iIndex; // in the template
	};

	AGeomTemplateInstance();
	AGeomTemplateInstance(const AGeomTemplate* geomTemplate, AAnimatableObject* object);
	AGeomTemplateInstance(const AGeomTemplateInstance& other);
	AGeomTemplateInstance& operator=(const AGeomTemplateInstance& other);
	~AGeomTemplateInstance() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void UpdateGeom() override; // moves the shapes to their bones
	// Shows the shapes, and then this object itself.
	void Traverse(ConstVisitor& visitor, const ATransform& transform) const override;
	bool Imp_FindRayIntersect(const ATransform& transform, const Toshi::TVector3& origin,
	                          const Toshi::TVector3& direction, float maxDistance,
	                          AGeomRayIntersectResult& result) const override;
	// Quirk `geometry-bone`: shapes with a bone are tested where they are in the template, not at their bone, as in the
	// original.
	bool Imp_FindIntersect(const ATransform& transform, const AGeom* other, const ATransform& otherTransform,
	                       AGeomIntersectResult& result) const override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void CreateBoneInstances();
	void UpdateBoneGeom();

	const AGeomTemplate* m_pTemplate;
	AAnimatableObject* m_pObject;
	int m_iLastBoneGeom; // -1 for none
	Toshi::TArray<BoneGeomInstance> m_aBoneGeoms;
};

JPOG_ASSERT_SIZE(AGeomTemplateInstance::BoneGeomInstance, 0x54);
JPOG_ASSERT_SIZE(AGeomTemplateInstance, 0x68);
