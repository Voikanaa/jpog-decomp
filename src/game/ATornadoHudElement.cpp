#include "game/ATornadoHudElement.h"

#include "game/AConstants.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr int TEXT_WARNING = 0x209C;

} // namespace

JPOG_DEFINE_CLASS(ATornadoHudElement, APopupHudElement)

ATornadoHudElement::ATornadoHudElement() = default;

ATornadoHudElement::~ATornadoHudElement() = default;

bool ATornadoHudElement::Init()
{
	const bool isReady = APopupHudElement::Init();
	SetDefaultPopupFace(TSystem::GetCStringPool()->Get("facebuttonArnold"));
	SetDefaultPopupLabel(TEXT_WARNING);
	return isReady;
}

void ATornadoHudElement::Trigger()
{
	OnTrigger(AConstants::GetFloatConstant(AConstantTypes::TornadoHudElementAppearTime));
}
