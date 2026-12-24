// The defaults of ASimJPHeightField for new islands, apart from its other code: the island generator needs them in
// the portable library too.
#include "simjpterrain/ASimJPHeightField.h"

unsigned int ASimJPHeightField::sm_uiDefaultSeed = 0xF4A0E3;
float ASimJPHeightField::sm_fDefaultBeachHeight = 0.4f;
float ASimJPHeightField::sm_fDefaultFalloff = 0.39f;
float ASimJPHeightField::sm_fDefaultIslandShapePower = 1.5f;
float ASimJPHeightField::sm_fDefaultHillHeight = 2.8f;
int ASimJPHeightField::sm_iDefaultNoOfMountains = 8;
int ASimJPHeightField::sm_iDefaultMaxMountainRadius = 80;
int ASimJPHeightField::sm_iDefaultMaxMountainHeight = 11;
int ASimJPHeightField::sm_iDefaultNoOfRivers = 3;
int ASimJPHeightField::sm_iDefaultNoOfRiverJoins = 2;
float ASimJPHeightField::sm_fDefaultMinPercentBuildableLand = 0.4f;
float ASimJPHeightField::sm_fDefaultMaxPercentBuildableLand = 0.55f;
float ASimJPHeightField::sm_fDefaultWaterHeight = 0.3f;
