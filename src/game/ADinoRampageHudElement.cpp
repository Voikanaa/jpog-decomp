#include "game/ADinoRampageHudElement.h"

#include "game/AConstants.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr int TEXT_WARNING = 0x209B;

} // namespace

JPOG_DEFINE_CLASS(ADinoRampageHudElement, APopupHudElement)

ADinoRampageHudElement::ADinoRampageHudElement() = default;

ADinoRampageHudElement::~ADinoRampageHudElement() = default;

bool ADinoRampageHudElement::Init()
{
	const bool isReady = APopupHudElement::Init();
	SetDefaultPopupFace(TSystem::GetCStringPool()->Get("facebuttonMuldoon"));
	SetDefaultPopupLabel(TEXT_WARNING);
	return isReady;
}

void ADinoRampageHudElement::Trigger()
{
	OnTrigger(AConstants::GetFloatConstant(AConstantTypes::DinoRampageHudElementAppearTime));
}
