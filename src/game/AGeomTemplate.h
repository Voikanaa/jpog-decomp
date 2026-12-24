#pragma once

#include "common/layout.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AAnimatableObject;
class AGeom;
class AGeomTemplateInstance;

namespace jpog
{

struct BoneGeom
{
	AGeom* geom = nullptr;
	Toshi::TPCString boneName;
	int bone = -1; // looked up when it is first needed
};

} // namespace jpog

// The collision shapes of a unit type (SimJP.exe), which this class owns: some have a fixed place in the unit, the
// others follow a bone.
class AGeomTemplate : public Toshi::TObject
{
public:
	AGeomTemplate();
	AGeomTemplate(const AGeomTemplate&) = delete;
	AGeomTemplate& operator=(const AGeomTemplate&) = delete;
	~AGeomTemplate() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void AddGeom(AGeom* geom);
	void AddBoneGeom(AGeom* geom, const Toshi::TPCString& boneName);

	// The object has the bones; without one those shapes are left out.
	AGeomTemplateInstance* CreateInstance(AAnimatableObject* object) const;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	friend class AGeomTemplateInstance;

	int m_iLastBoneGeom; // -1 for none
	Toshi::TArray<AGeom*> m_aGeoms;
	mutable Toshi::TArray<jpog::BoneGeom> m_aBoneGeoms;
};

JPOG_ASSERT_SIZE(AGeomTemplate, 0x28);
