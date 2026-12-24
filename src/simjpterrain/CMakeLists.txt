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
  ATerrainFootprintObstructionData.h
  HeightFieldFiles.cpp
  HeightFieldFilters.cpp
  HeightGrid.h
  IslandDefaults.cpp
  IslandGeneration.cpp
  MountainGeneration.cpp
)
# The terrain itself needs the original TTerrainInterface.dll; the island generator works everywhere.
if(JPOG_X86)
  list(APPEND simjpterrain_sources
    ASimJPHeightField.cpp
    ASimJPPrevTerrain.cpp
    ASimJPPrevTerrain.h
    ASimJPTerrain.cpp
    ASimJPTerrain.h
    Slope.h
    TerrainEngine.h
    TerrainSafety.cpp
  )
endif()
add_library(simjpterrain STATIC ${simjpterrain_sources})
target_link_libraries(simjpterrain PUBLIC toshi_kernel)

if(JPOG_X86)
  target_link_libraries(simjpterrain PUBLIC toshi_render)
  jpog_drop_in_dll(SimJPTerrain simjpterrain_dll SOURCES ${simjpterrain_sources}
    LIBRARIES original::TTerrainInterface toshi_render_dll)
  target_compile_definitions(simjpterrain_dll PRIVATE JPOG_BUILD_SIMJPTERRAIN)
endif()
