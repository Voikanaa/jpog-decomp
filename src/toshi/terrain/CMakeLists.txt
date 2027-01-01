# TTerrainInterface.dll reimplementation.
set(toshi_terrain_sources
  THeightField.cpp
  THeightField.h
  TTerrainActivation.cpp
  TTerrainBuffers.h
  TTerrainConstruction.cpp
  TTerrainDecal.cpp
  TTerrainDecal.h
  TTerrainDecalMesh.cpp
  TTerrainDecalMesh.h
  TTerrainDecalSection.cpp
  TTerrainDecalSection.h
  TTerrainDecalSectionMeshes.cpp
  TTerrainInterface.cpp
  TTerrainInterface.h
  TTerrainQuadTree.cpp
  TTerrainQuadTree.h
  TTerrainSection.cpp
  TTerrainSection.h
  TerrainDecalPolyMesh.cpp
  TerrainDecalPolyMesh.h
  TerrainDecalVertex.h
  Truncation.h
)
add_library(toshi_terrain STATIC ${toshi_terrain_sources})
target_link_libraries(toshi_terrain PUBLIC toshi_render)

if(JPOG_X86)
  jpog_drop_in_dll(TTerrainInterface toshi_terrain_dll SOURCES ${toshi_terrain_sources} LIBRARIES toshi_render_dll)
  target_compile_definitions(toshi_terrain_dll PRIVATE JPOG_BUILD_TTERRAININTERFACE)
endif()
