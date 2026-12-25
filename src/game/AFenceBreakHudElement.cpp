#include "game/AFenceBreakHudElement.h"

#include "game/AConstants.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr int TEXT_WARNING = 0x209A;

} // namespace

JPOG_DEFINE_CLASS(AFenceBreakHudElement, APopupHudElement)

AFenceBreakHudElement::AFenceBreakHudElement() = default;

AFenceBreakHudElement::~AFenceBreakHudElement() = default;

bool AFenceBreakHudElement::Init()
{
	const bool isReady = APopupHudElement::Init();
	SetDefaultPopupFace(TSystem::GetCStringPool()->Get("facebuttonMuldoon"));
	SetDefaultPopupLabel(TEXT_WARNING);
	return isReady;
}

void AFenceBreakHudElement::Trigger()
{
	OnTrigger(AConstants::GetFloatConstant(AConstantTypes::FenceBreakHudElementAppearTime));
}
