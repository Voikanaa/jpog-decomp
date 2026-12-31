#include "game/AEndGamePopupState.h"

#include "game/StateLink.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

JPOG_DEFINE_ABSTRACT_CLASS(AEndGamePopupState, AMessagePopupState)

namespace
{

constexpr int TEXT_HEADING = 0x147A;
constexpr int TEXT_MESSAGE = 0x147B;

} // namespace

AEndGamePopupState::AEndGamePopupState(EndGameReason reason)
    : AMessagePopupState(TLString(), TLString(), true, AGUICommands::COMMAND_OK, AGUICommands::COMMAND_NONE,
                         AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, 60.0f)
{
	TLocale* locale = TSystem::GetLocale();
	SetHeading(locale->Get(TEXT_HEADING));
	SetMessage(reason == REASON_WITH_MESSAGE ? locale->Get(TEXT_MESSAGE) : TLString());
}

AEndGamePopupState::~AEndGamePopupState() = default;

void AEndGamePopupState::OnSelection(AGUICommands::eSimJPCommandEnum)
{
	ReturnToExactState(ARootState::m_sClass)->TransferControl(jpog::CreateMainMenuState());
}
