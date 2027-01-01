#pragma once

#include "common/abi.h"

enum ETRAIT_TYPES : int // our names
{
	ETRAIT_UNIT,
	ETRAIT_VISIBLE,
	ETRAIT_ACTIVE,
	ETRAIT_DINO
};

// The traits' numbers, which count through all four groups. Our names.
enum UnitTrait : unsigned int
{
	TRAIT_HEALTH,
	TRAIT_DAMAGE,
	TRAIT_PROTECTION,
	TRAIT_FOOD_VALUE,
	TRAIT_FOOD_REQUIRED,
	TRAIT_RADIUS,
	TRAIT_SIZE,
	TRAIT_PREY_VALUE,
	TRAIT_DECAY_TIME,
	TRAIT_CAMERA_RADIUS = 9, // how far its model reaches
	TRAIT_ANIMATION_SPEED = 0xB,
	TRAIT_WALK_SPEED,
	TRAIT_RUN_SPEED,
	TRAIT_MIN_TURN,
	TRAIT_CENTER_HEIGHT = 0x10,
	TRAIT_COLLISION_RADIUS,
	TRAIT_TURN_SPEED,
	TRAIT_VISUAL,
	TRAIT_AUDIO,
	TRAIT_SMELL,
	TRAIT_GOAL_TOLERANCE,
	TRAIT_ARRIVAL,
	TRAIT_ACCELERATION,
	TRAIT_DECELERATION,
	TRAIT_PATH_STRAIGHTENING,
	TRAIT_PLAN_STRAIGHTENING,
	TRAIT_FIELD_WEIGHT,
	TRAIT_TURN_DAMPENER,
	TRAIT_STEER_LEVEL,
	TRAIT_RAMPAGE_TIME,
	TRAIT_COMATOSE_TIME,
	TRAIT_TERRITORY,
	TRAIT_ENERGY,
	TRAIT_METABOLISM,
	TRAIT_LIFE_SPAN,
	TRAIT_MASS,
	TRAIT_HEAD_RADIUS,
	TRAIT_MAX_FORCE,
	TRAIT_FENCE_BREAK,
	TRAIT_FLOCK_SIZE,
	TRAIT_FLOCK_COHESION,
	TRAIT_FLOCK_SEPARATION,
	TRAIT_FLOCK_RADIUS,
	TRAIT_LOOK_HORIZONTAL,
	TRAIT_LOOK_VERTICAL,
	TRAIT_STEP_CATEGORY,
	TRAIT_FLEE_MODIFIER,
	TRAIT_PREDATOR_NEED,
	TRAIT_HUNGER_THIRST_STRESS
};

// The names of the units' traits in the game's data (SimJP.exe).
class AUnitTraits
{
public:
	AUnitTraits() = default;
	AUnitTraits(const AUnitTraits& other) = default;
	AUnitTraits& operator=(const AUnitTraits& other);

	// Numbers count through all four groups; the first name for unknown ones.
	static const char* TSTDCALL GetTraitString(unsigned int trait);
	static const char* TSTDCALL GetTraitStringDirect(ETRAIT_TYPES type, unsigned int index);

private:
	static const char* sm_szUnitTraits[9];
	static const char* sm_szVisibleTraits[10];
	static const char* sm_szActiveTraits[14];
	static const char* sm_szDinoTraits[18];
};
