#include "game/AUnitTraits.h"

const char* AUnitTraits::sm_szUnitTraits[9] = {"Health", "Damage", "ProtectMod", "FoodVal",  "FoodReq",
                                               "Radius", "Size",   "PreyVal",    "DecayTime"};
const char* AUnitTraits::sm_szVisibleTraits[10] = {"CamRadius",          "VisRadius",    "Speed",     "MoveAnimSpeed",
                                                   "RunAnimSpeed",       "NHRate",       "BuildCost", "CenterHeight",
                                                   "SelectionBoxRadius", "TurnSpdThresh"};
const char* AUnitTraits::sm_szActiveTraits[14] = {"Visual",   "Audio",      "Smell",       "GoalTolerance", "Arrival",
                                                  "Acc",      "Dec",        "PathStrt",    "PlanStrt",      "FieldWt",
                                                  "TurnDamp", "SteerLevel", "RampageTime", "ComatoseTime"};
const char* AUnitTraits::sm_szDinoTraits[18] = {
    "Territory", "Energy",     "Metabolism", "LifeSpan", "Mass",     "HeadRadius",
    "MaxForce",  "FenceBreak", "FlockSize",  "FlockCoh", "FlockSep", "FlockRad",
    "LookH",     "LookV",      "StepCat",    "FleeMod",  "PredNeed", "HungerThirstStress"};

AUnitTraits& AUnitTraits::operator=(const AUnitTraits& other) = default;

const char* AUnitTraits::GetTraitString(unsigned int trait)
{
	if (trait < 9)
		return sm_szUnitTraits[trait];
	if (trait < 19)
		return sm_szVisibleTraits[trait - 9];
	if (trait < 33)
		return sm_szActiveTraits[trait - 19];
	if (trait < 51)
		return sm_szDinoTraits[trait - 33];
	return sm_szUnitTraits[0];
}

const char* AUnitTraits::GetTraitStringDirect(ETRAIT_TYPES type, unsigned int index)
{
	// Quirk `traits-index`: an index past the end goes on in the next group, as in the original, where the first three
	// are one array.
	switch (type)
	{
	case ETRAIT_UNIT:
		return GetTraitString(index);
	case ETRAIT_VISIBLE:
		return GetTraitString(9 + index);
	case ETRAIT_ACTIVE:
		return GetTraitString(19 + index);
	case ETRAIT_DINO:
		return GetTraitString(33 + index);
	default:
		return sm_szUnitTraits[0];
	}
}
