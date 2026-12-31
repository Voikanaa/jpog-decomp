#include "game/LeavePark.h"

#include "game/AMissionController.h"
#include "game/ARootStateController.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"

namespace
{

constexpr int TEXT_LEAVE_HEADING = 0x100A;
constexpr int TEXT_LEAVE_QUESTION = 0x140E;
constexpr float QUESTION_TIME = 60.0f; // unused, as it isn't timed

} // namespace

AMessagePopupState* jpog::CreateLeaveParkQuestion()
{
	Toshi::TLocale* locale = Toshi::TSystem::GetLocale();
	return new AMessagePopupState(locale->Get(TEXT_LEAVE_HEADING), locale->Get(TEXT_LEAVE_QUESTION),
	                              AGUICommands::COMMAND_NO, false, AGUICommands::COMMAND_YES, AGUICommands::COMMAND_NO,
	                              AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, QUESTION_TIME);
}

void jpog::AnswerLeaveParkQuestion(const AMessagePopupState::ResponseEvent& answer)
{
	ARootState& current = GetRootStateController().GetCurrentGameState();
	if (answer.m_eCommand != AGUICommands::COMMAND_YES)
		return current.RemoveSelf();
	if (IsMissionRunning())
		AMissionController::GetInstance()->EndCurrentMission();
	current.ReturnToFrontEnd();
}
