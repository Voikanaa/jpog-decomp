#include "game/ABehavoirSimLOD.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(ABehavoirSimLOD, TObject)

ABehavoirSimLOD::ABehavoirSimLOD() = default;
ABehavoirSimLOD::~ABehavoirSimLOD() = default;

void ABehavoirSimLOD::UpdateBehaviour(AActiveUnit*, ADrivesEnumeration::DRIVES_ENUMERATION, float)
{
}
