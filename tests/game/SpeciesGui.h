#pragma once

#include "game/ParkGui.h"
#include "game/SpeciesPark.h"

namespace jpog::test
{

// For the dialogs about dinosaurs and fossils.
struct SpeciesGui : ParkGui<SpeciesPark>
{
	using ParkGui::ParkGui;
};

} // namespace jpog::test
