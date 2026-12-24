# SimJPTerrain.dll reimplementation (issue #113).
set(simjpterrain_sources
  APerlinNoise.cpp
  APerlinNoise.h
  ASimJPHeightField.h
  ASimJPHeightFieldGeneration.cpp
  ASimJPHeightFieldGeneration.h
  ASimJPRiverGeneration.cpp
  ASimJPRiverGeneration.h
  ASimJPTendrilsGeneration.cpp
  ASimJPTendrilsGeneration.h
  HeightFieldFiles.cpp
  HeightFieldFilters.cpp
  HeightGrid.h
  IslandDefaults.cpp
  IslandGeneration.cpp
  MountainGeneration.cpp
)
add_library(simjpterrain STATIC ${simjpterrain_sources})
target_link_libraries(simjpterrain PUBLIC toshi_kernel)
