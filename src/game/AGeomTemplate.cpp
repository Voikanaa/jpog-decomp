#include "game/AGeomTemplate.h"

#include "game/AGeom.h"
#include "game/AGeomTemplateInstance.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TPCString;

JPOG_DEFINE_CLASS(AGeomTemplate, TObject)

AGeomTemplate::AGeomTemplate() : m_iLastBoneGeom(-1), m_aGeoms(10, 0), m_aBoneGeoms(10, 0)
{
}

AGeomTemplate::~AGeomTemplate()
{
	for (int i = 0; i < m_aGeoms.GetNumElements(); ++i)
		delete m_aGeoms[i];
	for (int i = 0; i < m_aBoneGeoms.GetNumElements(); ++i)
		delete m_aBoneGeoms[i].geom;
}

void AGeomTemplate::AddGeom(AGeom* geom)
{
	m_aGeoms.Push(geom);
}

void AGeomTemplate::AddBoneGeom(AGeom* geom, const TPCString& boneName)
{
	++m_iLastBoneGeom;
	jpog::BoneGeom boneGeom;
	boneGeom.geom = geom;
	boneGeom.boneName = boneName;
	m_aBoneGeoms.Push(boneGeom);
}

AGeomTemplateInstance* AGeomTemplate::CreateInstance(AAnimatableObject* object) const
{
	return new AGeomTemplateInstance(this, object);
}
