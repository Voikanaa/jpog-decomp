#include "game/AFossilHuntRegion.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AFossilHuntRegion, TObject)

AFossilHuntRegion::AFossilHuntRegion() : m_oPosition(0.0f, 0.0f) // the original leaves the position unset
{
}

AFossilHuntRegion::~AFossilHuntRegion() = default;

Toshi::TPCString AFossilHuntRegion::GetName() const
{
	return m_sName;
}

Toshi::TLString AFossilHuntRegion::GetTitle() const
{
	return m_sTitle;
}

const Toshi::TVector2& AFossilHuntRegion::GetPosition() const
{
	return m_oPosition;
}

void AFossilHuntRegion::ConvertTextureName(TCString& name)
{
	const int slash = name.Find('/', 0);
	if (slash != -1)
		name[slash] = '_';
	const int extension = name.Length() - 4;
	if (extension >= 0 && name[extension] == '.') // the original doesn't check the length
		name.Truncate(extension);
	if (Toshi::TSystem::StringCompare(name.GetString(0), "Fosl", 4) == 0)
		name.Format("Fsl%s", name.GetString(4));
}
