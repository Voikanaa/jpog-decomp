#pragma once

#include "game/AMessagePopupState.h"

namespace jpog
{

// Asks whether the player wants to leave the park.
AMessagePopupState* CreateLeaveParkQuestion();
// With "Yes" the mission ends and the main menu comes, else only the question goes.
void AnswerLeaveParkQuestion(const AMessagePopupState::ResponseEvent& answer);

} // namespace jpog
